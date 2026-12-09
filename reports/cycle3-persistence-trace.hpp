#pragma once
// Diagnostic-only instrumentation. Never included by the production build.
#include "voxics/world.hpp"
#include <array>
#include <fstream>
#include <iomanip>
#include <map>
#include <string>

namespace voxics::trace3 {
inline bool enabled=true;
inline std::ofstream out;
inline std::uint64_t tick{};
inline unsigned substep{},iteration=999;
inline BodyId pair_a{},pair_b{},row_a{},row_b{};
inline std::uint64_t row_feature{},patch{};
inline const char* phase="none";
inline bool real_discovery=false;
inline std::map<std::uint64_t,std::uint64_t> patches;
inline unsigned max_penetrating_buckets{},max_penetrating_buckets_completed{};
inline std::uint64_t first_overflow_tick{};
inline unsigned first_overflow_substep{},first_overflow_count{};
inline BodyId first_overflow_a{},first_overflow_b{};
inline std::uint64_t overflow_calls{};
inline bool selected(){return enabled&&((tick>=36&&tick<=37&&pair_a==156&&pair_b==192)
    ||(tick>=40&&tick<=41&&(pair_a==28||pair_b==28)));}
inline void vec(Vec3 v){out<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}
inline void context(const char* event){
    out<<"{\"event\":\""<<event<<"\",\"tick\":"<<tick<<",\"substep\":"<<substep
       <<",\"iteration\":"<<iteration<<",\"phase\":\""<<phase<<"\",\"pair\":["<<pair_a<<','<<pair_b<<']';
}
inline void begin(const char* p,BodyId a,BodyId b,bool real){
    phase=p;pair_a=a;pair_b=b;real_discovery=real;patches.clear();patch=0;
}
inline void emitted(const Contact& c){if(selected())patches[c.feature_id]=patch;}
inline void contact(const Contact& c){
    out<<"{\"feature\":\""<<c.feature_id<<"\",\"patch\":\""<<patches[c.feature_id]
       <<"\",\"gap\":"<<c.separation<<",\"normal\":";vec(c.normal);
    out<<",\"local_a\":";vec(c.local_a);out<<",\"local_b\":";vec(c.local_b);out<<'}';
}
template<class Bucket> void candidates(const std::vector<Contact>& c,Bucket bucket){
    if(!enabled)return;
    std::array<bool,14> active{};
    for(const auto& x:c)if(x.separation<0)active[static_cast<unsigned>(bucket(x.normal))]=true;
    unsigned n=0;for(bool x:active)n+=x;
    if(real_discovery){
        max_penetrating_buckets=std::max(max_penetrating_buckets,n);
        if(tick<=40)max_penetrating_buckets_completed=std::max(max_penetrating_buckets_completed,n);
        if(n>8){
            ++overflow_calls;
            if(!first_overflow_tick){first_overflow_tick=tick;first_overflow_substep=substep;
                first_overflow_a=pair_a;first_overflow_b=pair_b;first_overflow_count=n;}
        }
    }
    if(!selected())return;
    context("candidates");out<<",\"real_discovery\":"<<(real_discovery?"true":"false")
        <<",\"penetrating_buckets\":"<<n<<",\"rows\":[";
    bool first=true;for(const auto& x:c){if(!first)out<<',';first=false;contact(x);}out<<"]}\n";
}
inline void reduced(const ContactManifold& m){
    if(!selected())return;
    context("reduced");out<<",\"rows\":[";
    for(unsigned i=0;i<m.count;++i){if(i)out<<',';contact(m.contacts[i]);}out<<"]}\n";
}
inline void motion(const Body& b,Vec3 translation,Vec3 rotation,double radius,double cumulative,const char* stage){
    if(!enabled||tick!=41||b.id!=28)return;
    out<<"{\"event\":\"motion\",\"tick\":"<<tick<<",\"substep\":"<<substep
       <<",\"iteration\":"<<iteration<<",\"stage\":\""<<stage<<"\",\"body\":"<<b.id
       <<",\"row_pair\":["<<row_a<<','<<row_b<<"],\"feature\":\""<<row_feature
       <<"\",\"translation_length\":"<<length(translation)<<",\"rotation_angle\":"<<length(rotation)
       <<",\"radius\":"<<radius<<",\"rotation_charge\":"<<radius*length(rotation)
       <<",\"cumulative_m\":"<<cumulative<<",\"cumulative_voxels\":"<<cumulative/b.map.voxelSize()
       <<",\"translation\":";vec(translation);out<<",\"rotation\":";vec(rotation);
    out<<",\"position_before\":";vec(b.position);out<<"}\n";
}
template<class Row> void correction(const Row& c){
    row_a=c.key.a;row_b=c.key.b;row_feature=c.contact.feature_id;
    if(!enabled||!((tick>=36&&tick<=37&&(row_a==156||row_b==156||row_a==192||row_b==192))
        ||(tick>=40&&tick<=41&&(row_a==28||row_b==28))))return;
    out<<"{\"event\":\"correction\",\"tick\":"<<tick<<",\"substep\":"<<substep
       <<",\"iteration\":"<<iteration<<",\"pair\":["<<row_a<<','<<row_b<<"],\"feature\":\""
       <<row_feature<<"\",\"gap\":"<<c.contact.separation<<",\"normal\":";vec(c.contact.normal);out<<"}\n";
}
template<class Rows> void probe(const std::vector<Body>& bodies,const Rows& rows,const char* p,
                               BodyId changed_a=0,BodyId changed_b=0,std::uint64_t changed_feature=0){
    if(!enabled||tick<36||tick>37||bodies.size()<=192)return;
    const auto& a=bodies[156];const auto& b=bodies[192];
    begin(p,156,192,false);
    NarrowphaseStats stats{};
    const auto fresh=collide({a.shape.get(),a.gridTransform()},{b.shape.get(),b.gridTransform()},.025,stats);
    double deepest=0;std::uint64_t deepest_feature=0;
    for(unsigned i=0;i<fresh.count;++i)if(-fresh.contacts[i].separation>deepest){deepest=-fresh.contacts[i].separation;deepest_feature=fresh.contacts[i].feature_id;}
    context("probe");out<<",\"changed_pair\":["<<changed_a<<','<<changed_b<<"],\"changed_feature\":\""
       <<changed_feature<<"\",\"fresh_depth\":"<<deepest<<",\"fresh_deepest_feature\":\""<<deepest_feature
       <<"\",\"retained\":[";
    bool first=true;double retained=0;
    for(const auto& c:rows)if(c.key.a==156&&c.key.b==192){
        const bool reverse=(c.contact.feature_id>>63)!=0;
        const Body& source=reverse?b:a;const Body& target=reverse?a:b;
        const Vec3 local=reverse?c.contact.local_b:c.contact.local_a;
        const auto q=target.shape->querySdf(target.gridTransform().inverse(source.gridTransform().apply(local)));
        if(!first)out<<',';
        first=false;
        out<<"{\"feature\":\""<<c.contact.feature_id<<"\",\"gap\":"<<q.distance<<",\"status\":"<<unsigned(q.status)<<",\"source_local\":";vec(local);out<<'}';
        if(q.status==SdfStatus::Valid)retained=std::max(retained,-q.distance);
    }
    const Vec3 final_source{0.09380293027270697,0,0.37471383620111454};
    const auto watch=a.shape->querySdf(a.gridTransform().inverse(b.gridTransform().apply(final_source)));
    out<<"],\"retained_depth\":"<<retained<<",\"fixed_final_source_gap\":"<<watch.distance
       <<",\"fixed_final_source_status\":"<<unsigned(watch.status)<<",\"position_a\":";vec(a.position);
    out<<",\"position_b\":";vec(b.position);out<<"}\n";
}
inline void summary(){
    out<<"{\"event\":\"bucket_summary\",\"scope\":\"actual discoveries; completed40 and aborted41 separated\",\"max_penetrating_buckets_completed\":"
       <<max_penetrating_buckets_completed<<",\"max_penetrating_buckets_including_partial\":"<<max_penetrating_buckets
       <<",\"overflow_calls\":"<<overflow_calls<<",\"first_overflow_tick\":"<<first_overflow_tick
       <<",\"first_overflow_substep\":"<<first_overflow_substep<<",\"first_overflow_pair\":["<<first_overflow_a<<','<<first_overflow_b
       <<"],\"first_overflow_count\":"<<first_overflow_count<<"}\n";
}
}
