// A single connected game prefab. Only the A edits are inputs; no forced releases.
#include "voxics/lab/connectivity.hpp"
#include "voxics/lab/live_split.hpp"
#include "voxics/lab/toy_building_fixture.hpp"
#include "overlap_oracle.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace voxics;
using namespace voxics::lab;
namespace {
constexpr std::array edits{30u,210u};
constexpr unsigned frames=540;
constexpr double limit=.025;
using Pose=std::pair<Vec3,Quat>;
Pose pose(const Body& b){return {b.position,b.orientation};}
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}

struct Stamp {
    std::uint64_t before,after,contacts,impulses,wakes;
    ToySupportGraph graph;
    std::optional<IVec3> opened;
    std::vector<BodyId> released;
    bool operator==(const Stamp&) const=default;
};

// Independent parallel-path balance. Read the pre-automatic graph on *every*
// boundary, including after the retained mask has lost a whole deck.
void checkLoads(const ToySupportGraph& g,unsigned t,bool strong){
    unsigned links=0,decks=0;
    auto load=[&](IVec3 p,double expected){
        auto row=std::ranges::find_if(g.links,[&](const auto& row){return row.voxel==p;});
        check(row!=g.links.end()&&std::abs(std::abs(row->signed_load)-expected)<1e-9,"wrong path load");
        ++links;
    };
    for(unsigned i=0;i<2;++i){
        if(!strong&&t>edits[i])continue;
        ++decks;
        const auto& level=toy_building_levels[i];
        if(t<edits[i])load(level.a,5886);
        load(level.b,t<edits[i]?11772:17658);
    }
    check(g.links.size()==links&&g.nodes.size()==decks+1&&g.max_balance_residual<1e-9&&
          std::abs(g.rooted_reaction-decks*17658.)<1e-9,"unbalanced or unexpected graph");
}

