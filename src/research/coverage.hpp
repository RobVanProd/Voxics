// PRP-04. Empty sharp rejection or a pressure front on existing constraints.
// All tests are on current geometry and velocity. Never query the validator.
#pragma once
#include "open_edge.hpp"
#include "linked_dispatch.hpp"

namespace voxics::coverage {
struct Receipt {
    std::uint32_t pairs{};
    bool search{},unsupported{},admitted{},front{};
};

inline bool sharp(const Body& a,const Body& b,double ra,double rb,
              double margin,double quantum,double h,const NarrowphaseStats& st,
              ContactManifold& m,Receipt& trace){
    if(m.count || st.candidate_contacts || !st.rejected_speculative_normals ||
       st.rejected_penetrating_normals || a.is_static || b.is_static ||
       a.sleeping || b.sleeping || st.invalid_gradients || st.saturated_queries ||
       st.outside_band_queries || st.projection_failures)return false;
    if(h*(length(a.linear_velocity-b.linear_velocity)+ra*length(a.angular_velocity)
            +rb*length(b.angular_velocity))<=quantum)return false;
    const auto pose=[](const Body& p){return open_edge::Pose{p.shape.get(),p.gridTransform(),
                                            p.position,p.linear_velocity,p.angular_velocity};};
    const auto r=open_edge::search(pose(a),pose(b),margin,h);
    trace.search=true;trace.unsupported=r.unsupported;
    trace.pairs=r.pairs;
    const auto& q=r.first;
    if(r.unsupported || r.eligible!=1 || -h*q.vn-q.gap<=quantum)return false;
    // Distinct research kind; never maps onto a former SDF cache key.
    m.contacts[m.count++]={q.a,q.b,q.n,q.gap,q.feature,ContactKind::SharpEdge};
    trace.admitted=true;
    return true;
}

// A near patch is rolling about an edge: support points open and close.
// Observe the fastest omitted witness on course to enter its base margin;
// do not apply it, displace any support, or change a priority class.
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

// Signal the established full-component impulse initializer only when
// that arrival is still clear after one free substep, the represented
// inward excursion is within slop and no contact opens by more than slop.
// Neither a seed nor an impulse is guaranteed. Scope is deliberately narrow.
inline bool front(const Body& a,const Body& b,double margin,double quantum,double h,
                   double slop,std::span<const Contact> raw,const ContactManifold& m) {
    const auto r=survey(a,b,margin,quantum,h,raw,m);
    if(!r.flag() || r.arrival<=0 || r.kept_min < -slop)return false;
    for(unsigned i=0;i<m.count;++i){
        const auto& c=m.contacts[i];
        if(-c.separation-h*linked_dispatch::speed(a,b,c)>slop)return false;
    }
    return true;
}

// Distinct from the above: a cold three-point impact. The smallest
// spanning patch has no redundant point to absorb a rolling load.
// Require every witness to be speculative and forecast to cross,
// and to span non-degenerate area in the first contact plane.
inline bool firstPatch(const Body& a,const Body& b,double margin,double quantum,double h,
                       const ContactManifold& m){
    if(a.is_static || b.is_static || a.sleeping || b.sleeping || m.count!=3)return false;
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
} // namespace voxics::coverage
