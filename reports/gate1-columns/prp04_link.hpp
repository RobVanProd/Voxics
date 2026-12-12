// Passive dot-product energy and directional-contact observer only.
// Dynamic columns are defined by the original fixture indexing, not
// by contact topology. A reported external impulse means their energy
// balance is open to exchange with another part of the pile.
#pragma once
#include "voxics/world.hpp"
#include <cstdlib>
#include <iostream>
#include <map>
namespace voxics::link04 {
inline const unsigned selected=std::stoul(std::getenv("ORIGIN_COL"));
inline bool active(BodyId id){return id && (id-1)%36+1==selected;}
inline bool propagation(std::uint64_t t){return selected==33 && 33<=t && t<=58;}
inline bool late(std::uint64_t t){return selected!=33 && t>=301;}
inline void stage(const std::vector<Body>& bodies,Vec3 gravity,std::uint64_t t,unsigned s,char label){
    if(!late(t))return;
    double k=0.,u=0.;
    for(const auto& b:bodies)if(active(b.id)){
        const auto w=inverseRotate(b.orientation,b.angular_velocity);
        k+=.5*(b.mass*lengthSquared(b.linear_velocity)+dot(w,b.inertia_local*w));
        u-=b.mass*dot(gravity,b.position);
    }
    std::cout<<"E,"<<t<<','<<s<<','<<label<<','<<k<<','<<u<<'\n';
}
template<class Rows>
inline void contacts(const Rows& rows,std::uint64_t t,unsigned s){
    if(!propagation(t) && !late(t))return;
    struct Tally {unsigned count{},positive{};double normal{},friction{};};
    std::map<std::pair<BodyId,BodyId>,Tally> pairs;
    for(const auto& r:rows){
        const auto a=r.key.a,b=r.key.b;
        if(!a || !b)continue;
        if(late(t) && (!active(a)==!active(b)))continue;
        auto& v=pairs[{a,b}];
        ++v.count;
        v.positive+=r.normal_impulse>0;
        v.normal+=r.normal_impulse;
        v.friction+=length(r.tangent);
    }
    for(const auto& [k,v]:pairs)
        std::cout<<"X,"<<t<<','<<s<<','<<k.first<<','<<k.second<<','<<v.count<<','<<v.positive
                 <<','<<v.normal<<','<<v.friction<<'\n';
}
}
