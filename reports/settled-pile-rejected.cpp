// Rejected opt-in research fixture. This diagnostic intentionally exits nonzero
// when rearrangement does not meet the frozen criterion. Never register it as
// a default test or treat "PASS diagnostic only" as milestone qualification.
// Native staged mixed-shape rubble on a common floor; no static deflector.
#include "voxics/lab/live_split.hpp"
#include "overlap_oracle.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace voxics;
using voxics::lab::StaticSplitExperiment;

namespace {
constexpr double edge=.1;
constexpr unsigned first=40, add_third=105, settled_start=190, late=230, tail=461, finish=550;
constexpr IVec3 tab{0,1,1}, prop0{0,0,2};
constexpr std::array anchors{IVec3{0,1,0}};
using Pose=std::pair<Vec3,Quat>;
struct Item {IVec3 dims; std::uint16_t packed; Transform piece_grid;};
constexpr std::array<Item,3> pile_items{
    Item{{2,9,4},0x401,{{.60,.001,.45},{}}},
    Item{{2,8,5},0x801,{{1.30,.001,.50},{}}},
    Item{{4,2,4},0xc01,{{.18,.18,.17},{}}},
};
constexpr std::array early_ticks{first,first,add_third};

void check(bool ok,const std::string& s){if(!ok)throw std::runtime_error(s);}
Pose pose(const Body& b){return {b.position,b.orientation};}
Vec3 meters(IVec3 p){return {p.x*edge,p.y*edge,p.z*edge};}
Vec3 lateral(Vec3 p){return {p.x,0,p.z};}

bool occupied(unsigned i,IVec3 p) {
    if(i==0)return p.x==1||(3<=p.y&&p.y<=7)||(p.y==8&&1<=p.z&&p.z<=2)||(p.y==1&&p.z==0);
    if(i==1)return p.x==0||(3<=p.y&&p.y<=6)||(p.y==7&&p.z<4);
    if(i==2)return !(p.y==1&&p.x>=2&&p.z>=2);
    // The two irregular teeth load the overhanging edges of the previously
    // settled shards. The pile can tip via native impulses rather than merely
    // bear a symmetric wedge or a bar lying across their stable centers.
    return p.y>=2 || (p.x==0&&p.y==1) || p.x==8;
}
Item item(unsigned i) {
    if(i<3)return pile_items[i];
    return {{9,4,4},0x1001,{{i==3?.60:3.20,1.18,.51},{}}};
}
std::pair<BrickMap,Transform> support(unsigned n) {
    const auto p=item(n); const auto d=p.dims;
    BrickMap map({d.x,d.y,d.z+2},edge);
    map.setVoxel(anchors[0],1);
    map.setVoxel({1,1,0},1);
    map.setVoxel(tab,1);
    for(int z=0;z<d.z;++z)for(int y=0;y<d.y;++y)for(int x=0;x<d.x;++x)
        if(occupied(n,{x,y,z}))map.setVoxel(prop0+IVec3{x,y,z},p.packed);
    Transform pose=p.piece_grid;pose.position-=rotate(pose.rotation,meters(prop0));
    return {std::move(map),pose};
}
Aabb occupiedBounds(const Body& b) {
    Aabb box;
    const Transform g=b.gridTransform();
    for(auto p:b.map.solidVoxels())for(int dx:{0,1})for(int dy:{0,1})for(int dz:{0,1})
        box.include(g.apply(meters(p+IVec3{dx,dy,dz})));
    return box;
}
struct Piece {BodyId id{}; unsigned item{}; std::uint64_t mask{};};
Piece release(World& w,BodyId support_id,unsigned n) {
    const auto p=item(n);
    const auto& before=w.body(support_id);
    const auto count=before.map.solidVoxelCount();
    const double mass=before.mass;
    const auto id=static_cast<BodyId>(w.bodies().size());
    const auto t=w.tick();
    const auto children=StaticSplitExperiment::cut(w,support_id,tab,anchors);
    check(children==std::vector<BodyId>{id}&&w.tick()==t,"unexpected release boundary");
    const auto& kept=w.body(support_id);
    const auto& b=w.body(id);
    check(kept.map.solidVoxelCount()==2&&kept.map.occupied(anchors[0])&&!kept.map.occupied(tab)&&
          kept.is_static&&!b.is_static&&!b.sleeping,"incorrect retained and detached roles");
    check(b.map.solidVoxelCount()+3==count&&std::abs(kept.mass+b.mass+2400*edge*edge*edge-mass)<1e-8,
          "handoff lost cells or material mass");
    check(b.map.dimensions()==p.dims&&b.angular_velocity==Vec3{}&&b.linear_velocity==Vec3{},"launch modified geometry or speed");
    check(length(b.gridTransform().position-p.piece_grid.position)<1e-12&&
          std::abs(dot(Vec3{b.orientation.x,b.orientation.y,b.orientation.z},
                       Vec3{p.piece_grid.rotation.x,p.piece_grid.rotation.y,p.piece_grid.rotation.z})+
                   b.orientation.w*p.piece_grid.rotation.w-1.)<1e-12,"native body birth pose changed");
    const auto d=p.dims;
    for(int z=0;z<d.z;++z)for(int y=0;y<d.y;++y)for(int x=0;x<d.x;++x){
        const IVec3 v{x,y,z};
        check(b.map.voxel(v)==(occupied(n,v)?p.packed:0),"fragment changed packed occupancy");
        if(occupied(n,v))check(!kept.map.occupied(v+prop0),"released cell remains in support");
    }
    return {id,n,b.map.stateHash()};
}
struct Stamp {
    std::uint64_t digest,contact,impulse,wake;
    bool operator==(const Stamp&) const=default;
};
struct Trace {
    std::vector<Stamp> prefix,late;
    bool rearranged{};
    bool operator==(const Trace&) const=default;
};
struct Measurement {
    unsigned positive_ticks{},peak_pairs{},late_sleep{};
    std::array<unsigned,3> wake{};
    std::array<double,3> peak_speed{},final_delta{};
    double max_sat{},max_floor{},prefab_gap{};
};

void geometry(std::ostream* g,const char* test,const char* tag,const World& w,BodyId id) {
    if(!g)return;
    const auto& b=w.body(id);
    const auto p=b.gridTransform();
    for(auto v:b.map.solidVoxels()){
        *g<<test<<','<<w.tick()<<','<<tag<<','<<id<<','<<v.x<<','<<v.y<<','<<v.z<<','<<b.map.voxelSize()<<','
          <<b.map.voxel(v)<<','<<p.position.x<<','<<p.position.y<<','<<p.position.z<<','
          <<p.rotation.w<<','<<p.rotation.x<<','<<p.rotation.y<<','<<p.rotation.z<<'\n';
    }
}
void sample(std::ostream* f,const char* test,const char* tag,const World& w,Piece p,
            StepMetrics s,double sat) {
    if(!f)return;
    const auto& b=w.body(p.id);
    const auto g=b.gridTransform();
    *f<<test<<','<<w.tick()<<','<<tag<<','<<p.id<<','<<p.item<<','<<b.map.solidVoxelCount()<<','
      <<b.position.x<<','<<b.position.y<<','<<b.position.z<<','
      <<g.position.x<<','<<g.position.y<<','<<g.position.z<<','
      <<b.orientation.w<<','<<b.orientation.x<<','<<b.orientation.y<<','<<b.orientation.z<<','
      <<b.linear_velocity.x<<','<<b.linear_velocity.y<<','<<b.linear_velocity.z<<','
      <<b.sleeping<<','<<s.dynamic_contact_pairs<<','<<s.dynamic_impulse_pairs<<','<<s.contact_wake_events<<','
      <<sat<<','<<w.stateHash()<<'\n';
}

Trace trial(bool hit,unsigned workers,std::ostream* csv,std::ostream* geo) {
    const char* name=hit?"hit":"miss";
    WorldConfig cfg; cfg.narrowphase_threads=workers;
    World w(cfg);
    w.addStaticPlane();
    std::array<BodyId,5> supports;
    for(unsigned i=0;i<supports.size();++i){
        auto [m,g]=support(i);
        supports[i]=w.addBody(std::move(m),g,true);
    }
    for(unsigned t=0;t<first;++t)w.step();
    w.captureBaseline();const auto baseline=w.stateHash();
    for(auto id:supports)geometry(geo,name,"support-initial",w,id);
    Trace result;
    for(unsigned rep=0;rep<2;++rep) {
        if(rep){w.resetBaseline();check(w.stateHash()==baseline&&w.bodies().size()==6&&w.tick()==first,
                                      "rollback failed to restore all authored supports");}
        std::size_t prefix=0,after=0;
        auto stamp=[&](bool shared,StepMetrics m) {
            Stamp row{w.stateHash(),m.dynamic_contact_pairs,m.dynamic_impulse_pairs,m.contact_wake_events};
            auto& trace=shared?result.prefix:result.late;
            auto& idx=shared?prefix:after;
            if(rep)check(idx<trace.size()&&trace[idx]==row,"world/replay diverged at tick "+std::to_string(w.tick()));
            else trace.push_back(row);
            ++idx;
        };
        std::array<Piece,4> rubble{};
        unsigned active=0;
        auto spit=[&](unsigned index,unsigned asset){
            rubble[index]=release(w,supports[asset],asset);
            if(!rep){
                geometry(geo,name,"support-after",w,supports[asset]);
                geometry(geo,name,"debris-mask",w,rubble[index].id);
                sample(csv,name,"edit",w,rubble[index],{},0);
            }
        };
        stamp(true,{});
        std::array<Pose,3> prior;
        double ground_gap=0;
        while(w.tick()<late) {
            while(active<3&&early_ticks[active]==w.tick()){
                spit(active,active);
                ++active;
                stamp(true,{});
            }
            const auto s=w.step();
            const auto t=w.tick();
            const auto sat=validateDynamicOverlap(w).max_overlap;
            for(unsigned i=0;i<active;++i) {
                const auto& b=w.body(rubble[i].id);
                check(b.map.stateHash()==rubble[i].mask,"initial cut payload changed");
                if(!rep)sample(csv,name,"before-late",w,rubble[i],s,sat);
                if(t==settled_start)prior[i]=pose(b);
                if(t>=settled_start)check(b.sleeping&&prior[i]==pose(b),"old pile was not settled over the prefixed hold");
            }
            stamp(true,s);
        }
        check(active==3&&w.bodies().size()==9&&w.tick()==late,"invalid late boundary");
        const auto near_left=occupiedBounds(w.body(rubble[0].id));
        const auto near_third=occupiedBounds(w.body(rubble[2].id));
        ground_gap=near_left.min.x-near_third.max.x;
        check(std::abs(ground_gap)<.025&&std::min(near_left.max.z,near_third.max.z)-
              std::max(near_left.min.z,near_third.min.z)>.1,"near pieces failed to form the grounded group");

        spit(3,hit?3u:4u);
        for(unsigned i=0;i<3;++i)check(w.body(rubble[i].id).sleeping&&prior[i]==pose(w.body(rubble[i].id)),
                                      "edit woke old pieces directly");
        stamp(false,{});
        Measurement measurements;
        measurements.prefab_gap=ground_gap;
        std::array<Pose,4> held{};
        for(unsigned step=late+1;step<=finish;++step){
            const auto s=w.step();
            const auto sat=validateDynamicOverlap(w).max_overlap;
            measurements.peak_pairs=std::max(measurements.peak_pairs,static_cast<unsigned>(s.dynamic_impulse_pairs));
            if(s.dynamic_impulse_pairs)++measurements.positive_ticks;
            measurements.max_sat=std::max(measurements.max_sat,sat);
            for(unsigned i=0;i<4;++i){
                const auto& b=w.body(rubble[i].id);
                check(b.map.stateHash()==rubble[i].mask,"rubble payload changed during contact");
                if(!rep)sample(csv,name,"late",w,rubble[i],s,sat);
                const auto low=occupiedBounds(b).min.y;
                measurements.max_floor=std::max(measurements.max_floor,-low);
                if(i<3){
                    measurements.peak_speed[i]=std::max(measurements.peak_speed[i],length(lateral(b.linear_velocity)));
                    if(!b.sleeping&&!measurements.wake[i]){
                        check(s.contact_wake_events>0,"old pile changed sleep without a contact wake");
                        measurements.wake[i]=step;
                    }
                    if(!hit)check(b.sleeping&&pose(b)==prior[i]&&s.dynamic_impulse_pairs==0,
                                  "miss disturbed a resting piece or produced a dynamic impulse");
                } else if(b.sleeping&&!measurements.late_sleep)measurements.late_sleep=step;
                if(step==tail)held[i]=pose(b);
                if(step>=tail)check(b.sleeping&&held[i]==pose(b),"pile did not maintain exact terminal sleep: "+std::to_string(step));
            }
            stamp(false,s);
        }
        unsigned moved=0;
        for(unsigned i=0;i<3;++i){
            measurements.final_delta[i]=length(lateral(w.body(rubble[i].id).position-prior[i].first));
            if(measurements.wake[i]&&measurements.peak_speed[i]>.05&&measurements.final_delta[i]>.025)++moved;
        }
        if(workers==1&&!rep){
            std::cout<<std::setprecision(12)<<"case="<<name
              <<" prior_gap_m="<<measurements.prefab_gap<<" positive_ticks="<<measurements.positive_ticks
              <<" peak_impulse_pairs="<<measurements.peak_pairs<<" late_first_sleep="<<measurements.late_sleep
              <<" max_voxel_sat_m="<<measurements.max_sat<<" max_floor_m="<<measurements.max_floor
              <<" old_pieces_displaced="<<moved<<'\n';
            for(unsigned i=0;i<3;++i)std::cout<<"old_piece="<<i<<" wake_tick="<<measurements.wake[i]
               <<" horizontal_peak_speed="<<measurements.peak_speed[i]<<" final_lateral_change_m="<<measurements.final_delta[i]<<'\n';
            std::cout<<std::flush;
        }
        check(measurements.late_sleep&&measurements.max_sat<.025&&measurements.max_floor<.025,
              "native contact or floor overlap exceeded the predeclared 25 mm fixture limit");
        const bool qualifying_hit=hit&&moved>=2&&measurements.peak_pairs>=2&&measurements.positive_ticks>1;
        if(!hit)check(!moved&&!measurements.positive_ticks,"offset must not transfer dynamic impulses");
        if(rep)check(prefix==result.prefix.size()&&after==result.late.size()&&result.rearranged==qualifying_hit,
                     "bad replay length or changed acceptance");
        else result.rearranged=qualifying_hit;
    }
    return result;
}
} // namespace

