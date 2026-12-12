#pragma once
#include "sample_alias.hpp"

namespace voxics::fixed_work {
// Keep both explicit validation and duplicate counters in the reducer.
// No change to the public reduceContacts signature.
ContactManifold reducePrepared(const std::vector<Contact>& all,const Transform& ta,
                              NarrowphaseStats& stats,double priority_margin,
                              const ManifoldHistory* hints,std::size_t known);
struct CompactAliases : SampleAliases {
    using SampleAliases::SampleAliases;
    bool add(std::vector<Contact>& pool,bool reverse,Vec3 position,std::uint64_t key,
             std::uint64_t feature,std::uint8_t mask,bool raw,std::size_t& skipped)const {
        const auto entry=index[key&(slots-1)];
        if(!entry || (entry>>24)!=mask)return false;
        const auto& old=pool[(entry&limit)-1];
        if(!identical(reverse?old.local_b:old.local_a,position))return false;
        const auto next=feature|(reverse?(std::uint64_t{1}<<63):0);
        // The old row is already in the same pair pool and has exactly
        // the geometry of its copy. At equal geometry, lower feature ID
        // precedes all remaining tie-breaks. A raw caller still gets both.
        if(!raw && old.feature_id<next) {
            ++skipped;
        } else {
            auto row=old;
            row.feature_id=next;
            pool.push_back(row);
        }
        return true;
    }
};
} // namespace voxics::fixed_work
