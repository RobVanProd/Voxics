// Read-only reproduction of contactAndSleep() through its failing no-sleep gate.
// Compile only against detached engine revision 5a2515c; no parameter changes.
#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace voxics;
namespace {
void require(bool x,const char* message){if(!x)throw std::runtime_error(message);}
BrickMap solid(IVec3 dims,double h=.1) {
    BrickMap map(dims,h);
    for(int z=0;z<dims.z;++z)for(int y=0;y<dims.y;++y)for(int x=0;x<dims.x;++x)map.setVoxel(x,y,z,1);
    return map;
}
void vec(Vec3 p){std::cout<<'['<<p.x<<','<<p.y<<','<<p.z<<']';}
struct Tail {
    std::uint64_t tick{};
    double lower_linear{},lower_angular{},upper_linear{},upper_angular{},lower_drift{},upper_drift{};
    std::uint64_t contacts{},warm_hits{};
    double penetration{};
};
}
int main() {
    try {
        WorldConfig config;config.friction=.7;
        World world(config);
        world.addBody(solid({16,1,16}),{{0,-.1,0},{}},true);
        const auto lower=world.addBody(solid({4,4,4}),{{.6,.2,.6},{}});
        const auto upper=world.addBody(solid({4,4,4}),{{.6,.7,.6},{}});
        world.captureBaseline();
        const auto initial=world.stateHash();
        std::vector<std::uint64_t> replay;
        std::uint64_t contacts=0,dynamic_pairs=0,warm=0;
        double max_penetration=0;
        for(int i=0;i<240;++i) {
            const auto m=world.step();
            contacts+=m.contacts;dynamic_pairs+=m.dynamic_contact_pairs;warm+=m.warm_hits;
            max_penetration=std::max(max_penetration,m.max_penetration);
            replay.push_back(world.stateHash());
        }
        require(contacts>0&&dynamic_pairs>0,"original contact precondition failed");
        require(warm>0,"original warm-start precondition failed");
        require(world.body(lower).sleeping&&world.body(upper).sleeping,"original sleep precondition failed");
        require(world.body(lower).position.y>0&&world.body(upper).position.y>.35,"original geometry precondition failed");
        require(max_penetration<.05,"original penetration precondition failed");
        const Vec3 lower_position=world.body(lower).position,upper_position=world.body(upper).position;
        const auto hash240=world.stateHash();
        for(int i=0;i<60;++i)world.step();
        require(world.body(lower).position==lower_position,"original persistent sleep precondition failed");
        const auto hash300=world.stateHash();
        world.setSleepingEnabled(false);
        double tail_speed=0,tail_angular=0;
        std::vector<Tail> tail;
        for(int i=0;i<120;++i) {
            const auto m=world.step();
            if(i>=90) {
                tail_speed=std::max(tail_speed,m.max_linear_speed);
                tail_angular=std::max(tail_angular,m.max_angular_speed);
                const auto& l=world.body(lower);const auto& u=world.body(upper);
                tail.push_back({world.tick(),length(l.linear_velocity),length(l.angular_velocity),
                    length(u.linear_velocity),length(u.angular_velocity),length(l.position-lower_position),
                    length(u.position-upper_position),m.contacts,m.warm_hits,m.max_penetration});
            }
        }
        const double lower_drift=length(world.body(lower).position-lower_position);
        const double upper_drift=length(world.body(upper).position-upper_position);
        require(tail_speed>=.05||tail_angular>=.05,"frozen no-sleep stability failure did not reproduce");
        std::cout<<std::setprecision(17)<<"{\n\"diagnostic_only\":true,\"engine_source_commit\":\"5a2515cfa6a7a8bc8dea2c6c93c375ec51766358\",\n"
          <<"\"simulation_ticks\":420,\"drop_ticks\":240,\"persistent_sleep_ticks\":60,\"sleep_disabled_ticks\":120,\n"
          <<"\"initial_hash\":\""<<initial<<"\",\"tick240_hash\":\""<<hash240<<"\",\"tick300_hash\":\""<<hash300
          <<"\",\"final_hash\":\""<<world.stateHash()<<"\",\n"
          <<"\"original_preconditions_pass\":true,\"persistent_sleep_pass\":true,\"sleep_enabled_final\":false,\n"
          <<"\"linear_limit_m_s\":0.05,\"angular_limit_rad_s\":0.05,\"lower_drift_limit_m\":0.025,\n"
          <<"\"tail_max_linear_m_s\":"<<tail_speed<<",\"tail_max_angular_rad_s\":"<<tail_angular
          <<",\"lower_final_drift_m\":"<<lower_drift<<",\"upper_final_drift_m\":"<<upper_drift<<",\n"
          <<"\"linear_limit_pass\":"<<(tail_speed<.05?"true":"false")<<",\"angular_limit_pass\":"<<(tail_angular<.05?"true":"false")
          <<",\"lower_drift_limit_pass\":"<<(lower_drift<.025?"true":"false")<<",\n"
          <<"\"final_dynamic_voxel_sat_m\":"<<validateDynamicOverlap(world).max_overlap<<",\n"
          <<"\"lower_position_before_no_sleep\":";vec(lower_position);
        std::cout<<",\"lower_position_after_no_sleep\":";vec(world.body(lower).position);
        std::cout<<",\n\"upper_position_before_no_sleep\":";vec(upper_position);
        std::cout<<",\"upper_position_after_no_sleep\":";vec(world.body(upper).position);
        std::cout<<",\n\"tail\":[\n";
        for(std::size_t i=0;i<tail.size();++i) {
            if(i)std::cout<<",\n";
            const auto& t=tail[i];
            std::cout<<"{\"tick\":"<<t.tick<<",\"lower_linear_m_s\":"<<t.lower_linear<<",\"lower_angular_rad_s\":"<<t.lower_angular
              <<",\"upper_linear_m_s\":"<<t.upper_linear<<",\"upper_angular_rad_s\":"<<t.upper_angular
              <<",\"lower_drift_m\":"<<t.lower_drift<<",\"upper_drift_m\":"<<t.upper_drift
              <<",\"contacts\":"<<t.contacts<<",\"warm_hits\":"<<t.warm_hits<<",\"reported_penetration_m\":"<<t.penetration<<'}';
        }
        std::cout<<"\n]}\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"world diagnosis failed: "<<e.what()<<'\n';return 1;}
}
