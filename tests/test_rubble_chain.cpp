// Fictional game fixture: staged live cuts form a three-piece rubble stack.
// The underlying solver, edit operation, and acceptance oracles are unchanged.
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
constexpr unsigned first_cut=45,second_cut=140,tail=301,end_tick=390;
constexpr IVec3 middle_tab{7,8,3},aligned_tab{9,15,1},offset_tab{19,15,1};
constexpr std::array anchors{IVec3{0,0,0}};
constexpr BodyId receiver=2,middle=3,upper=4;
constexpr unsigned middle_value=0x401,upper_value=0x801,receiver_value=0xc01;

void check(bool cond,const std::string& m) {if(!cond)throw std::runtime_error(m);}
bool near(double a,double b,double eps=1e-12) {return std::abs(a-b)<eps;}
BrickMap rig() {
    BrickMap map({23,17,7},edge);
    for(int z=0;z<7;++z)for(int y=0;y<17;++y)for(int x=0;x<3;++x)map.setVoxel(x,y,z,1);
    for(int x=3;x<8;++x)map.setVoxel(x,8,3,1);
    for(int x=3;x<22;++x)map.setVoxel(x,15,0,1);
    map.setVoxel(aligned_tab,1);map.setVoxel(offset_tab,1);
    for(int z=2;z<6;++z){
        for(int y=8;y<12;++y)for(int x=8;x<12;++x)map.setVoxel(x,y,z,middle_value);
        for(int y=14;y<17;++y)for(int x=8;x<12;++x){
            map.setVoxel(x,y,z,upper_value);
            map.setVoxel(x+10,y,z,upper_value);
        }
    }
    return map;
}
BrickMap bottomBlock() {
    BrickMap map({6,3,6},edge);
    for(int z=0;z<6;++z)for(int y=0;y<3;++y)for(int x=0;x<6;++x)map.setVoxel(x,y,z,receiver_value);
    return map;
}
using Pose=std::pair<Vec3,Quat>;
Pose pose(const Body& b){return {b.position,b.orientation};}

Aabb bounds(const Body& b) {
    // These synthetic dynamic bodies are filled rectangular voxel grids. Transform
    // all eight corners; do not use the solver's contact manifold.
    Aabb a;
    const auto d=b.map.dimensions();
    const auto grid=b.gridTransform();
    for(int x:{0,d.x})for(int y:{0,d.y})for(int z:{0,d.z})a.include(grid.apply({x*edge,y*edge,z*edge}));
    return a;
}
struct Stamp {
    std::uint64_t digest,contacts,positive_pairs,wakes;
    bool operator==(const Stamp&) const=default;
};
struct Result {
    std::vector<Stamp> common,after;
    bool operator==(const Result&) const=default;
};
struct Stats {
    unsigned transmitted_tick{},first_middle_wake{},first_receiver_wake{},first_all_asleep{},positive_ticks{},two_link_ticks{};
    double max_sat{},max_floor{},low_outer_gap{std::numeric_limits<double>::infinity()};
    double middle_peak_speed{},receiver_peak_speed{};
};

void write(std::ostream& f,const char* name,const char* phase,const World& w,
           StepMetrics metrics,double sat) {
    const auto digest=w.stateHash();
    for(const auto& b:w.bodies())if(!b.is_static) {
        const auto grid=b.gridTransform();
        const auto d=b.map.dimensions();
        f<<name<<','<<w.tick()<<','<<phase<<','<<b.id<<','<<b.map.solidVoxelCount()<<','
         <<d.x<<','<<d.y<<','<<d.z<<','<<b.position.x<<','<<b.position.y<<','<<b.position.z<<','
         <<grid.position.x<<','<<grid.position.y<<','<<grid.position.z<<','
         <<grid.rotation.w<<','<<grid.rotation.x<<','<<grid.rotation.y<<','<<grid.rotation.z<<','
         <<b.sleeping<<','<<metrics.dynamic_contact_pairs<<','<<metrics.dynamic_impulse_pairs<<','
         <<metrics.contact_wake_events<<','<<sat<<','<<digest<<'\n';
    }
}

