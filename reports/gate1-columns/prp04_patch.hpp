// Detached, load-bearing first-arrival screen. Unlike a point or a line,
// a nondegenerate triangle is the smallest patch that spans both rocking
// modes. Require the whole reduced patch to be cold, outside the contact
// margin and crossing inside a single free step. No extra geometry.
#pragma once
#include "voxics/world.hpp"
#include "research/linked_dispatch.hpp"

namespace voxics::p4 {
inline bool firstPatch(const Body& a,const Body& b,double margin,double quantum,double h,
                       const ContactManifold& m){
    if(a.is_static || b.is_static || a.sleeping || b.sleeping || m.count<3 || m.count>4)return false;
    double fastest=0;
    for(unsigned i=0;i<m.count;++i){
        const Contact& c=m.contacts[i];
        if(c.kind!=ContactKind::QuantizedSdf || !(c.separation>margin && c.separation<=quantum))return false;
        const double travel=-h*linked_dispatch::speed(a,b,c);
        if(travel<=c.separation)return false;
        fastest=std::max(fastest,travel);
    }
    if(fastest+margin<=quantum)return false;
    const auto& first=m.contacts[0];
    for(unsigned i=1;i<m.count;++i)for(unsigned j=i+1;j<m.count;++j){
        const auto u=m.contacts[i].local_a-first.local_a;
        const auto v=m.contacts[j].local_a-first.local_a;
        const auto area=std::abs(dot(rotate(a.orientation,cross(u,v)),first.normal));
        if(area>margin*margin)return true;
    }
    return false;
}
}
