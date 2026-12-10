// Opt-in shared native boundary for multiple disjoint abstract game pieces.
#include "voxics/lab/live_split.hpp"
#include "voxics/lab/toy_support_fixture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace voxics {
struct CollisionFieldReuseTestAccess {
    static bool exact(const CollisionShape& a,const CollisionShape& b) {
        if(a.h_!=b.h_||a.field_spacing_!=b.field_spacing_||a.revision_!=b.revision_||a.dimensions_!=b.dimensions_||
           a.table_dimensions_!=b.table_dimensions_||a.occupancy_table_dimensions_!=b.occupancy_table_dimensions_||
           a.bounds_.min!=b.bounds_.min||a.bounds_.max!=b.bounds_.max||a.solid_cuboid_!=b.solid_cuboid_||
           a.occupancy_!=b.occupancy_||a.occupancy_table_!=b.occupancy_table_||a.sdf_table_!=b.sdf_table_)return false;
        if(!std::ranges::equal(a.sdf_bricks_,b.sdf_bricks_,{},&CollisionShape::SdfBrick::values,
                                &CollisionShape::SdfBrick::values))return false;
        const auto tiles=[](const auto& v){return std::tie(v.j,v.k,v.kind);};
        const auto planes=[](const auto& v){return std::tie(v.plane,v.first,v.count,v.row_first,v.row_count);};
        const auto rows=[](const auto& v){return std::tie(v.j,v.first,v.count);};
        for(unsigned i=0;i<3;++i)
            if(!std::ranges::equal(a.projection_tiles_[i],b.projection_tiles_[i],{},tiles,tiles)||
               !std::ranges::equal(a.projection_planes_[i],b.projection_planes_[i],{},planes,planes)||
               !std::ranges::equal(a.projection_rows_[i],b.projection_rows_[i],{},rows,rows))return false;
        const auto samples=[](const auto& v){return std::tie(v.local_position,v.feature_id,v.incident_normal_mask,v.is_corner);};
        const auto groups=[](const auto& v){return std::tie(v.bounds.min,v.bounds.max,v.first,v.count);};
        const auto patches=[](const auto& v){return std::tie(v.origin,v.edge_u,v.edge_v,v.feature_id,v.incident_normal_mask,
                                                           v.corner_masks,v.edge_masks);};
        if(!std::ranges::equal(a.samples_,b.samples_,{},samples,samples)||
           !std::ranges::equal(a.groups_,b.groups_,{},groups,groups)||
           !std::ranges::equal(a.patches_,b.patches_,{},patches,patches))return false;
        const auto work=[](const auto& x){return std::tie(x.considered_tiles,x.field_node_reads,x.scalar_queries,
                                                          x.boundary_tiles,x.unavailable_sign_tiles,x.owned_capacity_bytes);};
        return work(a.projection_cache_stats_)==work(b.projection_cache_stats_);
    }
};
} // namespace voxics
using namespace voxics;
using namespace voxics::lab;
namespace {
constexpr unsigned boundary=20,frames=240,final_tick=boundary+frames,tail=final_tick-59;
constexpr std::array<BodyId,3> sources{1,2,3};
constexpr std::array<BodyId,2> children{4,5};
constexpr std::array<double,3> offsets{0,4,8};
void check(bool v,const std::string& why){if(!v)throw std::runtime_error(why);}
bool near(double a,double b,double eps=1e-12){return std::abs(a-b)<eps;}
WorldConfig config(unsigned workers){
    WorldConfig c;c.gravity={0,-1,0};c.narrowphase_threads=workers;return c;
}
struct Arena {
    World w;
    std::array<ToySupportModel,3> models;
    explicit Arena(unsigned workers,std::array<double,3> x=offsets):w(config(workers)){
        check(w.addStaticPlane()==0,"unexpected plane ID");
        for(unsigned i=0;i<sources.size();++i){
            auto pose=toy_support_pose;pose.position.x=x[i];
            check(w.addBody(makeToySupportCells(),pose,true)==sources[i],"unexpected source ID");
            models[i]=toySupportModel(sources[i],i<2?9:13);
        }
        for(unsigned t=0;t<boundary;++t)w.step();
        w.captureBaseline();
    }
    void author() {
        for(const auto& m:models){
            check(StaticSplitExperiment::cut(w,m.source,toy_support_a,m.anchors).empty()&&
                  w.tick()==boundary&&w.bodies().size()==4&&
                  w.body(m.source).map.solidVoxelCount()==21&&w.body(m.source).map.occupied(toy_support_b),
                  "native author's A edit changed more than one support");
        }
    }
};
double bLoad(const ToySupportGraph& g){
    const auto r=std::ranges::find_if(g.links,[](const auto& l){return l.voxel==toy_support_b;});
    return r==g.links.end()?0:std::abs(r->signed_load);
}
struct Counters {
    std::uint64_t pairs{},contacts{},impulses{},wakes{},sleeping{},refreshes{};
    bool operator==(const Counters&) const=default;
};
Counters count(const StepMetrics& m){
    return {m.narrowphase_pair_calls,m.dynamic_contact_pairs,m.dynamic_impulse_pairs,m.contact_wake_events,
            m.sleeping_bodies,m.geometry_refreshes};
}
struct Stamp {
    std::uint64_t tick{},state{};
    std::vector<ToySupportSourceStep> sources;
    Counters counts;
    bool operator==(const Stamp&) const=default;
};
void pos(std::ostream* out,const World& w,unsigned pass,BodyId id){
    if(!out)return;
    const auto& b=w.body(id);const auto p=b.gridTransform();const auto q=p.rotation;
    *out<<pass<<','<<w.tick()<<','<<id<<','<<b.map.solidVoxelCount()<<','<<b.sleeping<<','<<b.position.x<<','
        <<b.position.y<<','<<b.position.z<<','<<p.position.x<<','<<p.position.y<<','<<p.position.z<<','
        <<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<','<<b.linear_velocity.y<<','<<w.stateHash()<<'\n';
}
std::vector<Stamp> run(unsigned workers,std::ostream* trace,std::ostream* poses,
                       CollisionFieldBuild mode=CollisionFieldBuild::Reference){
    Arena a(workers),reference(workers);
    check(a.w.stateHash()==reference.w.stateHash(),"independent full native baseline changed");
    const auto baseline=a.w.stateHash();
    std::vector<Stamp> tape;
    for(unsigned pass=0;pass<2;++pass){
        if(pass){
            a.w.resetBaseline();reference.w.resetBaseline();
            check(a.w.tick()==boundary&&a.w.stateHash()==baseline&&reference.w.stateHash()==baseline&&
                  a.w.bodies().size()==4,"rollback failed to restore the original three uncut sources");
        }
        a.author();reference.author();
        const auto health=a.w.body(sources[2]).map.stateHash();
        const auto healthy_shape=a.w.body(sources[2]).shape;
        // Deliberately start with the last candidate first, then reverse it
        // on the same restored World. Reports must always be in source order.
        auto presented=std::array{a.models[2],a.models[0],a.models[1]};
        if(pass)std::ranges::reverse(presented);
        std::array<std::pair<Vec3,Quat>,2> resting;
        std::array<unsigned,2> first_sleep{};
        for(unsigned t=boundary+1;t<=final_tick;++t){
            std::vector<ToySupportSourceStep> expected;
            for(unsigned i=0;i<sources.size();++i){
                auto g=inspectToySupportGraph(reference.w,reference.models[i]);
                const bool opens=i<2&&t==boundary+1;
                check(bLoad(g)==((i==2||opens)?12.:0.),"independent frozen load oracle failed");
                expected.push_back({sources[i],std::move(g),opens?std::optional{toy_support_b}:std::nullopt,{}});
            }
            if(t==boundary+1)
                for(unsigned i=0;i<children.size();++i)
                    expected[i].released=StaticSplitExperiment::cut(reference.w,sources[i],toy_support_b,
                                                                    reference.models[i].anchors);
            const auto ref=reference.w.step();
            const auto step=mode==CollisionFieldBuild::Reference?stepToySupportBatch(a.w,presented):
                            stepToySupportBatch(a.w,presented,mode);
            check(step.source_tick==t-1&&a.w.tick()==t&&step.physics.geometry_refreshes==a.w.config().substeps,
                  "batch did not integrate exactly one stock tick");
            check(step.sources==expected&&a.w.stateHash()==reference.w.stateHash()&&count(step.physics)==count(ref),
                  "batch decisions or native result differ from the explicit one-step reference");
            check(a.w.bodies().size()==6&&a.w.body(sources[2]).map.stateHash()==health&&
                  a.w.body(sources[2]).shape==healthy_shape&&a.w.body(sources[2]).map.occupied(toy_support_b),
                  "healthy source was changed or native batch created wrong body count");
            if(t==boundary+1)for(unsigned i=0;i<children.size();++i)
                check(step.sources[i].released==std::vector<BodyId>{children[i]}&&
                      step.sources[i].opened==toy_support_b&&a.w.body(sources[i]).map.solidVoxelCount()==8,
                      "source ordering or same-boundary native release changed");
            if(t==boundary+1)for(const auto id:{sources[0],sources[1],children[0],children[1]})
                check(CollisionFieldReuseTestAccess::exact(*a.w.body(id).shape,*reference.w.body(id).shape),
                      "a retained/released native field, halo or projection certificate differs");
            for(unsigned i=0;i<children.size();++i){
                const auto& down=a.w.body(children[i]);
                check(finite(down.position)&&finite(down.orientation)&&finite(down.linear_velocity)&&
                      finite(down.angular_velocity)&&down.map.solidVoxelCount()==12,"bad native piece state");
                for(auto p:down.map.solidVoxels())check(down.map.voxel(p)==0xc01,"native packed payload changed");
                if(t<=boundary+6){
                    const auto dt=a.w.config().fixed_dt,h=dt/a.w.config().substeps;
                    const double n=(t-boundary)*a.w.config().substeps;
                    check(near(down.position.x,offsets[i]+.4)&&near(down.position.z,.35)&&
                          near(down.position.y,.95-h*h*n*(n+1)/2)&&
                          near(down.linear_velocity.y,-double(t-boundary)*dt)&&
                          down.linear_velocity.x==0&&down.linear_velocity.z==0,
                          "one of the native children started integration too early or too late");
                }
                if(down.sleeping&&!first_sleep[i])first_sleep[i]=t;
                if(t==tail)resting[i]={down.position,down.orientation};
                if(t>=tail)check(down.sleeping&&resting[i]==std::pair{down.position,down.orientation},
                                 "native batch pieces do not preserve exact final sleeping poses");
                if(!pass)pos(poses,a.w,pass,children[i]);
            }
            Stamp row{a.w.tick(),a.w.stateHash(),step.sources,count(step.physics)};
            if(pass)check(tape.at(t-boundary-1)==row,"reverse presentation or rollback diverged");
            else tape.push_back(row);
            if(trace&&!pass)for(const auto& x:step.sources)
                *trace<<step.source_tick<<','<<a.w.tick()<<','<<x.source<<','<<bLoad(x.graph)<<','<<x.opened.has_value()<<','
                      <<x.released.size()<<','<<(x.released.empty()?0:x.released.front())<<','
                      <<a.w.body(x.source).map.solidVoxelCount()<<','<<step.physics.geometry_refreshes<<','<<row.state<<'\n';
        }
        check(first_sleep[0]&&first_sleep[1],"both stock bodies failed to settle");
        if(!pass&&workers==1)
            std::cout<<(mode==CollisionFieldBuild::Reference?"reference ":
                         mode==CollisionFieldBuild::ReuseCompletedHalos?"reuse ":"reuse+bounds ")<<"same boundary=20 native_tick=21 sorted_sources=1,2,3 released_ids=4,5 both_B=12 healthy_B=12 "
                     <<"sleep_ticks="<<first_sleep[0]<<','<<first_sleep[1]<<" final_hash="<<a.w.stateHash()<<'\n';
    }
    return tape;
}
template<class Requests>
void rejects(World& w,const Requests& requests,std::string_view expected,std::ostream* out,CollisionFieldBuild mode){
    const auto hash=w.stateHash(),tick=w.tick(),n=w.bodies().size();
    std::vector<const CollisionShape*> shapes;
    for(const auto& b:w.bodies())shapes.push_back(b.shape.get());
    std::string reason;
    try{(void)stepToySupportBatch(w,requests,mode);}
    catch(const std::exception& e){reason=e.what();}
    check(reason.find(expected)!=std::string::npos,"expected batch rejection "+std::string(expected)+"; got: "+reason);
    check(w.stateHash()==hash&&w.tick()==tick&&w.bodies().size()==n,"batch rejection changed physical world");
    for(unsigned i=0;i<n;++i)check(w.body(i).shape.get()==shapes[i],"batch rejection changed native shape identity");
    if(out)*out<<tick<<','<<n<<','<<hash<<','<<reason<<'\n';
}
void negative(unsigned workers,std::ostream* trace,CollisionFieldBuild mode){
    const auto reject=[&](World& w,const auto& requests,std::string_view expected,std::ostream* output){
        rejects(w,requests,expected,output,mode);
    };
    Arena a(workers);
    const auto baseline=a.w.stateHash();
    a.author();
    reject(a.w,std::span<const ToySupportModel>{},"1..8",trace);
    reject(a.w,std::vector<ToySupportModel>(max_toy_support_batch_sources+1,a.models[0]),"1..8",trace);
    reject(a.w,std::array{a.models[2],a.models[0],a.models[0]},"duplicate",trace);
    auto invalid=a.models;
    invalid[2].sockets.front().stiffness=0;
    reject(a.w,invalid,"invalid or unsupported toy support metadata",trace);
    invalid=a.models;invalid[2].source=999;
    reject(a.w,invalid,"invalid body id",trace);
    Arena overlap(workers,{0,.1,8});
    overlap.author();
    reject(overlap.w,overlap.models,"overlap or touch",trace);
    // A dyadic voxel width/placement establishes an actual shared face
    // after native COM recentering, not a decimal intended as "nearly touching".
    World touching(config(workers));
    BrickMap tiny({1,3,1},.125,{{0},{128}});
    for(int y=0;y<3;++y)tiny.setVoxel(0,y,0,1);
    const auto t0=touching.addBody(tiny,{{0,.25,0},{}},true);
    const auto t1=touching.addBody(tiny,{{.125,.25,0},{}},true);
    const auto& one=touching.body(t0);const auto& two=touching.body(t1);
    check(transformed(one.shape->localBounds(),one.gridTransform()).max.x==
          transformed(two.shape->localBounds(),two.gridTransform()).min.x,"contact negative test does not share a face");
    const auto tm=[&](BodyId id){return ToySupportModel{id,{{0,2,0}},{{{0,1,0},1,9}}};};
    reject(touching,std::array{tm(t0),tm(t1)},"overlap or touch",trace);
    auto loose=a.w.addBody(makeToySupportCells(),{{12,.4,0},{}});
    reject(a.w,std::array{a.models[0],toySupportModel(loose,9)},"static voxel source",trace);
    a.w.resetBaseline();check(a.w.stateHash()==baseline,"reset lost rejected source baseline");
    a.author();
    a.w.scheduleCut(a.w.tick()+1,sources[1],toy_support_b);
    // Source 1 is independently valid. A later-ID queued source request
    // must not leave source 1 opened or any detached child in the caller.
    World stage=a.w;
    check(StaticSplitExperiment::cut(stage,sources[0],toy_support_b,a.models[0].anchors)==std::vector<BodyId>{4},
          "queued conflict control did not have a valid lower-ID native split");
    reject(a.w,a.models,"queued source edits",trace);
    a.w.resetBaseline();check(a.w.stateHash()==baseline,"failed native cut disturbed caller baseline or events");
    a.author();
    a.w.scheduleCut(a.w.tick(),sources[2],toy_support_b);
    reject(a.w,a.models,"queued source edits",trace);
    a.w.resetBaseline();check(a.w.stateHash()==baseline,"scheduled edit on a healthy requested source escaped preflight");
    a.author();
    // This second source is a connected toy graph with two anchors on
    // either end. A loaded socket opens according to the read-only law,
    // but the existing native splitter cannot retain two rooted islands.
    BrickMap two_roots({1,5,1},.125,{{0},{128}});
    for(int y=0;y<5;++y)two_roots.setVoxel(0,y,0,1);
    const auto double_anchor=a.w.addBody(std::move(two_roots),{{12,.4,0},{}},true);
    const ToySupportModel later{double_anchor,{{0,0,0},{0,4,0}},{{{0,1,0},1,.25},{{0,3,0},1,1}}};
    const auto pre=inspectToySupportGraph(a.w,later);
    check(pre.rooted_reaction==1&&pre.links.size()==2&&std::abs(pre.links[0].signed_load)==.5,
          "staged-cut negative control never actually overloaded");
    reject(a.w,std::array{later,a.models[0]},"exactly one retained island",trace);
    a.w.resetBaseline();check(a.w.stateHash()==baseline,"failed second staged cut disturbed caller baseline or events");
    a.author();
    // A queued event on an unrelated body fails only once the staged stock
    // step runs, after the valid native structural cuts have been staged.
    a.w.scheduleImpulse(a.w.tick(),0,{},{});
    reject(a.w,a.models,"cannot apply impulse to static body",trace);
    a.w.resetBaseline();check(a.w.stateHash()==baseline,"failed stock tick disturbed caller baseline or events");
    a.author();
    const auto s=stepToySupportBatch(a.w,a.models,mode);
    check(a.w.tick()==boundary+1&&s.sources[0].released==std::vector<BodyId>{4}&&
          s.sources[1].released==std::vector<BodyId>{5},"executor/world could not recover after rejected staged updates");
}
void sparseFieldEquivalence(){
    BrickMap sparse({21,11,17},.125,{{0},{128}});
    for(int z=0;z<5;++z)for(int x=0;x<9;++x)if((x+z)%3!=0)sparse.setVoxel(x,1+x%3,z,1);
    for(int z=11;z<17;++z)for(int x=15;x<21;++x)if((2*x+z)%4!=0)
        sparse.setVoxel(x,8+z%3,z,0x801);
    sparse.setVoxel(9,7,8,1);
    for(unsigned pass=0;pass<2;++pass){
        const CollisionShape baseline(sparse),reuse(sparse,CollisionFieldBuild::ReuseCompletedHalos);
        check(CollisionFieldReuseTestAccess::exact(baseline,reuse),"sparse rebuilt fields or projection maps differ");
        sparse.setVoxel(9,7,8,0);
    }
    const BrickMap empty({1,2,3});
    check(CollisionFieldReuseTestAccess::exact(CollisionShape(empty),
          CollisionShape(empty,CollisionFieldBuild::ReuseCompletedHalos)),"empty field path differed");
}
} // namespace

