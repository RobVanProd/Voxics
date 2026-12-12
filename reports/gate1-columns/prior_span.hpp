#pragma once
// Read-only view. Sorted rows and pair list outlive every reference in
// one discovery. No mutation before the last pair has been hydrated.
#include <cstddef>
#include <iterator>
#include <utility>
#include <vector>
namespace voxics::fixed_sweeps {
template<class Iterator>
struct PriorSpan {
    Iterator first,second;
    using Slot=typename std::iterator_traits<Iterator>::value_type;
    struct Ref {
        const typename Slot::first_type& key;
        const typename Slot::second_type& impulse;
    };
    std::size_t size()const {return static_cast<std::size_t>(second-first);}
    Ref operator[](std::size_t i)const {
        const auto& slot=first[static_cast<std::ptrdiff_t>(i)];
        return {slot.first,slot.second};
    }
};

template<class Cache,class Link>
auto priorSpans(const Cache& solved,const std::vector<Link>& pairs) {
    std::vector<PriorSpan<decltype(solved.begin())>> spans;
    spans.reserve(pairs.size());
    auto cursor=solved.begin();
    for(const auto& pair:pairs) {
        while(cursor!=solved.end() && Link{cursor->first.a,cursor->first.b}<pair)++cursor;
        const auto lower=cursor;
        while(cursor!=solved.end() && Link{cursor->first.a,cursor->first.b}==pair)++cursor;
        spans.push_back({lower,cursor});
    }
    return spans;
}
} // namespace voxics::fixed_sweeps
