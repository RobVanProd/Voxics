#include "voxics/collision.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;
namespace {
void require(bool condition,const std::string& message) {
    if(!condition)throw std::runtime_error(message);
}
BrickMap box(IVec3 dimensions) {
    BrickMap map(dimensions,.1);
    for(int z=0;z<dimensions.z;++z)for(int y=0;y<dimensions.y;++y)
        for(int x=0;x<dimensions.x;++x)map.setVoxel(x,y,z,1);
    return map;
}
bool sameBits(double a,double b) {
    return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);
}
bool sameBits(Vec3 a,Vec3 b) {
    return sameBits(a.x,b.x)&&sameBits(a.y,b.y)&&sameBits(a.z,b.z);
}
bool sameContact(const Contact& a,const Contact& b) {
    return a.feature_id==b.feature_id && a.kind==b.kind && sameBits(a.local_a,b.local_a)
        && sameBits(a.local_b,b.local_b) && sameBits(a.normal,b.normal)
        && sameBits(a.separation,b.separation);
}
void sameManifold(const ContactManifold& a,const ContactManifold& b,const char* context) {
    require(a.count==b.count,std::string(context)+": manifold count changed");
    for(unsigned i=0;i<a.count;++i)
        require(sameContact(a.contacts[i],b.contacts[i]),
                std::string(context)+": contact identity, order or bits changed");
}
auto counters(const NarrowphaseStats& s) {
    return std::array{s.sdf_queries,s.candidate_contacts,s.duplicate_contacts,s.reduced_contacts,
        s.invalid_gradients,s.saturated_queries,s.outside_band_queries,s.omitted_normal_groups,
        s.rejected_speculative_normals,s.optimized_patches,s.patch_search_limit_hits,
        s.boundary_normal_queries,s.projection_probes,s.projection_face_tests,s.projection_failures,
        s.analytic_pairs,s.analytic_queries,s.analytic_refresh_queries,s.analytic_contacts,
        s.first_invalid_feature};
}
void sameStats(const NarrowphaseStats& a,const NarrowphaseStats& b,const char* context) {
    require(counters(a)==counters(b),std::string(context)+": requesting the pool changed work counters");
    require(sameBits(a.first_invalid_query,b.first_invalid_query)
            &&sameBits(a.first_invalid_distance,b.first_invalid_distance)
            &&a.first_invalid_status==b.first_invalid_status
            &&a.first_invalid_reverse==b.first_invalid_reverse,
            std::string(context)+": requesting the pool changed invalid-query metadata");
}
void validQueries(const NarrowphaseStats& s) {
    require(s.invalid_gradients==0&&s.saturated_queries==0&&s.outside_band_queries==0
            &&s.projection_failures==0,"known planar fixture produced an invalid SDF query");
}
Contact sentinel() {
    Contact c;
    c.feature_id=77;c.kind=ContactKind::QuantizedSdf;
    c.local_a={1,2,3};c.local_b={4,5,6};c.normal={0,1,0};c.separation=7;
    return c;
}
bool onBoxBoundary(Vec3 point,Vec3 extent) {
    bool on_face=false;
    for(std::size_t axis=0;axis<3;++axis) {
        if(point[axis]<-1e-12||point[axis]>extent[axis]+1e-12)return false;
        on_face=on_face||std::abs(point[axis])<=1e-12
                      ||std::abs(point[axis]-extent[axis])<=1e-12;
    }
    return on_face;
}
void sourceIdentities(const std::vector<Contact>& pool,const CollisionBodyView& a,
                      const CollisionBodyView& b,ContactKind expected_kind) {
    constexpr std::uint64_t reverse_bit=std::uint64_t{1}<<63;
    constexpr std::uint64_t optimized_bit=std::uint64_t{1}<<62;
    std::size_t originals=0;
    for(const Contact& c:pool) {
        require(c.kind==expected_kind,"raw pool changed a witness's contact kind");
        const bool reverse=(c.feature_id&reverse_bit)!=0;
        const auto& source=reverse?b:a;
        const Vec3 source_point=reverse?c.local_b:c.local_a;
        const std::uint64_t local_feature=c.feature_id&~reverse_bit;
        require(onBoxBoundary(source_point,source.shape->gridExtents()),
                "raw witness source anchor is not on its physical box surface");
        if((local_feature&optimized_bit)==0) {
            ++originals;
            const auto& samples=source.shape->surfaceSamples();
            const auto found=std::find_if(samples.begin(),samples.end(),[&](const SurfaceSample& sample) {
                return sample.feature_id==local_feature&&sameBits(sample.local_position,source_point);
            });
            require(found!=samples.end(),"original source feature ID and anchor no longer identify the same sample");
            if(expected_kind==ContactKind::AnalyticTop)
                require(found->is_corner,"analytical pool contains a non-corner source feature");
        } else {
            require(expected_kind==ContactKind::QuantizedSdf,
                    "analytical pool invented an optimized source witness");
        }
    }
    require(originals>0,"fixture did not exercise original source identities");
}
void rawPoolMatchesReduction(const std::vector<Contact>& pool,const ContactManifold& manifold,
                            const NarrowphaseStats& discovery,const CollisionBodyView& a,
                            double priority_margin) {
    require(pool.size()==discovery.candidate_contacts,"pool count differs from admitted raw candidates");
    require(pool.size()>manifold.count,"pool was reduced before being returned");
    const auto before=pool;
    NarrowphaseStats reduction;
    const auto repeated=reduceContacts(pool,a.transform,reduction,priority_margin);
    sameManifold(repeated,manifold,"raw-pool canonical reduction");
    require(reduction.duplicate_contacts==discovery.duplicate_contacts,
            "raw pool lost exact feature aliases before canonical reduction");
    require(reduction.reduced_contacts==discovery.reduced_contacts,
            "raw-pool reduction reports different output work");
    for(std::size_t i=0;i<pool.size();++i)
        require(sameContact(pool[i],before[i]),"reduction changed an immutable source witness");
    for(unsigned i=0;i<manifold.count;++i)
        require(std::any_of(pool.begin(),pool.end(),[&](const Contact& c) {
            return sameContact(c,manifold.contacts[i]);
        }),"reduced output introduced a source identity absent from the admitted pool");
}

