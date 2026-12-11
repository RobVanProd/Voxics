// Fictional game fixture: two native gravity releases strike a sleeping rubble stack.
#include "voxics/lab/gravity_links.hpp"
#include "voxics/lab/live_split.hpp"
#include "voxics/lab/support_graph.hpp"
#include "overlap_oracle.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace voxics;

namespace {
constexpr double edge=.1, limit=.025;
constexpr double dt=1./60.;
constexpr unsigned upper_cut=55, frames=1000, rest_min=90;
constexpr std::array boundaries{220u,620u};
constexpr IVec3 anchor{0,0,0}, socket{0,0,1};
constexpr std::array anchors{anchor};
using Pose=std::pair<Vec3,Quat>;
using OldPoses=std::array<Pose,3>;

void check(bool ok,const char* error){if(!ok)throw std::runtime_error(error);}
Pose pose(const Body& b){return {b.position,b.orientation};}
double horizontal(const Vec3& v){return std::hypot(v.x,v.z);}
double floorOverlap(const Body& b){
    const auto axes=rotationMatrix(b.orientation);
    const double radius=edge*.5*(std::abs(axes(1,0))+std::abs(axes(1,1))+std::abs(axes(1,2)));
    const auto g=b.gridTransform();
    double depth=0.;
    for(const auto p:b.map.solidVoxels())
        depth=std::max(depth,radius-g.apply({(p.x+.5)*edge,(p.y+.5)*edge,(p.z+.5)*edge}).y);
    return depth;
}

BodyId prefab(World& w,IVec3 dims,Vec3 p){
    BrickMap map({dims.x,dims.y,dims.z+2},edge);
    map.setVoxel(anchor,1);
    map.setVoxel(socket,1);
    for(int x=0;x<dims.x;++x)for(int y=0;y<dims.y;++y)for(int z=2;z<dims.z+2;++z)
        map.setVoxel(x,y,z,1);
    return w.addBody(std::move(map),{p-Vec3{0,0,2*edge},{}},true);
}

struct Phase {
    unsigned first_impulse{}, first_wake{}, rest_tick{}, held{}, rearranged{};
    std::array<unsigned,3> wakes{};
    OldPoses before{};
    std::array<double,3> delta{};
    double sat{}, floor{};
    bool operator==(const Phase&) const=default;
};
struct Stamp {
    std::uint64_t state, impulses, wakes;
    bool operator==(const Stamp&) const=default;
};
struct Result {
    std::array<Phase,2> phases;
    std::vector<Stamp> frames;
    std::vector<OldPoses> old_poses;
    bool operator==(const Result&) const=default;
};

Result run(unsigned workers,std::array<bool,2> hit) {
    WorldConfig cfg;cfg.research_floor_support=true;cfg.narrowphase_threads=workers;
    check(cfg.fixed_dt==dt,"fixture step changed");
    World w(cfg);
    w.addStaticPlane();
    const std::array old_sources{
        prefab(w,{4,2,4},{0,.015,0}),
        prefab(w,{3,3,3},{.05,.35,.05}),
        prefab(w,{3,2,3},{.44,.02,.03})
    };
    const std::array incoming{
        prefab(w,{6,4,5},{-.17,1.6,.29+(hit[0]?0.:3.)}),
        prefab(w,{6,4,5},{.04,2.1,.05+(hit[1]?0.:5.)})
    };
    w.captureBaseline();
    const auto initial=w.stateHash();
    Result saved;
    for(unsigned repeat=0;repeat<2;++repeat){
        w.resetBaseline();
        check(w.stateHash()==initial&&w.tick()==0&&w.bodies().size()==6,"reset did not restore authored sources");
        Result result;
        std::array<BodyId,3> old{};
        std::array<BodyId,2> falling{};
        std::array<Pose,5> held{};
        std::array<std::uint64_t,5> hashes{};
        auto cut=[&](unsigned i,unsigned cells){
            const auto spawn=lab::StaticSplitExperiment::cut(w,old_sources[i],socket,anchors);
            check(spawn.size()==1&&w.body(spawn.front()).map.solidVoxelCount()==cells,"bad prior-rubble handoff");
            old[i]=spawn.front();
            hashes[i]=w.body(old[i]).map.stateHash();
        };
        cut(0,32);cut(2,18);
        unsigned continuity=0;
        for (unsigned t=0;t<frames;++t){
            if(t==upper_cut)cut(1,27);
            const unsigned i=t>=boundaries[1]?1:0;
            const bool watching=t>=boundaries[0];
            auto& p=result.phases[i];
            auto oldPoses=[&](){
                OldPoses poses{};
                for(unsigned j=0;j<3;++j)if(old[j])poses[j]=pose(w.body(old[j]));
                return poses;
            };
            StepMetrics metrics;
            if(t==boundaries[i]){
                check(continuity>=rest_min,"incoming release did not start from durable all-body sleep");
                p.before=oldPoses();
                if(i==0){
                    const auto& lo=w.body(old[0]);const auto& hi=w.body(old[1]);
                    check(std::abs(hi.position.y-lo.position.y-.25)<.003 &&
                          horizontal(hi.position-lo.position)<.05,"resting upper fragment is not supported by the lower one");
                }
                const double load=120.*(2400./lab::toy_link_density_unit)*-cfg.gravity.y;
                const auto step=lab::stepToySupportGraph(w,{incoming[i],{anchor},{{socket,1.,load-1.}}});
                check(step.source_tick==t&&step.opened==socket&&step.released.size()==1&&
                      std::abs(step.graph.rooted_reaction-load)<1e-9,"incoming did not break via gravity load");
                falling[i]=step.released.front();
                const auto& b=w.body(falling[i]);
                const auto& parent=w.body(incoming[i]);
                check(!b.is_static&&b.map.solidVoxelCount()==120&&b.linear_velocity.y<0.
                      &&b.linear_velocity.x==0.&&b.linear_velocity.z==0.&&b.angular_velocity==Vec3{}
                      &&parent.is_static&&parent.map.solidVoxelCount()==1&&parent.map.occupied(anchor),
                      "fracture failed native handoff or injected launch momentum");
                hashes[3+i]=b.map.stateHash();
                check(oldPoses()==p.before&&!step.physics.dynamic_impulse_pairs,"release itself disturbed old rubble");
                metrics=step.physics;
            }else metrics=w.step();
            bool all_sleep=true;
            const std::array ids{old[0],old[1],old[2],falling[0],falling[1]};
            for(unsigned j=0;j<ids.size();++j)if(ids[j]){
                const auto& b=w.body(ids[j]);
                check(b.map.stateHash()==hashes[j],"rubble voxel data changed during contact");
                all_sleep&=b.sleeping;
                if(watching)p.floor=std::max(p.floor,floorOverlap(b));
                if(watching&&j<3&&!b.sleeping&&!p.wakes[j]){
                    check(metrics.contact_wake_events>0,"old piece woke without contact wake");
                    p.wakes[j]=t+1;
                }
            }
            if(all_sleep){
                for(unsigned j=0;j<ids.size();++j)if(ids[j]){
                    const auto current=pose(w.body(ids[j]));
                    if(continuity)check(held[j]==current,"asleep body drifted");
                    else held[j]=current;
                }
                ++continuity;
            }else continuity=0;
            if(watching){
                p.sat=std::max(p.sat,validateDynamicOverlap(w).max_overlap);
                if(!p.first_impulse&&metrics.dynamic_impulse_pairs)p.first_impulse=t+1;
                if(!p.first_wake&&metrics.contact_wake_events)p.first_wake=t+1;
                if(!hit[i])check(!metrics.dynamic_impulse_pairs&&oldPoses()==p.before,"offset disturbed old pile");
                if(!p.first_impulse)check(oldPoses()==p.before,"old pile moved without dynamic impulse");
                if(t+1==(i==0?boundaries[1]:frames)){
                    p.held=continuity;
                    p.rest_tick=t+2-continuity;
                    for(unsigned j=0;j<3;++j)p.delta[j]=horizontal(w.body(old[j]).position-p.before[j].first);
                }
            }
            result.frames.push_back({w.stateHash(),metrics.dynamic_impulse_pairs,metrics.contact_wake_events});
            result.old_poses.push_back(oldPoses());
        }
        for(unsigned i=0;i<2;++i){
            auto& p=result.phases[i];
            for(unsigned j=0;j<3;++j)if(p.delta[j]>limit&&p.wakes[j])++p.rearranged;
            if(!repeat&&workers==1)
                std::cout<<hit[0]<<hit[1]<<','<<i+1<<','<<p.first_impulse<<','<<p.first_wake<<','
                         <<p.wakes[0]<<','<<p.wakes[1]<<','<<p.wakes[2]<<','<<p.rest_tick<<','<<p.held<<','
                         <<p.delta[0]<<','<<p.delta[1]<<','<<p.delta[2]<<','<<p.sat<<','<<p.floor<<std::endl;
            check(p.held>=rest_min,"unstable terminal rubble");
            check(p.sat<limit&&p.floor<limit,"exceeded independent 25 mm overlap limit");
            if(hit[i])check(p.first_impulse&&p.first_wake&&p.rearranged>=2,"hit failed to permanently rearrange two old pieces");
            else check(!p.first_impulse&&!p.first_wake&&!p.rearranged,"offset had a contact wake or movement");
        }
        if(!repeat)saved=std::move(result);
        else check(saved==result,"same-world baseline reset or replay diverged");
    }
    return saved;
}
}

int main(){
    std::cout<<std::setprecision(12)
             <<"layout,hit_number,first_impulse,first_wake,lower_wake,upper_wake,side_wake,rest_tick,held_ticks,"
               "lower_delta_m,upper_delta_m,side_delta_m,max_sat_m,max_floor_m\n";
    const auto hit=run(1,{true,true}),miss=run(1,{false,false}),second_miss=run(1,{true,false});
    check(hit==run(4,{true,true})&&miss==run(4,{false,false})&&second_miss==run(4,{true,false}),
          "1/4 worker replay diverged");
    check(std::equal(hit.old_poses.begin(),hit.old_poses.begin()+boundaries[1],second_miss.old_poses.begin()),
          "second miss altered first strike");
    check(std::equal(hit.old_poses.begin(),hit.old_poses.begin()+boundaries[0],miss.old_poses.begin()),
          "first miss altered pile formation");
    std::cout<<"PASS: three paired layouts, 1000 exact ticks at 1/4 workers and reset\n";
}
