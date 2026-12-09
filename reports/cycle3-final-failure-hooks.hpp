#pragma once
#include "voxics/world.hpp"
#include <fstream>
#include <iomanip>
#include <limits>
#include <string>

namespace voxics::final_failure {
inline std::ofstream out;
inline bool enabled=true;
inline std::uint64_t tick{};
inline unsigned substep{},iteration=999;
inline unsigned rejecting_guard_substep=999;
inline std::uint64_t pre_guard_state_hash{};
inline double rejecting_guard_ratio{};
inline BodyId row_a{},row_b{};
inline std::uint64_t row_feature{};
inline void vec(std::ostream& o,Vec3 v){o<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}
inline void quat(std::ostream& o,Quat q){o<<'['<<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<']';}
inline void string(std::ostream& o,const std::string& s){o<<'"';for(char c:s){if(c=='"'||c=='\\')o<<'\\';if(c=='\n')o<<"\\n";else o<<c;}o<<'"';}
inline void body(std::ostream& o,const Body& b){
    o<<"{\"id\":"<<b.id<<",\"grid_origin\":";vec(o,b.gridTransform().position);
    o<<",\"position_com\":";vec(o,b.position);o<<",\"orientation\":";quat(o,b.orientation);
    o<<",\"linear\":";vec(o,b.linear_velocity);o<<",\"angular\":";vec(o,b.angular_velocity);
    o<<",\"local_com\":";vec(o,b.local_com);
    o<<",\"mass\":"<<b.mass<<",\"inverse_mass\":"<<b.inv_mass<<",\"static\":"<<(b.is_static?"true":"false")
     <<",\"sleeping\":"<<(b.sleeping?"true":"false")<<",\"sleep_timer\":"<<b.sleep_timer
     <<",\"revision\":\""<<b.map.revision()<<"\",\"voxel_size\":"<<b.map.voxelSize()<<'}';
}
inline void predictedGuard(const Body& b,unsigned current_substep,double dt,double radius,double speed,double motion,double ratio){
    if(!enabled||b.id!=185||tick<259)return;
    out<<"{\"event\":\"predicted_guard_input\",\"tick\":"<<tick<<",\"substep\":"<<current_substep
       <<",\"substep_dt\":"<<dt<<",\"radius\":"<<radius<<",\"linear_speed\":"<<length(b.linear_velocity)
       <<",\"angular_speed\":"<<length(b.angular_velocity)<<",\"surface_speed_bound\":"<<speed
       <<",\"predicted_travel_m\":"<<motion<<",\"predicted_travel_voxels\":"<<ratio<<",\"body\":";
    body(out,b);out<<"}\n";out.flush();
}
template<class Row> void correction(const Row& c){row_a=c.key.a;row_b=c.key.b;row_feature=c.contact.feature_id;}
inline void motion(const Body& b,Vec3 translation,Vec3 rotation,double radius,double cumulative,const char* stage){
    if(!enabled||b.id!=185||tick<259)return;
    out<<"{\"event\":\"actual_motion_charge\",\"tick\":"<<tick<<",\"substep\":"<<substep
       <<",\"iteration\":"<<iteration<<",\"stage\":\""<<stage<<"\",\"pair\":["<<row_a<<','<<row_b
       <<"],\"feature\":\""<<row_feature<<"\",\"translation\":";vec(out,translation);
    out<<",\"rotation\":";vec(out,rotation);out<<",\"translation_m\":"<<length(translation)
       <<",\"rotation_bound_m\":"<<radius*length(rotation)<<",\"cumulative_m\":"<<cumulative<<"}\n";
}
} // namespace voxics::final_failure
