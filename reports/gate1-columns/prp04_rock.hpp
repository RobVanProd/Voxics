// C4: detached admission evidence only. Observe the start of a rocking
// contact while both opening and closing support points are still visible.
#pragma once
#include "voxics/world.hpp"
#include "research/linked_dispatch.hpp"

namespace voxics::projection {
struct Rock {
    bool compact{},opening{},closing{},approach{};
    double fastest{},arrival{},kept_min{},kept_max{},far_gap{};
    bool flag() const {return compact && opening && closing && approach;}
};

inline Rock survey(const Body& a,const Body& b,double margin,double quantum,double h,
                   std::span<const Contact> raw,const ContactManifold& m){
    Rock r;
    if(m.count!=4 || a.is_static || b.is_static || a.sleeping || b.sleeping)return r;
    bool outer=false;
    for(unsigned i=0;i<m.count;++i) {
        const auto& p=m.contacts[i];
        if(p.separation>margin)return r;
        outer|=p.separation>0;
        const double distance=-h*linked_dispatch::speed(a,b,p);
        if(distance>=quantum)return r;
        r.opening|=distance<0;
        r.closing|=distance>0;
        r.kept_min=std::min(r.kept_min,distance);
        r.kept_max=std::max(r.kept_max,distance);
    }
    if(!outer)return r;
    r.compact=true;
    for(const auto& p:raw){
        if(p.separation<=margin)continue;
        const double travel=-h*linked_dispatch::speed(a,b,p);
        if(travel<=quantum || p.separation-travel>margin)continue;
        if(!r.approach || travel>r.fastest){
            r.approach=true;
            r.fastest=travel;r.far_gap=p.separation;
            r.arrival=p.separation-travel;
        }
    }
    return r;
}
}
