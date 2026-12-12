// Test-only observations in a generated diagnostic copy. No data flows into the solver.
#pragma once
#include "voxics/world.hpp"
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <set>

namespace p4 {
using namespace voxics;
inline unsigned number(const char* key) {
    auto s=std::getenv(key);
    if(!s)throw std::runtime_error(key);
    return unsigned(std::stoul(s));
}
inline const unsigned lo=number("P4_LO"),hi=number("P4_HI"),t=number("P4_T"),tip=number("P4_TIP");
inline bool window(std::uint64_t tick){return tick+4>=t && tick<=t+2;}
inline bool late(std::uint64_t tick){return tip && tick>=289 && tick<=360;}
inline bool observe(std::uint64_t tick,unsigned a,unsigned b){
    return window(tick) && a==lo && b==hi;
}
// At most one selected ordered pair on any substep. The main thread
// waits for query workers before it writes the next observations.
inline thread_local bool active{};
inline thread_local std::uint64_t step{};
inline thread_local unsigned part{};
inline void vector(Vec3 p) { std::cout<<','<<p.x<<','<<p.y<<','<<p.z; }
inline void sample(bool reverse,const SurfaceSample& s,Vec3 target,const SdfQuery& raw,
                   const SdfQuery& q,Vec3 want_raw,Vec3 want,bool raw_ok,bool ok) {
    std::cout<<"S,"<<step<<','<<part<<','<<reverse<<','<<s.feature_id<<','<<unsigned(s.incident_normal_mask)
             <<','<<unsigned(raw.status)<<','<<unsigned(q.status)<<','<<raw.field_value<<','<<q.distance
             <<','<<raw_ok<<','<<ok;
    vector(s.local_position);vector(target);vector(want_raw);vector(want);
    std::cout<<'\n';
}
inline void poses(const std::vector<Body>& bodies,unsigned tick,unsigned sub,char stage){
    if(window(tick))for(auto id:{lo,hi}){
        const auto& b=bodies.at(id);
        const auto p=b.gridTransform();
        const auto r=p.rotation;
        std::cout<<"P,"<<tick<<','<<sub<<','<<stage<<','<<id;
        vector(p.position);std::cout<<','<<r.w<<','<<r.x<<','<<r.y<<','<<r.z;
        vector(b.position);vector(b.linear_velocity);vector(b.angular_velocity);
        std::cout<<','<<b.mass<<'\n';
    }
    if(late(tick) && (stage=='B' || stage=='C')) {
        const auto& b=bodies.at(tip);
        std::cout<<"L,"<<tick<<','<<sub<<','<<stage<<','<<tip<<','<<b.mass;
        vector(b.position);vector(b.linear_velocity);vector(b.angular_velocity);std::cout<<'\n';
    }
}
inline void vertices(const World& world){
    for(auto id:{lo,hi}){
        const auto& b=world.bodies()[id];
        for(auto cell:b.map.solidVoxels())
            std::cout<<"V,"<<id<<','<<b.map.voxelSize()<<','<<cell.x<<','<<cell.y<<','<<cell.z<<'\n';
    }
}
inline void pair(const ContactManifold& m,const NarrowphaseStats& s,double margin,
                 const std::vector<Contact>& raw) {
    std::cout<<"N,"<<step<<','<<part<<','<<margin<<','<<s.sdf_queries<<','<<s.candidate_contacts
             <<','<<unsigned(m.count)<<','<<s.rejected_speculative_normals<<','<<s.rejected_penetrating_normals
             <<','<<s.invalid_gradients<<','<<s.compatible_exit_recoveries<<','<<s.compatible_exit_failures
             <<','<<s.projection_failures<<','<<s.saturated_queries<<','<<s.outside_band_queries<<'\n';
    for(const auto& c:raw){
        bool kept=false;
        for(unsigned i=0;i<m.count;++i)kept|=c.feature_id==m.contacts[i].feature_id;
        std::cout<<"R,"<<step<<','<<part<<','<<kept<<','<<c.feature_id<<','<<c.separation;
        vector(c.normal);vector(c.local_a);vector(c.local_b);std::cout<<'\n';
    }
}
template<class Rows>
void solved(const Rows& rows,unsigned tick,unsigned sub){
    for(const auto& r:rows){
        const auto a=r.key.a,b=r.key.b;
        if(observe(tick,a,b) || (late(tick) && (a==tip || b==tip))) {
            std::cout<<"J,"<<tick<<','<<sub<<','<<a<<','<<b<<','<<r.contact.feature_id<<','<<r.contact.separation
                     <<','<<r.normal_impulse;
            vector(r.contact.normal);vector(r.tangent);std::cout<<'\n';
        }
    }
}
}
