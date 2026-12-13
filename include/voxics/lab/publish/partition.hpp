#pragma once

#include <algorithm>
#include <cstdint>
#include <compare>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace voxics::lab::publish {

// Host primitives may have disjoint surviving intervals after a cut.
// A key always names one original primitive AND one surviving interval.
// Its meaning does not depend on the number of visible samples it emits.
struct Key {
    std::uint64_t source;
    std::uint32_t part;
    auto operator<=>(const Key&) const=default;
};
struct Destination {
    std::size_t member,slot; // host's physical member and input traversal slot
};
struct Selection {
    Key key;
    Destination to;
};
struct SourceRow {
    std::uint64_t source;
    std::uint32_t survivors;
};
struct Census {
    std::size_t empty{},standing{},assigned{};
};

// Make an index, without reordering the host members or their surface
// traversal. For collision generation the entries within each member
// are now visited in source order, even when a source crosses members.
template<class KeyAt>
std::vector<Selection> selected(std::span<const std::size_t> sizes,KeyAt keyAt) {
    std::vector<Selection> index;
    std::size_t count=0;
    for(auto n:sizes) {
        if(n>index.max_size()-count) throw std::length_error("selection too large");
        count+=n;
    }
    index.reserve(count);
    for(std::size_t m=0;m<sizes.size();++m)
        for(std::size_t k=0;k<sizes[m];++k) index.push_back({keyAt(m,k),{m,k}});
    std::sort(index.begin(),index.end(),[](auto& a,auto& b){return a.key<b.key;});
    for(std::size_t i=1;i<index.size();++i)
        if(index[i].key==index[i-1].key) throw std::invalid_argument("duplicate source part");
    return index;
}

// Merge the entire ordered source catalogue with the sparse release
// selection. A pure cut has an empty selection. A source with no survivors
// has a zero-length row. The host distinguishes retired from empty sources.
// The catalogue may be a view over existing data. No large temporary map
// or fabricated moving member is required to account for the complement.
template<class RowAt,class Emit>
Census partitionAll(std::span<const Selection> index,std::size_t rows,RowAt rowAt,Emit emit) {
    Census result{};
    std::uint64_t previous{};
    for(std::size_t i=0;i<rows;++i) {
        SourceRow row=rowAt(i);
        if(i && row.source<=previous) throw std::invalid_argument("invalid catalogue order");
        previous=row.source;
        if(!row.survivors) ++result.empty;
        for(std::uint32_t k=0;k<row.survivors;++k) {
            Key key{row.source,k};
            const Destination* to=nullptr;
            if(result.assigned<index.size()) {
                const auto& next=index[result.assigned];
                if(next.key<key) throw std::invalid_argument("unmatched or duplicate selection");
                if(next.key==key) {
                    to=&next.to;
                    ++result.assigned;
                }
            }
            if(!to) {
                if(result.standing==std::size_t(-1)) throw std::length_error("standing count overflow");
                ++result.standing;
            }
            emit(key,to);
        }
    }
    if(result.assigned!=index.size()) throw std::invalid_argument("unknown source part");
    return result;
}

// Visit every surviving part of every affected source exactly once. An
// empty destination means the remainder stays in the host. Parts entirely
// removed by the cut must already be absent from the survivor catalogue.
// Do not guess count from the released subset. Emit only to private slots
// until this function and all builders have returned successfully.
template<class Count,class Emit>
void partition(std::span<const Selection> index,Count count,Emit emit) {
    for(std::size_t i=0;i<index.size();) {
        auto id=index[i].key.source;
        if(i && id<=index[i-1].key.source) throw std::invalid_argument("invalid source order");
        auto length=count(id);
        if(!std::in_range<std::uint32_t>(length) || !length)
            throw std::invalid_argument("missing source catalogue");
        auto n=std::uint32_t(length);
        std::size_t end=i;
        while(end<index.size() && index[end].key.source==id) {
            if(index[end].key.part>=n || (end>i && index[end-1].key.part>=index[end].key.part))
                throw std::invalid_argument("missing or duplicate source part");
            ++end;
        }
        for(std::uint32_t part=0;part<n;++part) {
            const Destination* to=nullptr;
            if(i<end && index[i].key.part==part) to=&index[i++].to;
            emit(Key{id,part},to);
        }
    }
}
} // namespace voxics::lab::publish
