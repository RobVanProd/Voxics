// Disposable projections only. See prp04_projection.py for the World boundary.
#pragma once
#include "prp04_edge_contact.hpp"
#include "voxics/world.hpp"
#include "research/linked_dispatch.hpp"

namespace voxics::projection {
inline bool sharp(const Body& a,const Body& b,double ra,double rb,
              double margin,double quantum,double h,const NarrowphaseStats& st,
              ContactManifold& m){
    if(m.count || st.candidate_contacts || !st.rejected_speculative_normals ||
       st.rejected_penetrating_normals || a.is_static || b.is_static ||
       a.sleeping || b.sleeping || st.invalid_gradients || st.saturated_queries ||
       st.outside_band_queries || st.projection_failures)return false;
    if(h*(length(a.linear_velocity-b.linear_velocity)+ra*length(a.angular_velocity)
            +rb*length(b.angular_velocity))<=quantum)return false;
    const auto pose=[](const Body& p){return open_edge::Pose{p.shape.get(),p.gridTransform(),
                                            p.position,p.linear_velocity,p.angular_velocity};};
    const auto r=open_edge::search(pose(a),pose(b),margin,h);
    const auto& q=r.first;
    if(r.unsupported || r.eligible!=1 || -h*q.vn-q.gap<=quantum)return false;
    // Distinct research kind; never maps onto a former SDF cache key.
    m.contacts[m.count++]={q.a,q.b,q.n,q.gap,q.feature,static_cast<ContactKind>(3)};
    return true;
}

// All represented points are already closed and compressing but would
// remain in the positional deadband, while an in-margin, freshly sampled
// unrepresented point travels a quantum in one substep. This is information
// for the unchanged component seed, not a new constraint.
inline bool blind(const Body& a,const Body& b,double margin,double quantum,double h,
                  double slop,std::span<const Contact> raw,const ContactManifold& m){
    if(m.count!=4 || a.is_static || b.is_static || a.sleeping || b.sleeping)return false;
    for(unsigned i=0;i<m.count;++i){
        const auto& p=m.contacts[i];
        const double speed=linked_dispatch::speed(a,b,p);
        if(p.separation>0 || speed>=0 || -p.separation-h*speed>slop)return false;
    }
    return std::any_of(raw.begin(),raw.end(),[&](const Contact& p){
        return p.separation>0 && p.separation<=margin && -h*linked_dispatch::speed(a,b,p)>quantum;
    });
}
}
