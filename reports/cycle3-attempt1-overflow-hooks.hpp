#pragma once

// Diagnostic serialization only. Included by isolated frozen-source copies;
// never part of the production engine build or response calculation.
#include "voxics/collision.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <ostream>

namespace voxics::overflow_trace {
struct Context {
    std::uint64_t tick{};
    unsigned substep{};
    std::uint32_t body_a{},body_b{};
};
inline Context context;
inline std::ostream* stream=nullptr;
inline bool real_discovery=true;
inline const char* phase="discovery";
inline std::uint64_t call_id{};

inline bool active() {
    return stream && ((context.body_a==72 && context.body_b==108)
                   || (context.body_a==55 && context.body_b==91));
}
inline int normalBucket(Vec3 n) {
    constexpr double c=0.57735026918962576451;
    constexpr std::array<Vec3,14> directions{{
        {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1},
        {c,c,c},{c,c,-c},{c,-c,c},{c,-c,-c},
        {-c,c,c},{-c,c,-c},{-c,-c,c},{-c,-c,-c}}};
    int best=0;
    double score=dot(n,directions[0]);
    for(int i=1;i<14;++i) {
        const double candidate=dot(n,directions[static_cast<std::size_t>(i)]);
        if(candidate>score){score=candidate;best=i;}
    }
    return best;
}
inline void number(double value) {
    if(std::isfinite(value))*stream<<value;
    else if(std::isnan(value))*stream<<"\"NaN\"";
    else *stream<<(value>0?"\"Infinity\"":"\"-Infinity\"");
}
inline void vec(Vec3 v) {
    *stream<<'[';number(v.x);*stream<<',';number(v.y);*stream<<',';number(v.z);*stream<<']';
}
inline void quat(Quat q) {
    *stream<<'[';number(q.w);*stream<<',';number(q.x);*stream<<',';
    number(q.y);*stream<<',';number(q.z);*stream<<']';
}
inline void prefix(const char* event) {
    *stream<<std::setprecision(17)<<"{\"event\":\""<<event<<"\",\"call_id\":"<<call_id
           <<",\"tick\":"<<context.tick<<",\"substep\":"<<context.substep
           <<",\"body_a\":"<<context.body_a<<",\"body_b\":"<<context.body_b
           <<",\"real_discovery\":"<<(real_discovery?"true":"false")
           <<",\"phase\":\""<<phase<<'"';
}
inline void view(const CollisionBodyView& body) {
    *stream<<"{\"grid_origin\":";vec(body.transform.position);
    *stream<<",\"orientation_wxyz\":";quat(body.transform.rotation);
    *stream<<",\"is_static\":"<<(body.is_static?"true":"false")
           <<",\"voxel_size\":";number(body.shape->voxelSize());
    *stream<<",\"grid_extents\":";vec(body.shape->gridExtents());
    *stream<<",\"local_bounds_min\":";vec(body.shape->localBounds().min);
    *stream<<",\"local_bounds_max\":";vec(body.shape->localBounds().max);
    *stream<<",\"surface_sample_count\":"<<body.shape->surfaceSamples().size()<<'}';
}
inline void sdf(const SdfQuery& q) {
    *stream<<"{\"distance_m\":";number(q.distance);
    *stream<<",\"field_value_m\":";number(q.field_value);
    *stream<<",\"field_gradient\":";vec(q.field_gradient);
    *stream<<",\"normal_local\":";vec(q.normal_local);
    *stream<<",\"boundary_normal\":"<<(q.boundary_normal?"true":"false")
           <<",\"status\":"<<static_cast<unsigned>(q.status)
           <<",\"field_probes\":"<<q.field_probes
           <<",\"projection_probes\":"<<q.projection_probes<<'}';
}
inline void contact(const Contact& c) {
    *stream<<"{\"feature_id\":\""<<c.feature_id<<"\",\"kind\":"<<static_cast<unsigned>(c.kind)
           <<",\"separation_m\":";number(c.separation);
    *stream<<",\"bucket\":"<<normalBucket(c.normal)<<",\"normal_b_to_a\":";vec(c.normal);
    *stream<<",\"local_a\":";vec(c.local_a);
    *stream<<",\"local_b\":";vec(c.local_b);*stream<<'}';
}
inline void begin(const CollisionBodyView& a,const CollisionBodyView& b,
                  double margin,double priority_margin) {
    if(!active())return;
    ++call_id;
    prefix("begin");
    *stream<<",\"margin_m\":";number(margin);
    *stream<<",\"priority_margin_m\":";number(priority_margin);
    *stream<<",\"a\":";view(a);*stream<<",\"b\":";view(b);*stream<<"}\n";
}
inline void candidate(std::size_t index,const SurfaceSample& sample,Vec3 target_point,
                      const SdfQuery& raw,const SdfQuery& projected,const Contact& c,
                      const CollisionBodyView& source,const CollisionBodyView& target,
                      bool reverse) {
    if(!active())return;
    prefix("candidate");
    *stream<<",\"index\":"<<index<<",\"reverse\":"<<(reverse?"true":"false")
           <<",\"source_sample_feature_id\":\""<<sample.feature_id
           <<"\",\"source_incident_normal_mask\":"<<unsigned(sample.incident_normal_mask)
           <<",\"source_is_corner\":"<<(sample.is_corner?"true":"false")
           <<",\"source_local\":";vec(sample.local_position);
    *stream<<",\"target_query_local\":";vec(target_point);
    const Vec3 required_outward=-inverseRotate(source.transform.rotation,
                                              rotate(target.transform.rotation,projected.normal_local));
    *stream<<",\"required_source_outward_local\":";vec(required_outward);
    *stream<<",\"raw\":";sdf(raw);
    *stream<<",\"projected\":";sdf(projected);
    *stream<<",\"contact\":";contact(c);*stream<<"}\n";
}
inline void reduction(const std::vector<Contact>& candidates,double priority_margin,
                      unsigned penetrating_buckets) {
    if(!active())return;
    prefix("reduction");
    *stream<<",\"candidate_count\":"<<candidates.size()
           <<",\"penetrating_buckets\":"<<penetrating_buckets
           <<",\"priority_margin_m\":";number(priority_margin);
    *stream<<",\"buckets\":[";
    for(int bucket=0;bucket<14;++bucket) {
        if(bucket)*stream<<',';
        std::array<std::size_t,3> counts{};
        std::size_t deepest=std::numeric_limits<std::size_t>::max();
        for(std::size_t i=0;i<candidates.size();++i) {
            const auto& c=candidates[i];
            if(normalBucket(c.normal)!=bucket)continue;
            const unsigned category=c.separation<0?0U:(c.separation<=priority_margin?1U:2U);
            ++counts[category];
            if(c.separation<0 && (deepest==std::numeric_limits<std::size_t>::max()
               || c.separation<candidates[deepest].separation
               || (c.separation==candidates[deepest].separation
                   && c.feature_id<candidates[deepest].feature_id)))deepest=i;
        }
        *stream<<"{\"bucket\":"<<bucket<<",\"class_counts\":["<<counts[0]<<','<<counts[1]<<','<<counts[2]<<']';
        if(deepest!=std::numeric_limits<std::size_t>::max())
            *stream<<",\"deepest_penetrating_index\":"<<deepest
                   <<",\"deepest_penetrating_feature_id\":\""<<candidates[deepest].feature_id<<'"';
        *stream<<'}';
    }
    *stream<<"]}\n";
    stream->flush();
}
inline void retained(const ContactManifold& manifold) {
    if(!active())return;
    prefix("retained");*stream<<",\"count\":"<<unsigned(manifold.count)<<",\"contacts\":[";
    for(unsigned i=0;i<manifold.count;++i){if(i)*stream<<',';contact(manifold.contacts[i]);}
    *stream<<"]}\n";
    stream->flush();
}
} // namespace voxics::overflow_trace
