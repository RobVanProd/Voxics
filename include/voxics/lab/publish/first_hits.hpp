#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace voxics::lab::publish {

// Each bit identifies a fixed sample site. A first hit may still allow
// the site to show, for example when its owner has just moved away.
// Remember it so a later change in ownership can revisit this site.
struct FirstHit {
    std::uint32_t id,word;
    std::uint64_t sites;
    bool operator==(const FirstHit&) const = default;
};
struct Visibility {
    std::uint64_t shown,blocked;
    bool operator==(const Visibility&) const = default;
};
struct SiteView {
    Visibility bits;
    std::span<const FirstHit> hits;
};

// Replace any subset, including sites which now have no reader. The
// remaining hits for an ID need not start at their old first bit. Emit
// one entry per ID in the same order a fresh scan would encounter them.
// The destination is an append-only stream of complete words. Input
// spans can point into it. An invalid word leaves the stream unchanged.
inline Visibility replace_sites(std::vector<FirstHit>& out,std::uint32_t word,
                                std::uint64_t valid,SiteView before,
                                std::uint64_t written,SiteView patch) {
    if((written&~valid) || (!out.empty() && out.back().word>=word))
        throw std::invalid_argument("invalid site range or output order");
    std::array<FirstHit,64> merged;
    unsigned count=0;
    auto collect=[&](SiteView input,std::uint64_t allowed,std::uint64_t keep) {
        const auto [shown,blocked]=input.bits;
        if((shown&blocked) || ((shown|blocked)&~allowed))
            throw std::invalid_argument("inconsistent site visibility");
        const auto prior=count;
        std::uint64_t used=0;
        int last=-1;
        for(std::size_t k=0;k<input.hits.size();++k) {
            const auto& hit=input.hits[k];
            const auto first=std::countr_zero(hit.sites);
            if(hit.word!=word || !hit.sites || (hit.sites&(~allowed|used)) || first<=last)
                throw std::invalid_argument("invalid first-hit membership or order");
            for(const auto& other:input.hits.first(k))
                if(hit.id==other.id) throw std::invalid_argument("split first-hit ID");
            used|=hit.sites;
            last=first;
            if(auto sites=hit.sites&keep) {
                unsigned i=0;
                while(i<prior && merged[i].id!=hit.id) ++i;
                if(i<prior) merged[i].sites|=sites;
                else merged[count++]={hit.id,word,sites};
            }
        }
        if(blocked&~used) throw std::invalid_argument("missing first hit");
    };
    collect(before,valid,~written);
    collect(patch,written,written);
    auto begin=merged.begin(),end=begin+count;
    if(count>1)
        std::sort(begin,end,[](const auto& a,const auto& b) {
            return std::countr_zero(a.sites)<std::countr_zero(b.sites);
        });
    out.insert(out.end(),begin,end);
    return {(before.bits.shown&~written)|patch.bits.shown,
            (before.bits.blocked&~written)|patch.bits.blocked};
}

} // namespace voxics::lab::publish