struct Fixture {
    // Same physical dimensions and contact pose as the existing SDF contact test.
    CollisionShape ground{box({16,4,16})};
    CollisionShape chunk{box({4,4,4})};
    CollisionBodyView body{&chunk,{{.55,.39,.55},{}},false};
    CollisionBodyView floor{&ground,{},true};
};

void sdfOutputEquivalence(const Fixture& f) {
    NarrowphaseStats plain_stats,pool_stats;
    const auto plain=collide(f.body,f.floor,0,plain_stats,0,nullptr);
    std::vector<Contact> pool{sentinel()};
    const auto captured=collide(f.body,f.floor,0,pool_stats,0,&pool);
    require(captured.count>0&&captured.count<=8,"known SDF contact fixture did not produce a capped manifold");
    validQueries(plain_stats);validQueries(pool_stats);
    sameManifold(captured,plain,"SDF output pointer");sameStats(pool_stats,plain_stats,"SDF output pointer");
    require(pool_stats.sdf_queries>0&&pool_stats.analytic_queries==0,"SDF API changed collision method");
    rawPoolMatchesReduction(pool,captured,pool_stats,f.body,0);
    sourceIdentities(pool,f.body,f.floor,ContactKind::QuantizedSdf);
    require(std::any_of(pool.begin(),pool.end(),[](const Contact& c) {
        return (c.feature_id&(std::uint64_t{1}<<62))!=0;
    }),"SDF pool did not exercise admitted optimized witnesses");
    std::cout<<"PASS candidate_pool sdf raw="<<pool.size()<<" reduced="<<unsigned(captured.count)
             <<" sdf_queries="<<pool_stats.sdf_queries<<'\n';
}