std::vector<Stamp> trial(unsigned threads,bool strong){
    WorldConfig cfg;cfg.narrowphase_threads=threads;
    World w(cfg);w.addStaticPlane();
    const auto initial=makeToyBuildingCells();
    check(initial.solidVoxelCount()==900&&analyzeConnectivity(initial).islands.size()==1,"not one 900-cell source");
    const auto root=w.addBody(initial,{},true);
    const auto model=toyBuildingModel(root,strong?18000:14000);
    w.captureBaseline();
    const auto baseline=w.stateHash();
    std::vector<Stamp> tape;
    for(unsigned pass=0;pass<2;++pass){
        if(pass)w.resetBaseline();
        check(w.tick()==0&&w.stateHash()==baseline&&w.bodies().size()==2,"bad baseline recovery");
        auto expected=initial;
        std::array<std::uint64_t,2> masks{};
        std::array<Pose,2> final{};
        Pose settled{};
        unsigned first_rest=0,impact=0,positive_ticks=0,last_rest=0;
        double floor=0,sat=0,solver=0,peak_speed=0;
        unsigned count=0;
        bool multi_pair_dispatch=false;
        for(unsigned t=0;t<frames;++t){
            const unsigned level=t>=edits[1];
            const bool edit=t==edits[level];
            const auto& row=toy_building_levels[level];
            if(edit){
                if(level&&!strong)check(first_rest&&first_rest+60<=t+1,"first deck did not settle before next edit");
                const auto manual=StaticSplitExperiment::cut(w,root,row.a,model.anchors);
                expected.setVoxel(row.a,0);
                check(manual.empty()&&w.tick()==t&&w.bodies().size()==2+count&&
                      !w.body(root).map.occupied(row.a)&&w.body(root).map.occupied(row.b)&&
                      w.body(root).map.solidVoxelCount()==expected.solidVoxelCount(),
                      "authored edit did not remove just A");
                if(level&&!strong)check(w.body(2).sleeping&&pose(w.body(2))==settled,"edit itself disturbed rubble");
            }
            const auto before=w.stateHash();
            const auto step=stepToySupportGraph(w,model);
            const auto& m=step.physics;
            check(step.source_tick==t&&w.tick()==t+1&&m.narrowphase_threads==threads,"wrong native step");
            checkLoads(step.graph,t,strong);
            multi_pair_dispatch|=m.candidate_pairs>1&&m.narrowphase_task_slot_peak_bytes>0;
            if(edit&&!strong){
                const BodyId id=2+level;
                check(step.opened==row.b&&step.released==std::vector<BodyId>{id},"graph did not release just this deck");
                ++count;
                const auto& child=w.body(id);
                check(!child.is_static&&child.map.dimensions()==IVec3{8,2,6}&&child.map.solidVoxelCount()==96,
                      "bad deck geometry");
                expected.setVoxel(row.b,0);
                for(const auto p:child.map.solidVoxels()){
                    const auto q=p+row.origin;
                    check(child.map.voxel(p)==row.packed&&expected.voxel(q)==row.packed,"bad packed payload");
                    expected.setVoxel(q,0);
                }
                masks[level]=child.map.stateHash();
            }else check(!step.opened&&step.released.empty(),"unexpected automatic change");

            const auto& source=w.body(root);
            check(source.is_static&&source.map.voxelSize()==.1&&
                  length(source.gridTransform().position)<1e-12&&source.orientation==Quat{}&&
                  source.map.solidVoxelCount()==expected.solidVoxelCount()&&w.bodies().size()==2+count,
                  "root moved, gained or lost cells/bodies");
            const auto fixed=source.map.solidVoxels();
            for(auto p:fixed)check(source.map.voxel(p)==expected.voxel(p),"retained mask changed");
            check(std::isfinite(m.max_penetration)&&m.dynamic_impulse_pairs<=m.dynamic_contact_pairs&&
                  m.dynamic_contact_pairs<=1,"nonfinite or impossible native contact count");
            solver=std::max(solver,m.max_penetration);
            sat=std::max(sat,validateDynamicOverlap(w).max_overlap);
            for(unsigned i=0;i<count;++i){
                const auto& b=w.body(2+i);
                check(b.map.stateHash()==masks[i]&&finite(b.position)&&finite(b.orientation)&&
                      finite(b.linear_velocity)&&finite(b.angular_velocity),"invalid or changed moving deck");
                if(t<edits[i]+6){
                    const unsigned n=(t-edits[i]+1)*cfg.substeps;
                    const double h=cfg.fixed_dt/cfg.substeps;
                    const Vec3 start=i?Vec3{1.2,2.1,.6}:Vec3{.7,1.1,.6};
                    check(length(b.position-start-cfg.gravity*(h*h*n*(n+1)/2))<1e-10&&
                          length(b.linear_velocity-cfg.gravity*(h*n))<1e-10&&b.angular_velocity==Vec3{},
                          "release does not start with gravity alone");
                }
                // Dense child: all eight outer corners bound the floor and
                // prove separation from every individual retained source cell.
                const auto bounds=transformed({{0,0,0},{.8,.2,.6}},b.gridTransform());
                floor=std::max(floor,-bounds.min.y);
                for(const auto p:fixed){
                    const Vec3 low{p.x*.1,p.y*.1,p.z*.1};
                    check(!bounds.overlaps({low,low+Vec3{.1,.1,.1}}),"failed separation from retained spine");
                }
            }
            if(count<2)check(!m.dynamic_contact_pairs&&!m.contact_wake_events,"unpaired contact or early wake");
            if(count&&!impact){
                const auto& old=w.body(2);
                if(m.dynamic_impulse_pairs){
                    check(count==2&&t>=edits[1]+6&&first_rest&&m.contact_wake_events==1&&
                          !old.sleeping&&length(old.linear_velocity)>1e-5,"no native wake and response on impact");
                    impact=t+1;
                }else if(first_rest)check(old.sleeping&&pose(old)==settled,"first deck moved without impact");
                else if(old.sleeping){first_rest=t+1;settled=pose(old);}
            }
            if(count==2){
                if(m.dynamic_impulse_pairs)++positive_ticks;
                peak_speed=std::max(peak_speed,length(w.body(2).linear_velocity));
                if(w.body(2).sleeping&&w.body(3).sleeping){
                    const std::array now{pose(w.body(2)),pose(w.body(3))};
                    if(last_rest)check(now==final,"sleeping pair drifted");
                    else{last_rest=t+1;final=now;}
                }else last_rest=0;
            }
            const Stamp stamp{before,w.stateHash(),m.dynamic_contact_pairs,m.dynamic_impulse_pairs,
                              m.contact_wake_events,step.graph,step.opened,step.released};
            if(!pass)tape.push_back(stamp);
            else check(stamp==tape.at(t),"reset replay diverged");
        }
        check(sat<limit&&floor<limit&&solver<limit,"25 mm fixture ceiling exceeded");
        if(!strong&&threads>1)check(multi_pair_dispatch,"no parallel multi-pair work observed");
        if(strong)check(!count&&expected.solidVoxelCount()==898,"strong control failed");
        else check(count==2&&expected.solidVoxelCount()==704&&impact&&positive_ticks&&
                   last_rest>impact&&last_rest+89<=frames,"missing transfer or 90-frame settled tail");
        if(threads==1&&!pass){
            const auto travel=final[0].first-settled.first;
            std::cout<<std::setprecision(12)<<(strong?"strong":"ordinary")<<" retained="<<expected.solidVoxelCount()
                     <<" first_rest="<<first_rest<<" impulse_and_wake="<<impact<<" impulse_ticks="<<positive_ticks
                     <<" both_rest="<<last_rest<<" peak_speed="<<peak_speed<<" old_horizontal="<<std::hypot(travel.x,travel.z)
                     <<" sat="<<sat<<" floor="<<floor<<" solver="<<solver<<" final_hash="<<w.stateHash()<<'\n';
        }
    }
    return tape;
}
} // namespace
int main(){
    try{
        const auto active=trial(1,false),held=trial(1,true);
        check(active==trial(4,false)&&held==trial(4,true),"1/4-worker tape mismatch");
        for(unsigned i=0;i<=edits[0];++i)
            check(active[i].before==held[i].before,"strong control changed the initial world or first authored edit");
        std::cout<<"PASS: independent loads, two automatic splits, persistent rubble, held control, exact replay.\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
