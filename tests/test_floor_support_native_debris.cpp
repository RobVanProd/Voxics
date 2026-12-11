#include "voxics/lab/live_split.hpp"
#include "voxics/lab/support_graph.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace voxics {
struct Cycle5CacheTestAccess {
    static bool active(const World& w,BodyId id){return w.floor_epochs_.contains(id);}
};
}
using namespace voxics;
using Epoch=Cycle5CacheTestAccess;
void require(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}

// Two pre-authored static sources, each with one anchor and one connector.
// The slab gets an authored cut. The debris's link is evaluated independently
// by the opt-in support graph, with no post-launch pose, force or body insertion.
BrickMap prefab(int nx,int ny,int nz){
    BrickMap map({nx+2,ny,nz},.125,{{0},{128},{256},{384}});
    map.setVoxel(0,0,0,0xc01);
    map.setVoxel(1,0,0,0xc01);
    for(int x=2;x<nx+2;++x)for(int y=0;y<ny;++y)for(int z=0;z<nz;++z)
        map.setVoxel(x,y,z,0xc01);
    return map;
}
using Pose=std::tuple<Vec3,Quat,Vec3,Vec3,bool,bool>;
Pose slabState(const World& world,BodyId id){
    const auto& b=world.body(id);
    return {b.position,b.orientation,b.linear_velocity,b.angular_velocity,b.sleeping,Epoch::active(world,id)};
}
enum class Layout { Hit, Miss, Held };
struct Result {
    unsigned release{},admit{},exit{},impact{},reenter{},settle{},continuous_sleep{};
    std::vector<std::uint64_t> hashes;
    std::vector<Pose> slab;
    bool operator==(const Result&) const=default;
};
constexpr unsigned support_boundary=35,frames=420;

Result trial(unsigned workers,Layout layout){
    WorldConfig cfg;cfg.gravity={0,-1,0};cfg.research_floor_support=true;cfg.narrowphase_threads=workers;
    World w(cfg);w.addStaticPlane();
    const auto slab_source=w.addBody(prefab(1,4,3),{{-.25,3.25,.25},{}},true);
    const double z=layout==Layout::Miss?.96:.64;
    const auto debris_source=w.addBody(prefab(2,2,2),{{.08+.25,3.75,z},{0,0,1,0}},true);
    const IVec3 anchor{0,0,0},connector{1,0,0};
    const std::array anchors{anchor};
    const lab::ToySupportModel model{debris_source,{anchor},{{connector,1.,layout==Layout::Held?8.:7.}}};
    w.captureBaseline();
    const auto original=w.stateHash();
    Result saved;
    for(unsigned pass=0;pass<2;++pass){
        w.resetBaseline();
        require(w.tick()==0&&w.stateHash()==original&&w.bodies().size()==3,"initial authored world reset drift");
        auto slab_spawn=lab::StaticSplitExperiment::cut(w,slab_source,connector,anchors);
        require(slab_spawn.size()==1&&w.body(slab_spawn.front()).map.solidVoxelCount()==12,"incorrect slab split");
        const auto slab=slab_spawn.front();
        BodyId debris{};
        std::array<std::pair<Vec3,Quat>,2> sleep_poses;
        Result now;
        for(unsigned i=0;i<frames;++i){
            StepMetrics step;
            if(i==support_boundary){
                auto support=lab::stepToySupportGraph(w,model);
                require(support.source_tick==support_boundary&&w.tick()==support_boundary+1&&
                        support.graph.rooted_reaction==8.,"incorrect support boundary or weight");
                if(layout==Layout::Held)require(!support.opened&&support.released.empty(),"equal capacity must hold");
                else{
                    require(support.opened==connector&&support.released.size()==1,"weak connector did not release");
                    debris=support.released.front();
                    const auto& d=w.body(debris);
                    require(d.map.solidVoxelCount()==8&&!d.is_static&&d.linear_velocity.y<0.&&
                            d.linear_velocity.x==0.&&d.linear_velocity.z==0.,"debris not gravity-launched");
                    now.release=(unsigned)w.tick();
                }
                step=support.physics;
            }else step=w.step();
            const auto tick=(unsigned)w.tick();
            const bool epoch=Epoch::active(w,slab);
            if(epoch&&!now.admit)now.admit=tick;
            if(now.admit&&!now.exit&&!epoch)now.exit=tick;
            if(step.dynamic_impulse_pairs&&!now.impact){
                require(debris&&step.dynamic_impulse_pairs==1,"unexpected dynamic impulse pair");
                require(!w.body(slab).sleeping,"slab asleep after dynamic impact");
                now.impact=tick;
            }
            if(now.exit&&!now.reenter&&epoch)now.reenter=tick;
            if(w.body(slab).sleeping&&(!debris||w.body(debris).sleeping)){
                const auto& a=w.body(slab);
                const auto& b=w.body(debris?debris:slab);
                const std::array poses{std::pair{a.position,a.orientation},std::pair{b.position,b.orientation}};
                if(!now.continuous_sleep){now.settle=tick;sleep_poses=poses;}
                else require(poses==sleep_poses,"sleeping debris or slab drifted");
                ++now.continuous_sleep;
            }else{now.settle=now.continuous_sleep=0;}
            now.hashes.push_back(w.stateHash());
            now.slab.push_back(slabState(w,slab));
        }
        require(now.admit&&now.continuous_sleep>=30,"did not admit and stay settled");
        if(layout==Layout::Hit){
            require(now.release<now.admit&&now.admit<now.exit&&now.exit<=now.impact&&
                    now.impact<now.reenter&&now.reenter<now.settle,"missing ordered support/impact/re-entry transition");
            require(!std::get<4>(now.slab.at(now.impact-2)),"target was sleeping before the impact");
        }else require(!now.exit&&!now.impact&&!now.reenter,"negative control disturbed settling epoch");
        if(pass==0)saved=std::move(now);
        else require(saved==now,"reset replay diverged");
    }
    std::cout<<workers<<','<<static_cast<int>(layout)<<','<<saved.release<<','<<saved.admit<<','<<saved.exit<<','
        <<saved.impact<<','<<saved.reenter<<','<<saved.settle<<','<<saved.continuous_sleep<<','<<saved.hashes.size()<<'\n';
    return saved;
}
int main(){
    std::cout<<"workers,layout,release,admit,exit,impact,reenter,settle,settled_ticks,hashes\n";
    const auto hit=trial(1,Layout::Hit),miss=trial(1,Layout::Miss),held=trial(1,Layout::Held);
    require(hit==trial(4,Layout::Hit)&&miss==trial(4,Layout::Miss)&&held==trial(4,Layout::Held),
            "cross-worker native release replay diverged");
    require(miss.slab==held.slab,"offset release influenced the target before or after the miss");
    require(std::equal(hit.slab.begin(),hit.slab.begin()+hit.exit-1,miss.slab.begin()),
            "hit and miss differed before the receiver lost its epoch");
    const auto& incoming=hit.slab.at(hit.impact-1);
    const auto& control=miss.slab.at(hit.impact-1);
    require(std::get<2>(incoming)!=std::get<2>(control)||std::get<3>(incoming)!=std::get<3>(control),
            "impact left no physical velocity response on the slab");
}
