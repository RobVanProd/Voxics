// Cache identity/impulse-accounting tests. Synthetic cached rows below exercise
// matcher guards; they are not a rubble or sleeping qualification fixture.
#include "voxics/world.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <vector>

namespace voxics {
struct Cycle5CacheTestAccess {
    using Key=World::ContactKey;
    using Entry=World::CachedContact;
    using Miss=World::CacheMiss;
    static Key pair() {return {1,2,3,4,0,ContactKind::QuantizedSdf};}
    static Entry old(std::uint64_t feature,Vec3 a={},Vec3 b={}) {
        auto key=pair();key.feature=feature;
        return {key,{{0,1,0},{.1,0,0},2,a,b}};
    }
    static auto match(const ContactManifold& current,const std::vector<Entry>& previous) {
        return World::matchContactCache(current,previous,pair(),.005,.005);
    }
    static auto cache(const World& world) {return world.cache_;}
    static void shift(World& world,BodyId body,Vec3 offset) {world.mutableBody(body).position+=offset;}
    static void changeAnchor(World& world) {world.cache_.begin()->second.local_a.x+=.001;}
    static bool sameCache(const World& world,const decltype(World::cache_)& previous) {
        if(world.cache_.size()!=previous.size())return false;
        auto a=world.cache_.begin(),b=previous.begin();
        for(;a!=world.cache_.end();++a,++b) {
            if(a->first!=b->first)return false;
            const auto& x=a->second;const auto& y=b->second;
            if(x.normal!=y.normal || x.tangent!=y.tangent || x.normal_impulse!=y.normal_impulse
                || x.local_a!=y.local_a || x.local_b!=y.local_b)return false;
        }
        return true;
    }
};
} // namespace voxics