BodyId handoff(World& w,BodyId source,IVec3 tab,BodyId id,
               IVec3 lo,IVec3 dims,unsigned packed) {
    const auto& before=w.body(source);
    const auto old_count=before.map.solidVoxelCount();
    const auto step=w.tick();
    const double old_mass=before.mass;
    std::vector<std::pair<IVec3,std::uint16_t>> expected_retained;
    for(auto p:before.map.solidVoxels()) {
        const auto relative=p-lo;
        const bool releases=relative.x>=0&&relative.x<dims.x&&relative.y>=0&&relative.y<dims.y&&
                            relative.z>=0&&relative.z<dims.z;
        if(!releases&&p!=tab)expected_retained.emplace_back(p,before.map.voxel(p));
    }
    const auto released=StaticSplitExperiment::cut(w,source,tab,anchors);
    check(w.tick()==step&&released==std::vector<BodyId>{id},"split must append one body at its scheduled boundary");
    const auto& parent=w.body(source);
    const auto& b=w.body(id);
    const auto count=b.map.solidVoxelCount();
    check(b.map.dimensions()==dims&&count==static_cast<unsigned>(dims.x*dims.y*dims.z)&&
          count+parent.map.solidVoxelCount()+1==old_count,"split cell partition failed");
    check(parent.id==source&&!parent.map.occupied(tab)&&parent.map.occupied(anchors[0])&&parent.is_static&&
          length(parent.gridTransform().position)<1e-12&&parent.orientation==Quat{},"retained anchor or grid changed");
    check(parent.map.solidVoxelCount()==expected_retained.size(),"unexpected cells in retained map");
    for(const auto& [p,value]:expected_retained)check(parent.map.voxel(p)==value,"retained cell payload changed");
    check(!b.is_static&&!b.sleeping&&b.linear_velocity==Vec3{}&&b.angular_velocity==Vec3{},"release was not at rest");
    check(near(parent.mass+b.mass,old_mass-2400*edge*edge*edge,1e-8),"mass changed beyond the cut cell");
    for(auto p:b.map.solidVoxels()){
        check(b.map.voxel(p)==packed&&!parent.map.occupied(p+lo),"packed cell or split exclusivity changed");
        const auto a=b.gridTransform().apply({(p.x+.5)*edge,(p.y+.5)*edge,(p.z+.5)*edge});
        const auto o=p+lo;
        check(length(a-Vec3{(o.x+.5)*edge,(o.y+.5)*edge,(o.z+.5)*edge})<1e-12,"cell moved at handoff");
    }
    return id;
}

