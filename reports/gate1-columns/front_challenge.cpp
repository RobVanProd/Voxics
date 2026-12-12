// Compare generated discovery matcher to the original compiled World
// member on unseen 0..8 sizes, oversized ranges and corrupted inputs.
#include "decoder.hpp"
#include <limits>
#include <tuple>
namespace voxics {
struct Cycle5CacheTestAccess {
    using Key=World::ContactKey;
    using Prior=World::CachedContact;
    static auto match(const ContactManifold& c,const std::vector<Prior>& old,
                      const Key& k,double rho,double margin) {
        return World::matchContactCache(c,old,k,rho,margin);
    }
};
}
namespace {
using CacheMatches=Access::CacheMatches;
using CacheMiss=Access::CacheMiss;
struct CachedContact {ContactKey key;CachedImpulse impulse;};
#include "front_core.hpp"
using Old=Cycle5CacheTestAccess;

std::string outcome(auto fn,CacheMatches& response) {
    try{response=fn();}
    catch(const std::invalid_argument& e){return std::string("invalid:")+e.what();}
    catch(const std::runtime_error& e){return std::string("runtime:")+e.what();}
    return {};
}
bool equal(const CacheMatches& a,const CacheMatches& b) {
    if(a.previous!=b.previous || a.miss!=b.miss)return false;
    for(unsigned i=0;i<8;++i)if(bits(a.anchor_distance[i])!=bits(b.anchor_distance[i]))return false;
    return true;
}
}

int main()try {
    Rng g{0x99aa42d1U};
    Word valid=0,exceptions=0,full=0,tamper=0;
    const double epsilon=std::nextafter(.005,1.);
    for(unsigned trial=0;trial<65536;++trial) {
        const bool dense=trial%32==0;
        unsigned p=dense?8:g.next()%9,n=dense?8:g.next()%9;
        const ContactKey key{1,2,9,11,0,ContactKind::QuantizedSdf};
        const Old::Key ref{1,2,9,11,0,ContactKind::QuantizedSdf};
        std::vector<Old::Prior> original;
        std::vector<CachedContact> local;
        ContactManifold current;current.count=n;
        double rho=.005,margin=.005;
        const auto unit=[&](){return int(g.next()%3)-1;};
        for(unsigned i=0;i<n;++i) {
            auto& x=current.contacts[i];
            x.normal={0,1,0};
            x.local_a={dense?0.:.001*unit(),0,0};
            x.local_b={0,0,dense?0.:.001*unit()};
            x.feature_id=g.next()%11;
            x.separation=dense?-.002:(g.next()%4?.005:epsilon);
        }
        for(unsigned j=0;j<p;++j) {
            auto k=key;k.feature=g.next()%11;
            CachedImpulse impulse{{0,1,0},{.25,0,0},1.,{},{}};
            if(!dense) {
                if(g.next()%9==0)k.revision_a++;
                if(g.next()%12==0)k.kind=ContactKind::InfinitePlane;
                if(g.next()%7==0)impulse.normal={0,0,1};
                impulse.local_a.x=.001*unit();
                impulse.local_b.z=g.next()%4?.001*unit():(g.next()&1?.005:epsilon);
            }
            local.push_back({k,impulse});
        }
        switch(trial%32) {
        case 1:current.count=9;break;
        case 2:local.resize(9);break;
        case 3:rho=epsilon;break;
        case 4:margin=std::numeric_limits<double>::quiet_NaN();break;
        case 5:if(p)local[0].impulse.normal_impulse=-1;break;
        case 6:if(n)current.contacts[0].normal={};break;
        case 7:if(n)current.contacts[0].local_a.y=std::numeric_limits<double>::infinity();break;
        }
        for(const auto& [k,v]:local)
            original.push_back({{k.a,k.b,k.revision_a,k.revision_b,k.feature,k.kind},v});
        CacheMatches a,b;
        const auto x=outcome([&]{return Old::match(current,original,ref,rho,margin);},a);
        const auto y=outcome([&]{return matchContactCache(current,local,key,rho,margin);},b);
        demand(x==y,"error ordering");
        if(!x.empty()) {++exceptions;continue;}
        demand(equal(a,b),"assignment or numerical mismatch");
        ++valid;
        if(dense) {
            ++full;
            for(int k:b.previous)demand(k>=0,"missing dense correspondence");
        }
        if(trial&1)b.previous[trial%8]^=1;
        else b.anchor_distance[trial%8]=value(bits(b.anchor_distance[trial%8])^1);
        tamper+=!equal(a,b);
    }
    demand(full==2048 && exceptions>10000 && valid==tamper && valid+exceptions==65536,"coverage");
    std::cout<<"exact="<<valid<<" exceptions="<<exceptions<<" full="<<full<<" detected="<<tamper<<'\n';
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