int main(int argc,char** argv){
    try{
        check(argc<=3,"usage: settled_pile_diagnostic [poses.csv [geometry.csv]]");
        std::ofstream trace,geo;
        if(argc>=2){
            trace.open(argv[1]);check(bool(trace),"cannot open poses");
            trace<<std::setprecision(17)<<"case,tick,phase,body,item,cells,com_x,com_y,com_z,grid_x,grid_y,grid_z,"
                "qw,qx,qy,qz,vx,vy,vz,sleeping,dynamic_pairs,positive_pairs,wake_events,voxel_sat_m,state_hash\n";
        }
        if(argc==3){
            geo.open(argv[2]);check(bool(geo),"cannot open geometry");
            geo<<std::setprecision(17)<<"case,tick,kind,body,cell_x,cell_y,cell_z,edge,packed,grid_x,grid_y,grid_z,qw,qx,qy,qz\n";
        }
        const auto h=trial(true,1,argc>=2?&trace:nullptr,argc==3?&geo:nullptr);
        const auto m=trial(false,1,argc>=2?&trace:nullptr,argc==3?&geo:nullptr);
        check(h.prefix==m.prefix,"hit and miss did not share the exact pre-late state and contact trace");
        check(h==trial(true,4,nullptr,nullptr)&&m==trial(false,4,nullptr,nullptr),"1/4-worker replay diverged");
        if(argc>=2){trace.close();check(bool(trace),"pose write failed");}
        if(argc==3){geo.close();check(bool(geo),"geometry write failed");}
        std::cout<<"PASS diagnostic only: 41 identical pre-impact resting samples, sealed offset control, "
                    "510 ticks and four cuts repeat exactly after rollback and at 1/4 workers.\n";
        check(h.rearranged,"late drop did not wake and permanently move two old pieces by the required amount");
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
