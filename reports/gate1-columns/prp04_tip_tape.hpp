// C7: late free-body audit, no solver inputs. Routes raw contact copies
// through the existing serial consumer so that logs are ordered.
#pragma once
#include "voxics/world.hpp"
#include <cstdlib>
#include <iostream>
namespace voxics::tip04 {
inline const BodyId target=std::stoul(std::getenv("TIP_ID"));
inline bool observe(unsigned t,BodyId a,BodyId b){return t>=201 && (a==target || b==target);}
inline void vec(Vec3 p){ std::cout<<','<<p.x<<','<<p.y<<','<<p.z; }
inline void body(const Body& b,unsigned t,unsigned s,char stage){
    if(t<201)return;
    const auto L=rotate(b.orientation,b.inertia_local*inverseRotate(b.orientation,b.angular_velocity));
    std::cout<<stage<<','<<t<<','<<s<<','<<b.mass<<','<<b.sleeping;
    vec(b.position);vec(b.linear_velocity);vec(b.angular_velocity);vec(L);
    std::cout<<'\n';
}
inline void contact(unsigned t,unsigned s,char stage,const Body& a,const Body& b,const Contact& p,
                    double n=0,Vec3 tangent={}){
    if(!observe(t,a.id,b.id))return;
    const bool side=a.id==target;
    const Body& body=side?a:b;
    const auto arm=rotate(body.orientation,(side?p.local_a:p.local_b)-body.local_com);
    const auto sign=side?1.:-1.;
    std::cout<<stage<<','<<t<<','<<s<<','<<(side?b:a).id<<','<<p.feature_id<<','<<p.separation
             <<','<<unsigned(p.kind);
    vec(p.normal*sign);vec(arm);std::cout<<','<<n;vec(tangent*sign);std::cout<<'\n';
}
}
