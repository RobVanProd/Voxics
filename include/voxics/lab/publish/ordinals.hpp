#pragma once

#include "voxics/lab/publish/word_span.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace voxics::lab::publish {
// A transient set of indices into an immutable source. Discovery can visit
// a large connected member in any order. Emitting in source order preserves
// floating point reductions and greedy geometry. Storage depends on the
// number of source elements, not on the values of external object IDs.
class Ordinals {
public:
    explicit Ordinals(std::size_t size):bits_(size/64+(size%64!=0)),used_((bits_.size()+63)/64) {}
    // The caller has already checked that index is in the source table.
    bool insert(std::size_t index) noexcept {
        auto j=index>>6;
        auto& word=bits_[j];
        auto mask=std::uint64_t(1)<<(index&63);
        bool fresh=!(word&mask);
        if(!word) used_[j>>6]|=std::uint64_t(1)<<(j&63);
        word|=mask;
        return fresh;
    }
    // Union a half-open span. The host already checked both bounds.
    // As for a single insertion, false signals a duplicate source.
    bool insert(std::size_t first,std::size_t end) noexcept {
        if(first>=end) return true;
        const detail::WordSpan range(first,end-1);
        bool fresh=range.write<true>(bits_,true);
        detail::WordSpan(range.first,range.last).write(used_,true);
        return fresh;
    }
    template<class Visit> void drain(Visit visit) {
        for(std::size_t k=0;k<used_.size();++k) {
            auto group=used_[k];
            if(!group) continue;
            for(;group;group&=group-1) {
                auto j=(k<<6)+std::countr_zero(group);
                auto word=bits_[j];
                for(;word;word&=word-1) visit((j<<6)+std::countr_zero(word));
                bits_[j]=0;
            }
            used_[k]=0;
        }
    }
private:
    std::vector<std::uint64_t> bits_,used_;
};
} // namespace voxics::lab::publish
