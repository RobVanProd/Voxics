#pragma once

#include "linked_support.hpp"
#include "voxics/world.hpp"

namespace voxics::linked_dispatch {
namespace ls=linked_support;
namespace cb=contact_block;

inline double speed(const Body& a,const Body& b,const Contact& p) {
    const auto ra=rotate(a.orientation,p.local_a-a.local_com);
    const auto rb=rotate(b.orientation,p.local_b-b.local_com);
    return dot(a.linear_velocity+cross(a.angular_velocity,ra)
               -b.linear_velocity-cross(b.angular_velocity,rb),p.normal);
}

// Raw contacts are discarded after this read. A free-twist warning is
// neither a SAT measurement nor a request to apply an extra contact.
inline bool hidden(const Body& a,const Body& b,std::span<const Contact> raw,
                   const ContactManifold& kept,double h,double margin,double quantum) {
    if(!kept.count || raw.empty() || a.is_static || b.is_static)return false;
    const auto depth=[&](const Contact& p){return -p.separation-h*speed(a,b,p);};
    for(unsigned i=0;i<kept.count;++i) {
        const auto& p=kept.contacts[i];
        if(p.separation>0 || depth(p)+margin>quantum)return false;
    }
    return std::any_of(raw.begin(),raw.end(),[&](const Contact& p){return depth(p)>quantum;});
}

template<class Row>
bool exchanged(const Body& a,const Body& b,std::span<const Row> patch) {
    bool opening=false,closing=false;
    for(const auto& r:patch) {
        const double v=speed(a,b,r.contact);
        opening|=v>0 && r.normal_impulse>0;
        closing|=v<0 && r.normal_impulse==0;
    }
    return opening && closing;
}

// The entire connected component has to fit without dropping even an
// unloaded side row. Enforce one immutable plane and a uniform force field;
// never infer linkage from proximity, IDs, root ordering or a sleep timer.
template<class Row,class Job>
void propose(Job& job,std::span<const Row> rows,std::span<const Body> bodies,
             std::span<const Mat3> inertia,const WorldConfig& cfg,double h) {
    if(job.indices.empty() || job.indices.size()>ls::max_rows)return;
    std::array<BodyId,ls::max_dynamic+1> ids{};
    unsigned count=0;
    for(auto j:job.indices) {
        const auto& k=rows[j].key;
        for(const auto id:{k.a,k.b})if(bodies[id].is_static) {
            if(bodies[id].kind!=BodyKind::InfinitePlane || (count && ids[0]!=id))return;
            ids[0]=id;count=1;
        }
    }
    if(!count)return;
    for(auto j:job.indices) {
        const auto& k=rows[j].key;
        for(const auto id:{k.a,k.b}) {
            if(std::find(ids.begin(),ids.begin()+count,id)!=ids.begin()+count)continue;
            if(count==ids.size() || bodies[id].sleeping)return;
            ids[count++]=id;
        }
    }
    if(count<=support_block::max_levels+1)return;
    std::array<cb::Node,ls::max_dynamic+1> nodes;
    std::array<support_block::Load,ls::max_dynamic+1> mass{};
    for(unsigned i=0;i<count;++i) {
        const auto id=ids[i];const auto& b=bodies[id];
        nodes[i]={b.inv_mass,inertia[id],b.linear_velocity,b.angular_velocity};
        if(i) {
            const Mat3 q=rotationMatrix(b.orientation);
            mass[i]={b.mass,q*b.inertia_local*transpose(q)};
        }
    }
    const auto index=[&](BodyId id){
        return unsigned(std::find(ids.begin(),ids.begin()+count,id)-ids.begin());
    };
    std::array<cb::Point,ls::max_rows> points;
    unsigned n=0;
    for(auto j:job.indices) {
        const auto& r=rows[j];const auto& p=r.contact;
        const auto& a=bodies[r.key.a];const auto& b=bodies[r.key.b];
        if(r.restitution_target!=0)return;
        points[n++]={index(a.id),index(b.id),rotate(a.orientation,p.local_a-a.local_com),
                     rotate(b.orientation,p.local_b-b.local_com),p.normal,
                     p.separation>0?-p.separation/h:0.,{r.normal_impulse,r.tangent}};
    }
    const cb::Nodes state{nodes.data(),count};
    const cb::Points patch{points.data(),n};
    const support_block::Loads loads{mass.data(),count};
    const unsigned depth=ls::horizon(state,loads,patch,cfg.gravity,h,cfg.penetration_slop_m,cfg.velocity_iterations);
    if(!depth)return;
    job.attempted=true;job.large.resize(n);
    ls::Stats work;
    job.result=ls::seed(state,loads,patch,cfg.friction,depth,job.large,work);
    job.solves=work.steps;job.trials=work.trials;
    job.heap=work.scratch_bytes+job.large.capacity()*sizeof(cb::Reaction);
}
} // namespace voxics::linked_dispatch