using namespace voxics;
namespace {
using Access=Cycle5CacheTestAccess;
void require(bool value,const char* message) {if(!value)throw std::runtime_error(message);}
Contact contact(std::uint64_t feature,Vec3 a={},Vec3 b={}) {
    Contact c;c.feature_id=feature;c.normal={0,1,0};c.local_a=a;c.local_b=b;c.separation=-.001;return c;
}
ContactManifold manifold(std::initializer_list<Contact> contacts) {
    ContactManifold m;
    for(const auto& c:contacts)m.contacts[m.count++]=c;
    return m;
}
BrickMap box(IVec3 dimensions) {
    BrickMap m(dimensions,.1);
    for(int z=0;z<dimensions.z;++z)for(int y=0;y<dimensions.y;++y)for(int x=0;x<dimensions.x;++x)
        m.setVoxel(x,y,z,1);
    return m;
}
void accounting(const StepMetrics& m) {
    const auto cold=m.warm_cold_no_pair+m.warm_cold_revision+m.warm_cold_separated
        +m.warm_cold_kind+m.warm_cold_normal+m.warm_cold_anchor+m.warm_cold_conflict;
    require(m.warm_hits+cold==m.total_contact_rows,"cache-hit denominator dropped cold rows");
    require(m.warm_hits==m.warm_exact_hits+m.warm_geometric_hits,"cache-hit classes overlap");
    require(m.warm_max_anchor_displacement_m<=.005,"matching exceeded its declared 5 mm domain");
    require(m.geometry_refreshes==4 && !m.position_sdf_queries && !m.final_sdf_queries
        && !m.candidate_refresh_passes,"cache preparation added geometry work");
}
void guardAndUniquenessTests() {
    const auto old=Access::old(10);
    auto c=contact(10,{.001,0,0},{0,0,.001});
    require(Access::match(manifold({c}),{old}).previous[0]==0,"nearby exact feature lost its cache match");
    c.feature_id=11;
    require(Access::match(manifold({c}),{old}).previous[0]==0,"guarded nearby alias failed to match");
    c.feature_id=10;c.local_a={.005001,0,0};c.local_b={};
    auto result=Access::match(manifold({c}),{old});
    require(result.previous[0]<0 && result.miss[0]==Access::Miss::Anchor,"stable ID bypassed source-anchor guard");
    c.local_a={};c.local_b={0,0,.005001};
    require(Access::match(manifold({c}),{old}).miss[0]==Access::Miss::Anchor,"target-anchor drift was ignored");
    c.local_b={};c.normal={1,0,0};
    require(Access::match(manifold({c}),{old}).miss[0]==Access::Miss::Normal,"changed contact normal reused an impulse");
    c.normal={0,1,0};c.separation=.005001;
    require(Access::match(manifold({c}),{old}).miss[0]==Access::Miss::Separated,"separated parallel face reused support");
    c.separation=-.001;c.kind=ContactKind::InfinitePlane;
    require(Access::match(manifold({c}),{old}).miss[0]==Access::Miss::Kind,"collider kind changed without invalidation");
    c.kind=ContactKind::QuantizedSdf;
    auto changed=old;++changed.key.revision_b;
    require(Access::match(manifold({c}),{changed}).miss[0]==Access::Miss::Revision,"target revision did not invalidate cache");
    changed=old;++changed.key.a;
    require(Access::match(manifold({c}),{changed}).miss[0]==Access::Miss::NoPair,"another body pair supplied an impulse");

    // Exact source identity is preferred after, not instead of, both guards.
    result=Access::match(manifold({contact(99),contact(10,{.004,0,0})}),{old});
    require(result.previous[1]==0 && result.previous[0]<0
        && result.miss[0]==Access::Miss::Conflict,"one prior impulse seeded two rows or lost exact-identity priority");

    std::vector<Access::Entry> previous{Access::old(10),Access::old(20)};
    const auto correspondence=[&](ContactManifold m) {
        const auto match=Access::match(m,previous);
        std::map<std::uint64_t,std::uint64_t> out;
        for(unsigned i=0;i<m.count;++i)if(match.previous[i]>=0)
            out[m.contacts[i].feature_id]=previous[static_cast<std::size_t>(match.previous[i])].key.feature;
        return out;
    };
    const auto expected=correspondence(manifold({contact(30),contact(40)}));
    std::reverse(previous.begin(),previous.end());
    require(correspondence(manifold({contact(40),contact(30)}))==expected,
        "one-to-one correspondence depends on input iteration order");
    changed=old;changed.impulse.normal_impulse=std::numeric_limits<double>::quiet_NaN();
    bool rejected=false;
    try {(void)Access::match(manifold({contact(10)}),{changed});}
    catch(const std::runtime_error&){rejected=true;}
    require(rejected,"nonfinite cached impulse was silently reused");
    std::cout<<"cycle5_cache geometry_guards=true one_to_one=true deterministic=true\n";
}
void worldLifetimeAndResetTests() {
    // Zero gravity isolates cache lifetime/identity from a settling benchmark.
    // All substep and correction settings retain the production defaults.
    WorldConfig cfg;cfg.gravity={};cfg.sleep_enabled=false;
    World world(cfg);world.addStaticPlane();
    const auto id=world.addBody(box({2,2,2}),{{0,0,0},{}});
    accounting(world.step());require(!Access::cache(world).empty(),"contact cache fixture is empty");
    world.captureBaseline();const auto hash=world.stateHash();
    Access::changeAnchor(world);require(world.stateHash()!=hash,"cache anchors are absent from canonical state hash");
    world.resetBaseline();require(world.stateHash()==hash,"snapshot did not restore cached anchors");
    std::vector<std::uint64_t> replay;
    for(unsigned i=0;i<8;++i) {
        const auto m=world.step();accounting(m);
        require(m.warm_hits>0 && m.warm_positive_impulse_hits==0,
            "zero-impulse identity matches were lost or reported as support force");
        replay.push_back(world.stateHash());
    }
    world.resetBaseline();
    for(const auto h:replay){accounting(world.step());require(world.stateHash()==h,"cache replay differs");}
    Access::shift(world,id,{0,.02,0});const auto empty=world.step();accounting(empty);
    require(empty.total_contact_rows==0 && Access::cache(world).empty(),"vanished active pair retained its cache cohort");
    Access::shift(world,id,{0,-.02,0});const auto returned=world.step();accounting(returned);
    require(returned.warm_cold_no_pair>0,"returning contact resurrected a pre-separation impulse");
    world.captureBaseline();const auto before_cut=world.stateHash();
    world.cutVoxel(id,{0,1,0});require(Access::cache(world).empty(),"voxel edit kept obsolete cached features");
    world.resetBaseline();require(world.stateHash()==before_cut,"edit/reset lost cached contact state");

    World finite(cfg);
    finite.addBody(box({10,1,10}),{{0,-.1,0},{}},true);
    const auto above=finite.addBody(box({2,2,2}),{{.4,0,.4},{}});
    accounting(finite.step());require(!Access::cache(finite).empty(),"finite support cache fixture is empty");
    Access::shift(finite,above,{0,.0075,0});const auto queried_empty=finite.step();accounting(queried_empty);
    require(queried_empty.candidate_pairs>0 && queried_empty.total_contact_rows==0
        && Access::cache(finite).empty(),"queried empty manifold retained an older cohort");

    cfg.sleep_enabled=true;World sleeper(cfg);sleeper.addStaticPlane();
    const auto sleeping=sleeper.addBody(box({2,2,2}),{{0,0,0},{}});
    for(unsigned i=0;i<30 && !sleeper.body(sleeping).sleeping;++i)accounting(sleeper.step());
    require(sleeper.body(sleeping).sleeping,"cache retention fixture failed normal sleep hysteresis");
    const auto sleeping_cache=Access::cache(sleeper);require(!sleeping_cache.empty(),"sleeper lost its support cache");
    const auto skipped=sleeper.step();accounting(skipped);
    require(skipped.total_contact_rows==0 && Access::sameCache(sleeper,sleeping_cache),
        "unqueried sleeping pair lost its cache");
    std::cout<<"cycle5_cache lifetime=true reset=true replay=8/8 sleeping_retention=true\n";
}
} // namespace

int main() {
    try {guardAndUniquenessTests();worldLifetimeAndResetTests();std::cout<<"PASS cycle5_cache\n";}
    catch(const std::exception& e) {std::cerr<<"FAIL cycle5_cache: "<<e.what()<<'\n';return 1;}
}
