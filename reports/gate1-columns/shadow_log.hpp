#pragma once
// R6I offline verification: text uses max_digits10 for round-trip double identity.
#include "voxics/world.hpp"
#include <iostream>

namespace voxics::shadow {
inline bool listening=false;
inline void vector(Vec3 p){std::cout<<' '<<p.x<<' '<<p.y<<' '<<p.z;}
inline void pose(char tag,unsigned s,const std::vector<Body>& scene) {
    if(!listening)return;
    for(const auto& b:scene) {
        const auto q=b.orientation;
        std::cout<<tag<<' '<<s<<' '<<b.id<<' '<<b.mass;
        vector(b.position);vector(b.linear_velocity);vector(b.angular_velocity);
        std::cout<<' '<<q.w<<' '<<q.x<<' '<<q.y<<' '<<q.z<<'\n';
    }
}
template<class Rows>
void patch(char tag,unsigned s,const Rows& rows) {
    if(!listening)return;
    for(const auto& r:rows) {
        const auto& p=r.contact;
        std::cout<<tag<<' '<<s<<' '<<r.key.a<<' '<<r.key.b<<' '<<r.key.feature<<' '
                 <<p.separation<<' '<<r.restitution_target<<' '<<r.matched<<' '<<r.disk;
        vector(p.normal);vector(p.local_a);vector(p.local_b);
        std::cout<<' '<<r.normal_impulse;vector(r.tangent);std::cout<<'\n';
    }
}
} // namespace voxics::shadow
