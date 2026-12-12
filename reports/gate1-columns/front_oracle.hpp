#pragma once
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
