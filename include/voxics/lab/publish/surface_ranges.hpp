#pragma once

#include "voxics/lab/publish/partition.hpp"

#include <optional>

namespace voxics::lab::publish {

// One immutable page per source part, in the same order as its authored
// samples. A range is hidden exactly when its occluder belongs to the
// same member. Absence of an occluder includes exposed fracture caps.
struct Range {
    std::size_t first,count;
    std::optional<Key> occluder;
};
class SurfaceRanges {
public:
    void append(std::size_t n,std::optional<Key> hides={}) {
        if(!n) return;
        if(n>std::size_t(-1)-size_) throw std::length_error("surface overflow");
        if(!runs_.empty() && runs_.back().occluder==hides) runs_.back().count+=n;
        else runs_.push_back({size_,n,hides});
        size_+=n;
    }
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
        for(auto& run:runs_) if(run.occluder) {
            auto key=*run.occluder;
            auto it=std::lower_bound(index.begin(),index.end(),key,
                                     [](const auto& a,Key b){return a.key<b;});
            if(it==index.end() || it->key!=key || it->to.member!=member) continue;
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
