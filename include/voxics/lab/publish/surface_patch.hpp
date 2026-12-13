#pragma once

#include <algorithm>
#include <cstddef>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

namespace voxics::lab::publish {

// A page handle names immutable storage. For a long-lived view it should
// keep that storage alive. The caller checks the source part and generation
// before applying an edit and the backing allocation when binding a page.
template<class Page>
struct SampleSlice {
    Page page;
    std::size_t first,count;
    bool operator==(const SampleSlice&) const = default;
};

struct SurfaceEdit {
    std::size_t first,count;
    bool incoming;
};

// Old offsets address the previous *visible* sequence, possibly split
// across several pages. Incoming offsets address just this part's new
// samples. Flatten the result so future edits never follow a chain of
// parent views. Dropping the last slice releases the page handle.
template<class Page>
std::vector<SampleSlice<Page>> splice_surface(std::span<const SampleSlice<Page>> before,
                                             const SampleSlice<Page>& incoming,
                                             std::span<const SurfaceEdit> edits,
                                             std::size_t expected) {
    constexpr auto maximum=std::numeric_limits<std::size_t>::max();
    if(incoming.count>maximum-incoming.first)
        throw std::invalid_argument("incoming page overflow");
    std::size_t length=0;
    for(const auto& run:before) {
        if(!run.count || run.count>maximum-std::max(run.first,length))
            throw std::invalid_argument("invalid base surface");
        if(incoming.count && run.page==incoming.page && incoming.first<run.first+run.count &&
           run.first<incoming.first+incoming.count)
            throw std::invalid_argument("new samples alias the old surface");
        length+=run.count;
    }
    std::vector<SampleSlice<Page>> result;
    auto append=[&](const auto& run,std::size_t offset,std::size_t n) {
        auto first=run.first+offset;
        if(!result.empty() && result.back().page==run.page &&
           result.back().first+result.back().count==first) result.back().count+=n;
        else result.push_back({run.page,first,n});
    };
    std::size_t index=0,start=0,consumed=0,kept=0;
    for(auto [first,n,fresh]:edits) {
        if(!n || n>expected) throw std::invalid_argument("wrong surface edit length");
        expected-=n;
        if(fresh) {
            if(first!=consumed || n>incoming.count-consumed)
                throw std::invalid_argument("invalid incoming order");
            append(incoming,consumed,n);
            consumed+=n;
        } else {
            if(first<kept || first>length || n>length-first)
                throw std::invalid_argument("stale or repeated samples");
            kept=first+n;
            while(n) {
                while(first-start>=before[index].count) start+=before[index++].count;
                auto offset=first-start;
                auto take=std::min(n,before[index].count-offset);
                append(before[index],offset,take);
                first+=take;
                n-=take;
            }
        }
    }
    if(expected || consumed!=incoming.count) throw std::invalid_argument("incomplete surface edit");
    return result;
}

} // namespace voxics::lab::publish
