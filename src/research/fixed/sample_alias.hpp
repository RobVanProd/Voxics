#pragma once
#include "voxics/collision.hpp"
#include <bit>
#include <cstdint>

namespace voxics::fixed_work {
// Scratch for *one direction of one fresh pair*, never cross-step history.
// The table can only find a possible alias; a collision or an overflow is a miss.
// An admitted sample's response is a pure function of the two views, its local
// point and the incident mask. Neither is_corner nor feature_id affects that
// calculation. Exact source words fix the original relative.apply arithmetic.
struct SampleAliases {
    static constexpr std::size_t slots=1024;
    static constexpr std::uint32_t limit=0x00ffffffU;
    std::array<std::uint32_t,slots> index{};
    std::array<std::uint64_t,3> stride;
    explicit SampleAliases(IVec3 dims) {
        const std::uint64_t sx=std::uint64_t(dims.x)*2+1,sy=std::uint64_t(dims.y)*2+1;
        stride={1,sx,sx*sy};
    }
    void remember(const SurfaceSample& sample,std::size_t count) {
        if(count>limit)return;
        index[sample.feature_id&(slots-1)]=std::uint32_t(count)|
            (std::uint32_t(sample.incident_normal_mask)<<24);
    }
    static bool identical(Vec3 p,Vec3 q) {
        using Word=std::uint64_t;
        return std::bit_cast<Word>(p.x)==std::bit_cast<Word>(q.x) &&
               std::bit_cast<Word>(p.y)==std::bit_cast<Word>(q.y) &&
               std::bit_cast<Word>(p.z)==std::bit_cast<Word>(q.z);
    }
    bool copy(std::vector<Contact>& pool,bool reverse,Vec3 position,std::uint64_t key,
              std::uint64_t feature,std::uint8_t mask)const {
        const auto entry=index[key&(slots-1)];
        if(!entry || (entry>>24)!=mask)return false;
        const auto& old=pool[(entry&limit)-1];
        if(!identical(reverse?old.local_b:old.local_a,position))return false;
        Contact alias=old;
        alias.feature_id=feature|(reverse?(std::uint64_t{1}<<63):0);
        pool.push_back(alias);
        return true;
    }
};
} // namespace voxics::fixed_work
