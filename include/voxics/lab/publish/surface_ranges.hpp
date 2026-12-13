#pragma once

#include "voxics/lab/publish/partition.hpp"

#include <optional>

namespace voxics::lab::publish {

// One immutable page per source part, in the same order as its authored
// samples. Removed spans stay in the backing buffer but are never
// drawn. Surviving points may still be occluded by a sibling.
struct Range {
    std::size_t first,count;
    std::optional<Key> occluder;
    bool removed{};
};
class SurfaceRanges {
    void extend(std::size_t n,std::optional<Key> hides,bool removed) {
        if(!n) return;
        if(n>std::size_t(-1)-size_) throw std::length_error("surface overflow");
        if(!runs_.empty() && runs_.back().occluder==hides && runs_.back().removed==removed)
            runs_.back().count+=n;
        else runs_.push_back({size_,n,hides,removed});
        size_+=n;
    }
public:
    void append(std::size_t n,std::optional<Key> hides={}) {extend(n,hides,false);}
    // Skip authored vertices removed by a cut without renumbering later
    // draws. The host still accounts for the physical material separately.
    void skip(std::size_t n) {extend(n,{},true);}
    std::size_t size() const noexcept {return size_;}
    std::span<const Range> runs() const noexcept {return runs_;}

    // index must be the complete sorted selection for this generation.
    // Adjacent visible ranges within a page become one draw. No copy of
    // the vertices and no rebuild of an unchanged occluder's geometry.
    template<class Draw>
    std::size_t visible(std::span<const Selection> index,std::size_t member,Draw draw) const {
        std::size_t start=0,total=0;
        auto submit=[&](std::size_t end) {
            if(start<end) {
                draw(start,end-start);
                total+=end-start;
            }
        };
        for(auto& run:runs_) {
            if(!run.removed) {
                if(!run.occluder) continue;
                auto key=*run.occluder;
                auto it=std::lower_bound(index.begin(),index.end(),key,
                                         [](const auto& a,Key b){return a.key<b;});
                if(it==index.end() || it->key!=key || it->to.member!=member) continue;
            }
            submit(run.first);
            start=run.first+run.count;
        }
        submit(size_);
        return total;
    }
private:
    std::vector<Range> runs_;
    std::size_t size_{};
};
} // namespace voxics::lab::publish
