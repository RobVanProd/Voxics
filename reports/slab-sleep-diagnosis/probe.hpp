#pragma once
#include "voxics/world.hpp"
#include <ostream>

namespace observe {
using namespace voxics;
struct Streams {std::ostream* phases{};std::ostream* guards{};std::ostream* rows{};};
inline Streams* active=nullptr; // submitted World thread only
inline void vector(std::ostream& out,Vec3 a){out<<','<<a.x<<','<<a.y<<','<<a.z;}
inline void bodyPhase(std::uint64_t t,unsigned sub,const char* phase,const Body& b){
    auto& out=*active->phases;
    out<<t<<','<<sub<<','<<phase<<','<<b.id<<','<<b.sleeping;
    vector(out,b.position);
    out<<','<<b.orientation.w<<','<<b.orientation.x<<','<<b.orientation.y<<','<<b.orientation.z;
    vector(out,b.linear_velocity);vector(out,b.angular_velocity);
    const auto v=inverseRotate(b.orientation,b.angular_velocity);
    out<<','<<0.5*b.mass*lengthSquared(b.linear_velocity)<<','<<0.5*dot(v,b.inertia_local*v)<<'\n';
}
inline void guard(std::uint64_t t,const Body& b,std::size_t island,bool supported,bool quiet,bool enabled,
                  double speed,double angular,double corr,double corr_ang,double pen,double discovery,bool envelope,
                  const WorldConfig& cfg){
    unsigned mask=0;
    if(!(speed<cfg.sleep_linear_speed))mask|=1;
    if(!(angular<cfg.sleep_angular_speed))mask|=2;
    if(!(corr<cfg.sleep_linear_speed))mask|=4;
    if(!(corr_ang<cfg.sleep_angular_speed))mask|=8;
    if(!(pen<=2*cfg.penetration_slop_m))mask|=16;
    if(!(discovery<=2*cfg.penetration_slop_m))mask|=32;
    if(!envelope)mask|=64;
    if(!(supported||lengthSquared(cfg.gravity)==0))mask|=128;
    if(!enabled)mask|=256;
    if((mask==0)!=(quiet&&enabled))throw std::logic_error("observer sleep mask does not agree with stock predicate");
    auto& out=*active->guards;
    out<<t<<','<<b.id<<','<<island<<','<<supported<<','<<quiet<<','<<enabled<<','<<mask<<','<<b.sleeping<<','
       <<b.sleep_timer<<','<<speed<<','<<angular<<','<<corr<<','<<corr_ang<<','<<pen<<','<<discovery<<','<<envelope<<'\n';
}
inline void contact(std::uint64_t t,unsigned sub,const char* phase,BodyId a,BodyId b,
                    const Contact& c,double j,Vec3 tangent,double target,double margin,bool kept){
    auto& out=*active->rows;
    out<<t<<','<<sub<<','<<phase<<','<<a<<','<<b<<','<<c.feature_id<<','<<static_cast<unsigned>(c.kind)
       <<','<<c.separation<<','<<j;
    vector(out,c.normal);vector(out,tangent);vector(out,c.local_a);vector(out,c.local_b);
    out<<','<<target<<','<<margin<<','<<kept<<'\n';
}
}
