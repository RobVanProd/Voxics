// C4b. Look at a patch rolling away from one edge and into another.
// Ask for an existing full-component response before the far witness
// enters, not after it has already crossed. No contact slots changed.
#pragma once
#include "prp04_rock.hpp"
namespace voxics::p4 {
inline bool front(const Body& a,const Body& b,double margin,double quantum,double h,
                   double slop,std::span<const Contact> raw,const ContactManifold& m) {
    const auto r=projection::survey(a,b,margin,quantum,h,raw,m);
    if(!r.flag() || r.arrival<=0 || r.kept_min < -slop)return false;
    for(unsigned i=0;i<m.count;++i){
        const auto& c=m.contacts[i];
        if(-c.separation-h*linked_dispatch::speed(a,b,c)>slop)return false;
    }
    return true;
}
}
