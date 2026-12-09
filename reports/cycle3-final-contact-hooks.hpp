#pragma once
// Read-only diagnostics for frozen 9fd6f79. Extra queries and SAT measurements
// never supply response or update production counters, bodies or contact pools.
#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <ostream>
#include <string>
#include <vector>

namespace voxics::final_contact_trace {
inline std::uint64_t tick{};
inline unsigned substep{},iteration=999;
inline std::ostream* stream=nullptr;
inline std::vector<Contact> discovered_pool;
inline std::uint64_t pool_tick{};
inline unsigned pool_substep=999;
inline double base_margin{},full_margin{};

inline bool active(){return stream&&tick>=130&&tick<=131;}
inline bool pair(BodyId a,BodyId b){return a==24&&b==60;}
inline void scalar(double x) {
    if(std::isfinite(x))*stream<<x;
    else if(std::isnan(x))*stream<<"\"NaN\"";
    else *stream<<(x>0?"\"Infinity\"":"\"-Infinity\"");
}
inline void vec(Vec3 v){*stream<<'[';scalar(v.x);*stream<<',';scalar(v.y);*stream<<',';scalar(v.z);*stream<<']';}
inline void ivec(IVec3 v){*stream<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}
inline void quat(Quat q){*stream<<'[';scalar(q.w);*stream<<',';scalar(q.x);*stream<<',';scalar(q.y);*stream<<',';scalar(q.z);*stream<<']';}
inline void string(const std::string& s) {
    *stream<<'"';
    for(char c:s){if(c=='"'||c=='\\')*stream<<'\\';if(c=='\n')*stream<<"\\n";else *stream<<c;}
    *stream<<'"';
}
inline void prefix(const char* event,const char* phase) {
    *stream<<std::setprecision(17)<<"{\"event\":\""<<event<<"\",\"tick\":"<<tick
           <<",\"substep\":"<<substep<<",\"iteration\":"<<iteration
           <<",\"phase\":\""<<phase<<"\",\"pair\":[24,60]";
}
inline void body(const Body& b) {
    *stream<<"{\"id\":"<<b.id<<",\"position_com\":";vec(b.position);
    *stream<<",\"grid_origin\":";vec(b.gridTransform().position);
    *stream<<",\"orientation_wxyz\":";quat(b.orientation);
    *stream<<",\"linear\":";vec(b.linear_velocity);*stream<<",\"angular\":";vec(b.angular_velocity);
    *stream<<",\"local_com\":";vec(b.local_com);*stream<<",\"voxel_size\":";scalar(b.map.voxelSize());
    *stream<<",\"sleeping\":"<<(b.sleeping?"true":"false")<<'}';
}
inline void contact(const Contact& c) {
    *stream<<"{\"feature_id\":\""<<c.feature_id<<"\",\"kind\":"<<unsigned(c.kind)
           <<",\"separation_m\":";scalar(c.separation);
    *stream<<",\"local_a\":";vec(c.local_a);*stream<<",\"local_b\":";vec(c.local_b);
    *stream<<",\"normal_b_to_a\":";vec(c.normal);*stream<<'}';
}
inline void contacts(const std::vector<Contact>& rows) {
    *stream<<'[';for(std::size_t i=0;i<rows.size();++i){if(i)*stream<<',';contact(rows[i]);}*stream<<']';
}
inline void manifold(const ContactManifold& rows) {
    *stream<<'[';for(unsigned i=0;i<rows.count;++i){if(i)*stream<<',';contact(rows.contacts[i]);}*stream<<']';
}
struct PairSat {double depth{};IVec3 voxel_a{},voxel_b{};};
inline PairSat sat(const Body& a,const Body& b) {
    using namespace overlap_oracle_detail;
    const auto x=frame(a),y=frame(b);
    PairSat result;
    if(!x.bounds.overlaps(y.bounds))return result;
    const double ha=a.map.voxelSize(),hb=b.map.voxelSize();
    const PairAxes axes(x.axes,ha,y.axes,hb);
    for(IVec3 p:x.occupied) {
        const Vec3 ca=x.grid.apply({(p.x+.5)*ha,(p.y+.5)*ha,(p.z+.5)*ha});
        for(IVec3 q:y.occupied) {
            const Vec3 cb=y.grid.apply({(q.x+.5)*hb,(q.y+.5)*hb,(q.z+.5)*hb});
            const auto overlap=axes.overlap(cb-ca);
            if(overlap&&*overlap>result.depth)result={*overlap,p,q};
        }
    }
    return result;
}
inline void geometry(const Body& a,const Body& b) {
    const auto measure=sat(a,b);
    *stream<<",\"sat_overlap_m\":";scalar(measure.depth);
    *stream<<",\"sat_voxel_a\":";ivec(measure.voxel_a);
    *stream<<",\"sat_voxel_b\":";ivec(measure.voxel_b);
    *stream<<",\"a\":";body(a);*stream<<",\"b\":";body(b);
}

inline void coverage(const Contact& fresh,const std::vector<Contact>& pool) {
    const bool reverse=(fresh.feature_id>>63)!=0;
    const Vec3 point=reverse?fresh.local_b:fresh.local_a;
    bool identity=false,exact_point=false;
    double nearest=std::numeric_limits<double>::infinity();
    std::uint64_t nearest_feature{};
    for(const Contact& witness:pool) {
        if(witness.kind!=fresh.kind||((witness.feature_id>>63)!=0)!=reverse)continue;
        const Vec3 old_point=reverse?witness.local_b:witness.local_a;
        if(witness.feature_id==fresh.feature_id&&old_point==point)identity=true;
        if(old_point==point)exact_point=true;
        const double distance=length(old_point-point);
        if(distance<nearest||(distance==nearest&&witness.feature_id<nearest_feature)) {
            nearest=distance;nearest_feature=witness.feature_id;
        }
    }
    *stream<<",\"in_original_pool_identity\":"<<(identity?"true":"false")
           <<",\"in_original_pool_source_point\":"<<(exact_point?"true":"false")
           <<",\"nearest_pool_source_distance_m\":";scalar(nearest);
    *stream<<",\"nearest_pool_feature_id\":\""<<nearest_feature<<'"';
}

inline void query(const Contact& c,const Body& a,const Body& b,bool include_coverage) {
    *stream<<"{\"contact\":";contact(c);
    const bool reverse=(c.feature_id>>63)!=0;
    const Body& source=reverse?b:a;const Body& target=reverse?a:b;
    const Vec3 local=reverse?c.local_b:c.local_a;
    const Vec3 p=target.gridTransform().inverse(source.gridTransform().apply(local));
    *stream<<",\"source_local\":";vec(local);
    *stream<<",\"target_query_local\":";vec(p);
    try {
        const SdfQuery q=target.shape->querySdf(p);
        *stream<<",\"status\":"<<unsigned(q.status)<<",\"distance_m\":";scalar(q.distance);
        *stream<<",\"field_value_m\":";scalar(q.field_value);
        *stream<<",\"field_gradient\":";vec(q.field_gradient);
        *stream<<",\"response_normal_local\":";vec(q.normal_local);
        *stream<<",\"field_probes\":"<<q.field_probes
               <<",\"projection_probes\":"<<q.projection_probes
               <<",\"projection_face_tests\":"<<q.projection_face_tests;
    }catch(const std::exception& error){*stream<<",\"query_fault\":";string(error.what());}
    if(include_coverage)coverage(c,discovered_pool);
    *stream<<'}';
}
inline void queried(const std::vector<Contact>& rows,const Body& a,const Body& b,bool include_coverage) {
    *stream<<'[';
    for(std::size_t i=0;i<rows.size();++i){if(i)*stream<<',';query(rows[i],a,b,include_coverage);}
    *stream<<']';
}

inline void discovery(const Body& a,const Body& b,double base,double full,
                      const std::vector<Contact>& pool,const ContactManifold& selected) {
    if(!active()||!pair(a.id,b.id))return;
    discovered_pool=pool;pool_tick=tick;pool_substep=substep;base_margin=base;full_margin=full;
    prefix("discovery","discovery");geometry(a,b);
    *stream<<",\"base_margin_m\":";scalar(base);*stream<<",\"full_margin_m\":";scalar(full);
    *stream<<",\"original_pool\":";queried(pool,a,b,false);
    *stream<<",\"selected\":";manifold(selected);*stream<<"}\n";stream->flush();
}
inline void refresh(const Body& a,const Body& b,const std::vector<Contact>& original,
                    const std::vector<Contact>& current,const ContactManifold& selected,
                    unsigned pass,bool final) {
    if(!active()||!pair(a.id,b.id))return;
    prefix("refresh",final?"final_refresh":"position_refresh");geometry(a,b);
    *stream<<",\"pass\":"<<pass<<",\"final\":"<<(final?"true":"false")
           <<",\"original_count\":"<<original.size()<<",\"current_pool\":";
    queried(current,a,b,true);
    *stream<<",\"selected\":";manifold(selected);*stream<<"}\n";stream->flush();
}
template<class Rows>
inline void stage(const std::vector<Body>& bodies,const Rows& rows,const char* phase,
                  BodyId changed_a=0,BodyId changed_b=0,std::uint64_t feature=0) {
    if(!active()||bodies.size()<=60)return;
    if(feature&&changed_a!=24&&changed_a!=60&&changed_b!=24&&changed_b!=60)return;
    const Body& a=bodies[24];const Body& b=bodies[60];
    if(!pair(a.id,b.id))return;
    std::vector<Contact> selected;
    for(const auto& row:rows)if(pair(row.key.a,row.key.b))selected.push_back(row.contact);
    ContactManifold fresh;
    std::vector<Contact> raw;
    NarrowphaseStats stats;
    std::string fault;
    const double margin=.25*std::min(a.map.voxelSize(),b.map.voxelSize());
    try {
        fresh=collide({a.shape.get(),a.gridTransform(),a.is_static},
                      {b.shape.get(),b.gridTransform(),b.is_static},margin,stats,margin,&raw);
    }catch(const std::exception& error){fault=error.what();}
    prefix("stage",phase);geometry(a,b);
    *stream<<",\"changed_pair\":["<<changed_a<<','<<changed_b<<"],\"changed_feature\":\""<<feature<<'"'
           <<",\"pool_tick\":"<<pool_tick<<",\"pool_substep\":"<<pool_substep
           <<",\"original_count\":"<<discovered_pool.size()<<",\"selected_current\":";
    queried(selected,a,b,true);
    *stream<<",\"original_pool_current\":";queried(discovered_pool,a,b,false);
    *stream<<",\"fresh_fault\":";string(fault);
    *stream<<",\"fresh_selected\":";manifold(fresh);
    *stream<<",\"fresh_raw\":";queried(raw,a,b,true);
    *stream<<",\"diagnostic_sdf_queries\":"<<stats.sdf_queries
           <<",\"diagnostic_optimized_patches\":"<<stats.optimized_patches
           <<",\"diagnostic_patch_search_limit_hits\":"<<stats.patch_search_limit_hits;
    *stream<<"}\n";stream->flush();
}
} // namespace voxics::final_contact_trace
