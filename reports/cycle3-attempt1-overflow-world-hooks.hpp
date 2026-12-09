#pragma once
#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include "cycle3-attempt1-overflow-hooks.hpp"
#include <fstream>
#include <iomanip>
#include <string>

namespace voxics::overflow_world {
inline std::ofstream out;
inline bool enabled=true;
inline std::uint64_t tick{};
inline unsigned substep{},iteration=999;
inline BodyId row_a{},row_b{};
inline std::uint64_t row_feature{};
inline bool target(BodyId a,BodyId b) {
    return (a==55&&b==91)||(a==72&&b==108);
}
inline bool interesting(BodyId id) {return id==55||id==91||id==72||id==108;}
inline void vec(std::ostream& o,Vec3 v){o<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}
inline void quat(std::ostream& o,Quat q){o<<'['<<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<']';}
inline void string(std::ostream& o,const std::string& s) {
    o<<'"';for(char c:s){if(c=='"'||c=='\\')o<<'\\';if(c=='\n')o<<"\\n";else o<<c;}o<<'"';
}
inline void body(std::ostream& o,const Body& b) {
    o<<"{\"id\":"<<b.id<<",\"position_com\":";vec(o,b.position);
    o<<",\"grid_origin\":";vec(o,b.gridTransform().position);
    o<<",\"orientation\":";quat(o,b.orientation);
    o<<",\"linear\":";vec(o,b.linear_velocity);o<<",\"angular\":";vec(o,b.angular_velocity);
    o<<",\"local_com\":";vec(o,b.local_com);
    o<<",\"mass\":"<<b.mass<<",\"sleeping\":"<<(b.sleeping?"true":"false")<<'}';
}
inline double sat(const Body& a,const Body& b) {
    using namespace overlap_oracle_detail;
    const auto x=frame(a),y=frame(b);
    if(!x.bounds.overlaps(y.bounds))return 0;
    const double ha=a.map.voxelSize(),hb=b.map.voxelSize();
    PairAxes axes(x.axes,ha,y.axes,hb);
    double result=0;
    for(auto p:x.occupied) {
        const Vec3 ca=x.grid.apply({(p.x+.5)*ha,(p.y+.5)*ha,(p.z+.5)*ha});
        for(auto q:y.occupied) {
            const Vec3 cb=y.grid.apply({(q.x+.5)*hb,(q.y+.5)*hb,(q.z+.5)*hb});
            const auto overlap=axes.overlap(cb-ca);if(overlap)result=std::max(result,*overlap);
        }
    }
    return result;
}
inline void context(const char* event,const char* phase,BodyId a,BodyId b) {
    out<<"{\"event\":\""<<event<<"\",\"tick\":"<<tick<<",\"substep\":"<<substep
       <<",\"iteration\":"<<iteration<<",\"phase\":\""<<phase<<"\",\"pair\":["<<a<<','<<b<<']';
}
inline void discovery(const Body& a,const Body& b,double margin,double travel_a,double travel_b) {
    overflow_trace::context={tick,substep,a.id,b.id};
    overflow_trace::real_discovery=true;overflow_trace::phase="discovery";
    if(!enabled||!target(a.id,b.id))return;
    context("discovery_input","discovery",a.id,b.id);
    out<<",\"base_margin_m\":"<<margin<<",\"travel_a_m\":"<<travel_a
       <<",\"travel_b_m\":"<<travel_b<<",\"discovery_margin_m\":"<<margin+travel_a+travel_b
       <<",\"sat_m\":"<<sat(a,b)<<",\"a\":";body(out,a);out<<",\"b\":";body(out,b);out<<"}\n";
}
template<class Rows> void probe(const std::vector<Body>& bodies,const Rows& rows,const char* phase,
                                BodyId changed_a=0,BodyId changed_b=0,std::uint64_t changed_feature=0) {
    if(!enabled||tick<26||tick>29||bodies.size()<=108)return;
    const auto saved_context=overflow_trace::context;
    const bool saved_real=overflow_trace::real_discovery;
    const char* saved_phase=overflow_trace::phase;
    auto* saved_stream=overflow_trace::stream;
    for(const auto& [ia,ib]:{std::pair<BodyId,BodyId>{55,91},{72,108}}) {
        if(changed_feature && changed_a!=ia&&changed_b!=ia&&changed_a!=ib&&changed_b!=ib)continue;
        const Body& a=bodies[ia];const Body& b=bodies[ib];
        overflow_trace::context={tick,substep,ia,ib};
        overflow_trace::real_discovery=false;overflow_trace::phase=phase;
        // Keep per-correction probes compact; stage boundaries retain raw geometry.
        if(changed_feature)overflow_trace::stream=nullptr;
        ContactManifold fresh;NarrowphaseStats stats{};std::string error;
        try {fresh=collide({a.shape.get(),a.gridTransform(),a.is_static},
                          {b.shape.get(),b.gridTransform(),b.is_static},.025,stats,.025);}
        catch(const std::exception& e){error=e.what();}
        double fresh_depth=0;for(unsigned i=0;i<fresh.count;++i)fresh_depth=std::max(fresh_depth,-fresh.contacts[i].separation);
        context("probe",phase,ia,ib);
        out<<",\"changed_pair\":["<<changed_a<<','<<changed_b<<"],\"changed_feature\":\""<<changed_feature
           <<"\",\"sat_m\":"<<sat(a,b)<<",\"fresh_depth_m\":"<<fresh_depth
           <<",\"fresh_fault\":";string(out,error);
        out<<",\"fresh\":[";
        for(unsigned i=0;i<fresh.count;++i){if(i)out<<',';const auto& c=fresh.contacts[i];
            out<<"{\"feature\":\""<<c.feature_id<<"\",\"gap_m\":"<<c.separation<<",\"normal\":";vec(out,c.normal);out<<'}';}
        out<<"],\"retained\":[";bool first=true;double retained_depth=0;
        for(const auto& c:rows)if(c.key.a==ia&&c.key.b==ib) {
            const bool reverse=(c.contact.feature_id>>63)!=0;
            const Body& source=reverse?b:a;const Body& target_body=reverse?a:b;
            const Vec3 local=reverse?c.contact.local_b:c.contact.local_a;
            const auto q=target_body.shape->querySdf(target_body.gridTransform().inverse(source.gridTransform().apply(local)));
            if(!first)out<<',';
            first=false;
            out<<"{\"feature\":\""<<c.contact.feature_id<<"\",\"gap_m\":"<<q.distance
               <<",\"stored_gap_m\":"<<c.contact.separation<<",\"status\":"<<unsigned(q.status)
               <<",\"normal_impulse\":"<<c.normal_impulse<<",\"source_local\":";vec(out,local);out<<'}';
            if(q.status==SdfStatus::Valid)retained_depth=std::max(retained_depth,-q.distance);
        }
        out<<"],\"retained_depth_m\":"<<retained_depth<<",\"a\":";body(out,a);out<<",\"b\":";body(out,b);out<<"}\n";
        overflow_trace::stream=saved_stream;
    }
    overflow_trace::context=saved_context;overflow_trace::real_discovery=saved_real;
    overflow_trace::phase=saved_phase;overflow_trace::stream=saved_stream;
}
template<class Row> void correction(const Row& c) {
    row_a=c.key.a;row_b=c.key.b;row_feature=c.contact.feature_id;
    if(!enabled||tick<26||tick>29||(!interesting(row_a)&&!interesting(row_b)))return;
    context("correction","position",row_a,row_b);
    out<<",\"feature\":\""<<row_feature<<"\",\"gap_m\":"<<c.contact.separation<<",\"normal\":";
    vec(out,c.contact.normal);out<<"}\n";
}
inline void motion(const Body& b,Vec3 translation,Vec3 rotation,double radius,double cumulative,const char* stage) {
    if(!enabled||tick<26||tick>29||!interesting(b.id))return;
    context("motion",stage,row_a,row_b);
    out<<",\"body\":"<<b.id<<",\"feature\":\""<<row_feature<<"\",\"translation\":";vec(out,translation);
    out<<",\"rotation\":";vec(out,rotation);out<<",\"translation_m\":"<<length(translation)
       <<",\"rotation_bound_m\":"<<radius*length(rotation)<<",\"cumulative_m\":"<<cumulative<<"}\n";
}
} // namespace voxics::overflow_world
