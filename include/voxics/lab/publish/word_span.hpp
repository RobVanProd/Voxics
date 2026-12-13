#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace voxics::lab::publish {
namespace detail {
// Nonempty range with inclusive last bit. The two shifts are always in [0,63].
// Each touched word needs one writer, including a word shared by adjacent spans.
struct WordSpan {
    using Word=std::uint64_t;
    static constexpr Word full=~Word{0};
    std::size_t first,last;
    Word left,right;

    constexpr WordSpan(std::size_t begin,std::size_t final) noexcept
        :first(begin>>6),last(final>>6),
         left(full<<(begin&63)),right(full>>(63-(final&63))) {}

    // With CheckFresh, setting previously set bits is reported after completing
    // the whole union. Interior words need no read for ordinary assignment.
    template<bool CheckFresh=false>
    bool write(std::span<Word> bits,bool set) const noexcept {
        bool fresh=true;
        auto boundary=[&](std::size_t i,Word mask) {
            if constexpr(CheckFresh) fresh&=(bits[i]&mask)==0;
            if(set) bits[i]|=mask;
            else bits[i]&=~mask;
        };
        if(first==last) {
            boundary(first,left&right);
        } else {
            boundary(first,left);
            if(first+1<last) {
                auto* a=bits.data()+first+1;
                auto* b=bits.data()+last;
                if constexpr(CheckFresh)
                    fresh=fresh && std::all_of(a,b,[](Word x){return x==0;});
                std::fill(a,b,set?full:Word{0});
            }
            boundary(last,right);
        }
        return fresh;
    }
};
} // namespace detail

// Replace exactly count ownership bits, leaving the padding and every
// neighbor intact. Reject invalid logical or backing bounds before writing.
// A zero count is valid at capacity. Independent of external object IDs.
[[nodiscard]] inline bool assignBits(std::span<std::uint64_t> words,std::size_t capacity,
                                     std::size_t first,std::size_t count,bool set) noexcept {
    if(first>capacity || count>capacity-first ||
       capacity/64+(capacity%64!=0)>words.size()) return false;
    if(count) detail::WordSpan(first,first+count-1).write(words,set);
    return true;
}
} // namespace voxics::lab::publish
