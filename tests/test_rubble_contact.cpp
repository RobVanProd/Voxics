// Paired gameplay lab: native dynamic voxels contact other native dynamic voxels.
// No stress, authored animation/impulses, or changes to engine defaults.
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
#include <vector>

using namespace voxics;
using voxics::lab::StaticSplitExperiment;

namespace {
constexpr double edge=.1;
constexpr unsigned warm_ticks=45, measured_ticks=240, quiet_tick=151;
constexpr IVec3 release_cell{7,8,2};
constexpr std::array anchors{IVec3{0,0,0}};

void check(bool v,const std::string& m) {if(!v)throw std::runtime_error(m);}
bool near(double a,double b,double tolerance=1e-12){return std::abs(a-b)<tolerance;}
BrickMap fixture() {
    BrickMap map({13,12,6},edge);
    for(int z=0;z<6;++z) for(int y=0;y<11;++y) for(int x=0;x<3;++x)map.setVoxel(x,y,z,1);
    for(int z=1;z<5;++z) for(int y=8;y<12;++y) for(int x=8;x<12;++x)map.setVoxel(x,y,z,0x401);
    for(int x=3;x<8;++x)map.setVoxel(x,8,2,1);
    return map;
}
BrickMap receiver() {
    BrickMap map({6,3,6},edge);
    for(int z=0;z<6;++z)for(int y=0;y<3;++y)for(int x=0;x<6;++x)map.setVoxel(x,y,z,0x801);
    return map;
}

std::pair<double,double> yBounds(const Body& body) {
    const auto d=body.map.dimensions();
    const Transform t=body.gridTransform();
    double lo=std::numeric_limits<double>::infinity(),hi=-lo;
    // Both dynamic bodies fill their bounding grids.
    for(int x:{0,d.x})for(int y:{0,d.y})for(int z:{0,d.z}) {
        const auto vy=t.apply({x*edge,y*edge,z*edge}).y;
        lo=std::min(lo,vy); hi=std::max(hi,vy);
    }
    return {lo,hi};
}
struct Milestone {
    std::uint64_t state, contact_pairs, impulse_pairs, wake_events;
    bool operator==(const Milestone&) const=default;
};
struct Observations {
    unsigned first_contact{},first_impulse{},first_receiver_wake{},first_both_rest{};
    unsigned contact_ticks{},impulse_ticks{};
    double peak_overlap{},peak_floor{},final_upper_y{},final_receiver_y{};
    double max_receiver_speed{},final_gap{};
};
void csvRow(std::ostream& file,const char* name,unsigned t,const Body& lower,const Body& upper,
            const StepMetrics& step,double sat,std::uint64_t state) {
    file<<name<<','<<t<<','<<step.dynamic_contact_pairs<<','<<step.dynamic_impulse_pairs<<','
        <<step.contact_wake_events<<','<<step.analytic_contacts<<','<<sat<<','<<state;
    for(auto v:{&lower,&upper}) {
        const auto pose=v->gridTransform();
        file<<','<<v->id<<','<<v->position.x<<','<<v->position.y<<','<<v->position.z<<','
            <<pose.position.x<<','<<pose.position.y<<','<<pose.position.z<<','
            <<v->orientation.w<<','<<v->orientation.x<<','<<v->orientation.y<<','<<v->orientation.z<<','
            <<length(v->linear_velocity)<<','<<v->sleeping;
    }
    file<<'\n';
}

std::vector<Milestone> run(bool land,unsigned threads,std::ostream* csv) {
    const char* name=land?"aligned":"miss";
    WorldConfig config;
    config.narrowphase_threads=threads;
    World world(config);
    world.addStaticPlane();
    const auto rig=world.addBody(fixture(),{},true);
    // Only this lateral receiver translation differs between the paired worlds.
    const double lower_x=land?.7:1.65;
    const auto lower=world.addBody(receiver(),{{lower_x,0,0},{}});
    for(unsigned t=0;t<warm_ticks;++t)world.step();
    check(world.body(lower).sleeping,"receiver must be asleep before release");
    world.captureBaseline();
    const auto original_state=world.stateHash();
    const auto original_rig=world.body(rig).map.stateHash();
    const auto lower_map=world.body(lower).map.stateHash();
    const auto orig_cells=world.body(rig).map.solidVoxelCount();
    const auto before=world.body(lower).position;
    const auto before_q=world.body(lower).orientation;
    std::vector<Milestone> trace;
    trace.reserve(measured_ticks+2);

    for(unsigned pass=0;pass<2;++pass) {
        if(pass){
            world.resetBaseline();
            check(world.bodies().size()==3 && world.tick()==warm_ticks && world.stateHash()==original_state &&
                  world.body(rig).map.stateHash()==original_rig && world.body(lower).sleeping,
                  "pre-release snapshot not restored");
        }
        std::size_t idx=0;
        auto record=[&](StepMetrics s) {
            const Milestone m{world.stateHash(),s.dynamic_contact_pairs,s.dynamic_impulse_pairs,s.contact_wake_events};
            if(pass)check(idx<trace.size()&&trace[idx]==m,"reset replay diverged at native tick "+std::to_string(world.tick()));
            else trace.push_back(m);
            ++idx;
        };
        record({});
        const auto pieces=StaticSplitExperiment::cut(world,rig,release_cell,anchors);
        check(world.tick()==warm_ticks&&world.bodies().size()==4&&pieces==std::vector<BodyId>{3},"release boundary");
        const BodyId upper=pieces.front();
        check(world.body(rig).map.solidVoxelCount()==orig_cells-65 &&
              world.body(upper).map.solidVoxelCount()==64&&world.body(upper).map.dimensions()==IVec3{4,4,4},
              "wrong released occupancy");
        check(!world.body(upper).is_static&&!world.body(lower).is_static&&world.body(lower).sleeping,
              "topology edit cannot stand in for contact wake");
        for(auto p:world.body(upper).map.solidVoxels())
            check(world.body(upper).map.voxel(p)==0x401,"lost falling packed voxel material");
        const auto upper_map=world.body(upper).map.stateHash();
        const auto steady_rig=world.body(rig).map.stateHash();
        const auto upper_start=world.body(upper).position;
        check(near(upper_start.y,1.)&&world.body(upper).linear_velocity==Vec3{},"top chunk starts at rest");
        record({});
        if(!pass&&csv)csvRow(*csv,name,0,world.body(lower),world.body(upper),{},0,world.stateHash());
        Observations obs;
        std::pair<Vec3,Quat> quiet_lower,quiet_upper;
        for(unsigned t=1;t<=measured_ticks;++t){
            const auto metrics=world.step();
            const auto& up=world.body(upper);
            const auto& down=world.body(lower);
            check(world.body(rig).map.stateHash()==steady_rig&&up.map.stateHash()==upper_map&&down.map.stateHash()==lower_map,
                  "collision changed voxel payload or occupancy");
            check(metrics.dynamic_contact_pairs<=1&&metrics.dynamic_impulse_pairs<=1,"unexpected dynamic pair");
            if(metrics.dynamic_contact_pairs){
                if(!obs.first_contact)obs.first_contact=t;
                ++obs.contact_ticks;
            }
            if(metrics.dynamic_impulse_pairs){
                if(!obs.first_impulse)obs.first_impulse=t;
                ++obs.impulse_ticks;
            }
            if(!down.sleeping&&!obs.first_receiver_wake) {
                obs.first_receiver_wake=t;
                check(metrics.dynamic_contact_pairs==1&&metrics.contact_wake_events>0,
                      "receiver woke without native dynamic contact wake");
            }
            if(up.sleeping&&down.sleeping&&!obs.first_both_rest)obs.first_both_rest=t;
            obs.max_receiver_speed=std::max(obs.max_receiver_speed,length(down.linear_velocity));
            if(t<=6) {
                const auto dt=config.fixed_dt/config.substeps;
                const auto n=t*config.substeps;
                check(near(up.position.y,upper_start.y+config.gravity.y*dt*dt*n*(n+1)/2),"first six upper steps must be pure gravity");
                check(down.sleeping&&!metrics.dynamic_contact_pairs&&!metrics.dynamic_impulse_pairs,
                      "receiver moved/contacted before top was near");
            }
            if(!land)check(down.sleeping&&before==down.position&&before_q==down.orientation,
                           "miss should leave the other block asleep and unmoved");
            const auto [up_lo,up_hi]=yBounds(up);
            const auto [down_lo,down_hi]=yBounds(down);
            (void)up_hi;
            const double sat=validateDynamicOverlap(world).max_overlap;
            obs.peak_overlap=std::max(obs.peak_overlap,sat);
            obs.peak_floor=std::max({obs.peak_floor,-up_lo,-down_lo});
            if(t==quiet_tick) {quiet_lower={down.position,down.orientation};quiet_upper={up.position,up.orientation};}
            if(t>=quiet_tick)check(down.sleeping&&up.sleeping&&quiet_lower==std::pair{down.position,down.orientation}&&
                quiet_upper==std::pair{up.position,up.orientation},"rubble did not stay settled");
            if(t==measured_ticks){
                obs.final_upper_y=up.position.y;obs.final_receiver_y=down.position.y;
                obs.final_gap=up_lo-(land?down_hi:0.);
            }
            record(metrics);
            if(!pass&&csv)csvRow(*csv,name,t,down,up,metrics,sat,world.stateHash());
        }
        if(threads==1&&!pass)std::cout<<std::setprecision(12)<<"case="<<name
            <<" first_contact="<<obs.first_contact<<" first_impulse="<<obs.first_impulse
            <<" receiver_first_awake="<<obs.first_receiver_wake<<" contact_ticks="<<obs.contact_ticks
            <<" impulse_ticks="<<obs.impulse_ticks<<" receiver_peak_speed="<<obs.max_receiver_speed
            <<" both_rest="<<obs.first_both_rest<<" upper_final_y="<<obs.final_upper_y
            <<" receiver_final_y="<<obs.final_receiver_y<<" final_interface_gap_m="<<obs.final_gap
            <<" max_voxel_sat_m="<<obs.peak_overlap<<" max_floor_m="<<obs.peak_floor<<'\n'<<std::flush;
        check(obs.first_both_rest&&std::abs(obs.final_gap)<.02,"missing final supported rest geometry");
        check(obs.peak_overlap<.025&&obs.peak_floor<.025,"actual voxel/floor overlap exceeds fixture bounds");
        check(near(obs.final_receiver_y,.15,.025),"receiver not resting on floor");
        if(land)check(obs.first_contact&&obs.first_impulse&&obs.first_receiver_wake&&
                      obs.first_contact<=obs.first_receiver_wake&&obs.first_receiver_wake<=obs.first_impulse&&
                      obs.contact_ticks>1&&obs.impulse_ticks>1&&obs.max_receiver_speed>1e-4&&near(obs.final_upper_y,.5,.025),
                      "aligned upper block did not wake and transfer momentum to receiver then settle on it");
        else check(!obs.contact_ticks&&!obs.impulse_ticks&&!obs.first_receiver_wake&&obs.peak_overlap==0&&
                   near(obs.final_upper_y,.2,.025),"miss gave contact or wrong floor landing");
        if(pass)check(idx==trace.size(),"trace length mismatch");
    }
    return trace;
}
} // namespace

int main(int argc,char** argv){
    try{
        check(argc<=2,"usage: test_rubble_contact [trajectory.csv]");
        std::ofstream file;
        if(argc==2){
            file.open(argv[1]);check(bool(file),"could not open trajectory");
            file<<std::setprecision(17)<<"case,post_release_tick,dynamic_pairs,positive_impulse_pairs,wake_events,plane_contacts,"
                "voxel_sat_m,state_hash";
            for(std::string p:{"receiver_","upper_"})for(std::string field:
                    {"id","com_x","com_y","com_z","grid_x","grid_y","grid_z","qw","qx","qy","qz","speed","sleeping"})file<<','<<p+field;
            file<<'\n';
        }
        for(bool land:{false,true})check(run(land,1,argc==2?&file:nullptr)==run(land,4,nullptr),
                                        "contact or state changed at 1 vs 4 workers");
        if(argc==2){file.close();check(bool(file),"trace write failed");}
        std::cout<<"PASS dynamic rubble contact: aligned lands on a distinct receiver and transfers momentum; "
                   "miss has no dynamic impulses. 240 exact replay ticks per case at 1/4 workers.\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