int main(int argc,char** argv){
    try{
        check(argc==1||argc==4,"usage: test_gate2_support_batch [steps.csv poses.csv rejections.csv]");
        std::ofstream steps,poses,errors;
        if(argc==4){
            steps.open(argv[1]);poses.open(argv[2]);errors.open(argv[3]);
            check(bool(steps)&&bool(poses)&&bool(errors),"could not write evidence");
            steps<<std::setprecision(17)<<"source_tick,tick,source,pre_B,opened,released,child,static_cells,substeps,world_hash\n";
            poses<<std::setprecision(17)<<"pass,tick,body,cells,sleeping,com_x,com_y,com_z,grid_x,grid_y,grid_z,qw,qx,qy,qz,vy,world_hash\n";
            errors<<"tick,bodies,unchanged_hash,reason\n";
        }
        const auto one=run(1,argc==4?&steps:nullptr,argc==4?&poses:nullptr);
        check(one==run(4,nullptr,nullptr),"native batch diverged across 1 versus 4 total workers");
        for(auto mode:{CollisionFieldBuild::ReuseCompletedHalos,CollisionFieldBuild::ReuseHalosAndTreeBounds})
            for(unsigned workers:{1u,4u})
                check(one==run(workers,nullptr,nullptr,mode),"opt-in field builder changed the native batch tape");
        negative(1,argc==4?&errors:nullptr,CollisionFieldBuild::Reference);
        negative(4,nullptr,CollisionFieldBuild::Reference);
        negative(1,nullptr,CollisionFieldBuild::ReuseCompletedHalos);
        negative(4,nullptr,CollisionFieldBuild::ReuseCompletedHalos);
        negative(1,nullptr,CollisionFieldBuild::ReuseHalosAndTreeBounds);
        negative(4,nullptr,CollisionFieldBuild::ReuseHalosAndTreeBounds);
        sparseFieldEquivalence();
        if(argc==4){
            steps.close();poses.close();errors.close();
            check(bool(steps)&&bool(poses)&&bool(errors),"failed to save exact batch evidence");
        }
        std::cout<<"PASS: shared pre-step decisions, both native releases in one fixed step, healthy control, "
                    "reverse requests/reset/workers exact, and failed batch actions atomic.\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