Result scenario(bool aligned,unsigned workers,std::ostream* csv) {
    const char* name=aligned?"chain":"miss";
    WorldConfig config; config.narrowphase_threads=workers;
    World w(config);
    w.addStaticPlane();
    const auto source=w.addBody(rig(),{},true);
    check(w.addBody(bottomBlock(),{{.7,0,.1},{}})==receiver,"fixture IDs");
    for(unsigned t=0;t<first_cut;++t)w.step();
    check(w.body(receiver).sleeping&&w.body(source).map.solidVoxelCount()==543,"fixture at warm baseline");
    w.captureBaseline();
    const auto baseline=w.stateHash();
    const auto receiver_map=w.body(receiver).map.stateHash();
    Result result;
    for(unsigned repeat=0;repeat<2;++repeat){
        if(repeat) {
            w.resetBaseline();
            check(w.tick()==first_cut&&w.stateHash()==baseline&&w.bodies().size()==3&&w.body(receiver).sleeping,
                  "rollback must remove both spawned bodies and restore warm state");
        }
        std::size_t shared=0,branched=0;
        auto stamp=[&](bool common,StepMetrics m) {
            Stamp row{w.stateHash(),m.dynamic_contact_pairs,m.dynamic_impulse_pairs,m.contact_wake_events};
            auto& target=common?result.common:result.after;
            auto& idx=common?shared:branched;
            if(repeat)check(idx<target.size()&&target[idx]==row,"rollback diverged at tick "+std::to_string(w.tick()));
            else target.push_back(row);
            ++idx;
        };
        stamp(true,{});
        handoff(w,source,middle_tab,middle,{8,8,2},{4,4,4},middle_value);
        check(w.body(receiver).sleeping,"edit must not synthetically wake the receiver");
        stamp(true,{});
        if(csv&&!repeat)write(*csv,name,"first-edit",w,{},0);
        const auto middle_map=w.body(middle).map.stateHash();
        bool prior_contact=false;
        for(unsigned tick=first_cut+1;tick<=second_cut;++tick){
            const auto s=w.step();
            prior_contact=prior_contact||s.dynamic_impulse_pairs==1;
            check(w.body(middle).map.stateHash()==middle_map&&w.body(receiver).map.stateHash()==receiver_map,
                  "first-stage dynamic cells changed");
            if(csv&&!repeat)write(*csv,name,"first-stage",w,s,validateDynamicOverlap(w).max_overlap);
            stamp(true,s);
        }
        check(prior_contact&&w.body(receiver).sleeping&&w.body(middle).sleeping&&
              near(w.body(middle).position.y,.5,.02),"first two pieces did not make a naturally sleeping stack");
        const auto initial_receiver=pose(w.body(receiver)),initial_middle=pose(w.body(middle));
        const IVec3 tab=aligned?aligned_tab:offset_tab;
        const IVec3 lo{aligned?8:18,14,2};
        handoff(w,source,tab,upper,lo,{4,3,4},upper_value);
        check(w.bodies().size()==5&&w.body(receiver).sleeping&&w.body(middle).sleeping&&
              pose(w.body(receiver))==initial_receiver&&pose(w.body(middle))==initial_middle,
              "second edit changed resting bodies instead of later contact");
        check(w.body(source).map.solidVoxelCount()==429,"remnant must preserve unedited geometry");
        const auto upper_map=w.body(upper).map.stateHash();
        const auto parent_map=w.body(source).map.stateHash();
        const auto release_y=w.body(upper).position.y;
        stamp(false,{});
        if(csv&&!repeat)write(*csv,name,"second-edit",w,{},0);

        Stats measured;
        std::array<Pose,3> quiet{};
        for(unsigned t=second_cut+1;t<=end_tick;++t) {
            const auto s=w.step();
            const auto& bottom=w.body(receiver);
            const auto& mid=w.body(middle);
            const auto& top=w.body(upper);
            const auto g0=bounds(bottom),g1=bounds(mid),g2=bounds(top);
            const auto sat=validateDynamicOverlap(w).max_overlap;
            if(csv&&!repeat)write(*csv,name,"second-stage",w,s,sat);
            check(bottom.map.stateHash()==receiver_map&&mid.map.stateHash()==middle_map&&top.map.stateHash()==upper_map&&
                w.body(source).map.stateHash()==parent_map,"rubble payload or retention changed after the edit");
            if(t<=second_cut+6){
                const double dt=config.fixed_dt/config.substeps,n=(t-second_cut)*config.substeps;
                check(near(top.position.y,release_y+config.gravity.y*dt*dt*n*(n+1)/2),"new piece did not begin in pure gravity");
            }
            if(s.dynamic_impulse_pairs){
                if(!measured.transmitted_tick)measured.transmitted_tick=t;
                ++measured.positive_ticks;
            }
            if(s.dynamic_impulse_pairs==2)++measured.two_link_ticks;
            if(!mid.sleeping&&!measured.first_middle_wake){
                measured.first_middle_wake=t; check(s.contact_wake_events>0,"middle woke without a native contact event");
            }
            if(!bottom.sleeping&&!measured.first_receiver_wake){
                measured.first_receiver_wake=t;
                check(s.contact_wake_events>0,"receiver woke without a native contact event");
            }
            if(bottom.sleeping&&mid.sleeping&&top.sleeping&&!measured.first_all_asleep)measured.first_all_asleep=t;
            measured.max_sat=std::max(measured.max_sat,sat);
            measured.max_floor=std::max({measured.max_floor,-g0.min.y,-g1.min.y,-g2.min.y});
            measured.middle_peak_speed=std::max(measured.middle_peak_speed,length(mid.linear_velocity));
            measured.receiver_peak_speed=std::max(measured.receiver_peak_speed,length(bottom.linear_velocity));
            // Prevent misattribution of the aggregate two-link metric: the outer
            // bodies remain separated by over 2.8 voxel widths even at impact.
            const double outer_gap=aligned?g2.min.y-g0.max.y:g2.min.x-std::max(g0.max.x,g1.max.x);
            measured.low_outer_gap=std::min(measured.low_outer_gap,outer_gap);
            check(outer_gap>.28&&s.dynamic_impulse_pairs<=2,"direct outer contact or wrong dynamic graph");
            if(!aligned)check(bottom.sleeping&&mid.sleeping&&pose(bottom)==initial_receiver&&pose(mid)==initial_middle&&
                              s.dynamic_impulse_pairs==0,"offset piece disturbed the first two bodies");
            const std::array poses{pose(bottom),pose(mid),pose(top)};
            if(t==tail)quiet=poses;
            if(t>=tail)check(bottom.sleeping&&mid.sleeping&&top.sleeping&&poses==quiet,"three rubble bodies did not stay settled");
            stamp(false,s);
        }
        const auto& b=w.body(receiver);
        const auto& m=w.body(middle);
        const auto& u=w.body(upper);
        const auto g0=bounds(b),g1=bounds(m),g2=bounds(u);
        if(workers==1&&!repeat)std::cout<<std::setprecision(12)<<"case="<<name
            <<" positive_ticks="<<measured.positive_ticks<<" two_link_ticks="<<measured.two_link_ticks
            <<" first_impulse_tick="<<measured.transmitted_tick<<" middle_wake="<<measured.first_middle_wake
            <<" receiver_wake="<<measured.first_receiver_wake<<" rest_tick="<<measured.first_all_asleep
            <<" mid_peak_speed="<<measured.middle_peak_speed<<" receiver_peak_speed="<<measured.receiver_peak_speed
            <<" min_outer_gap_m="<<measured.low_outer_gap<<" peak_voxel_sat_m="<<measured.max_sat
            <<" peak_floor_m="<<measured.max_floor<<" upper_final_y="<<u.position.y<<'\n'<<std::flush;
        check(measured.first_all_asleep&&measured.max_sat<.025&&measured.max_floor<.025&&
              near(g1.min.y,g0.max.y,.02),"unsupported stack or excessive sampled overlap");
        if(aligned)check(measured.first_middle_wake&&measured.first_receiver_wake&&measured.two_link_ticks>0&&
                          measured.middle_peak_speed>1e-4&&measured.receiver_peak_speed>1e-4&&
                          near(u.position.y,.85,.025)&&near(g2.min.y,g1.max.y,.02),
                          "new impact did not transmit through two real dynamic pairs then settle");
        else check(!measured.first_middle_wake&&!measured.first_receiver_wake&&!measured.positive_ticks&&
                   near(u.position.y,.15,.025)&&near(g2.min.y,0,.025),"offset top did not independently land on floor");
        if(repeat)check(shared==result.common.size()&&branched==result.after.size(),"replay length");
    }
    return result;
}
} // namespace

int main(int argc,char** argv) {
    try{
        check(argc<=2,"usage: test_rubble_chain [trajectory.csv]");
        std::ofstream file;
        if(argc==2){
            file.open(argv[1]);
            check(bool(file),"cannot open trajectory");
            file<<std::setprecision(17)<<"case,tick,phase,id,cells,dim_x,dim_y,dim_z,com_x,com_y,com_z,"
                "grid_x,grid_y,grid_z,qw,qx,qy,qz,sleeping,dynamic_pairs,positive_impulse_pairs,wake_events,voxel_sat_m,state_hash\n";
        }
        const auto aligned=scenario(true,1,argc==2?&file:nullptr);
        const auto miss=scenario(false,1,argc==2?&file:nullptr);
        check(aligned.common==miss.common,"control must match the contact case until exactly the second cut");
        check(aligned==scenario(true,4,nullptr)&&miss==scenario(false,4,nullptr),"1/4-worker replay diverged");
        if(argc==2){file.close();check(bool(file),"trajectory write failed");}
        std::cout<<"PASS three-piece live rubble chain vs matched miss: identical first stage, "
                    "two positive-impulse links in contact case only, 90 exact unchanged tail ticks, "
                    "345-step rollback and 1/4-worker replay.\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