void analyticalOutputEquivalence(const Fixture& f) {
    for(bool reverse:{false,true}) {
        const auto& a=reverse?f.floor:f.body;
        const auto& b=reverse?f.body:f.floor;
        NarrowphaseStats plain_stats,pool_stats;
        const auto plain=tryCollideAnalyticTop(a,b,.025,reverse?0:.2,reverse?.2:0,plain_stats,.025,nullptr);
        std::vector<Contact> pool{sentinel()};
        const auto captured=tryCollideAnalyticTop(a,b,.025,reverse?0:.2,reverse?.2:0,pool_stats,.025,&pool);
        require(plain.has_value()&&captured.has_value()&&captured->count>0,
                "known finite interior floor fixture was not eligible");
        sameManifold(*captured,*plain,"analytical output pointer");
        sameStats(pool_stats,plain_stats,"analytical output pointer");
        require(pool_stats.sdf_queries==0&&pool_stats.analytic_queries>0,
                "analytical pool extraction introduced SDF work");
        rawPoolMatchesReduction(pool,*captured,pool_stats,a,.025);
        sourceIdentities(pool,a,b,ContactKind::AnalyticTop);
        for(const Contact& c:pool)
            require(((c.feature_id>>63)!=0)==reverse,"analytical source-direction bit changed in raw output");
        std::cout<<"PASS candidate_pool analytic reverse="<<reverse<<" raw="<<pool.size()
                 <<" reduced="<<unsigned(captured->count)<<" plane_queries="<<pool_stats.analytic_queries<<'\n';
    }
}

void emptyAndIneligibleSemantics(const Fixture& f) {
    const Contact marker=sentinel();
    std::vector<Contact> pool{marker};
    CollisionBodyView far=f.body;far.transform.position={10,10,10};
    NarrowphaseStats separated_stats;
    const auto separated=collide(far,f.floor,.025,separated_stats,.025,&pool);
    require(separated.count==0&&pool.empty(),"SDF broadphase-empty return retained stale pool data");
    require(separated_stats.sdf_queries==0&&separated_stats.candidate_contacts==0,
            "SDF broadphase-empty pool extraction performed hidden queries");

    const CollisionShape empty_shape(BrickMap({4,4,4},.1));
    const CollisionBodyView empty{&empty_shape,{},false};
    pool={marker};NarrowphaseStats empty_stats;
    const auto empty_result=collide(empty,f.floor,.025,empty_stats,.025,&pool);
    require(empty_result.count==0&&pool.empty(),"empty-shape SDF return retained stale pool data");

    CollisionBodyView high=f.body;high.transform.position.y=2;
    pool={marker};NarrowphaseStats high_stats;
    const auto no_plane_contacts=tryCollideAnalyticTop(high,f.floor,.025,.2,0,high_stats,.025,&pool);
    require(no_plane_contacts.has_value()&&no_plane_contacts->count==0&&pool.empty(),
            "eligible empty analytical result failed to clear the output pool");
    require(high_stats.analytic_pairs==1&&high_stats.analytic_queries>0
            &&high_stats.candidate_contacts==0,"eligible empty plane result has incorrect work counters");

    // Same proven SDF geometry, but two dynamic views must decline the plane.
    CollisionBodyView dynamic_floor=f.floor;dynamic_floor.is_static=false;
    pool={marker};NarrowphaseStats fallback_stats;
    const auto ineligible=tryCollideAnalyticTop(f.body,dynamic_floor,0,.2,.2,fallback_stats,0,&pool);
    require(!ineligible.has_value()&&pool.size()==1&&sameContact(pool[0],marker),
            "ineligible analytical call changed caller-owned output before SDF fallback");
    require(fallback_stats.analytic_pairs==0&&fallback_stats.analytic_queries==0,
            "ineligible analytical call reported hidden contact work");
    const auto fallback=collide(f.body,dynamic_floor,0,fallback_stats,0,&pool);
    require(fallback.count>0&&pool.size()==fallback_stats.candidate_contacts,
            "ordinary SDF fallback failed to replace stale output with admitted witnesses");
    require(std::none_of(pool.begin(),pool.end(),[&](const Contact& c){return sameContact(c,marker);}),
            "ordinary SDF fallback appended to caller's stale sentinel");
    sourceIdentities(pool,f.body,dynamic_floor,ContactKind::QuantizedSdf);
    std::cout<<"PASS candidate_pool empty_sdf empty_plane ineligible_fallback\n";
}
} // namespace

int main() {
    try {
        const Fixture fixture;
        sdfOutputEquivalence(fixture);
        analyticalOutputEquivalence(fixture);
        emptyAndIneligibleSemantics(fixture);
        std::cout<<"PASS candidate_pool: exact output/work equivalence, raw reduction, source identities, empty and fallback semantics\n";
        return 0;
    }catch(const std::exception& error){std::cerr<<"FAIL candidate_pool: "<<error.what()<<'\n';return 1;}
}
