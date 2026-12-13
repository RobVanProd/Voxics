#pragma once

#include "voxics/lab/mill/world.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <span>

namespace voxics::lab::mill::detail {

// Negative filter for the short axial probes of the debris layer. A
// positive bit always leads to the exact owner test. Body IDs can share
// bits, and the filter can retain bits from earlier fractures.
class GrainGrid {
    static constexpr int mx=sx/4+2,my=sy/4+2,mz=sz/4+2;
    std::array<std::uint64_t,mx*my*mz> occupied{};

    static constexpr IVec3 block(IVec3 p) {
        return {(p.x+sx/2+4)/4,(p.y+4)/4,(p.z+sz/2+4)/4};
    }
    static constexpr int slot(IVec3 b) {return b.x+mx*(b.z+mz*b.y);}
    static constexpr std::uint64_t flag(int id) {return 1ull<<(id?1+(id%63):0);}

    void mark(int k,std::uint64_t bit) {
        for(int d:{0,-1,1,-mx,mx,-mx*mz,mx*mz}) occupied[k+d]|=bit;
    }

public:
    bool operator==(const GrainGrid&) const=default;
    bool possible(int id,IVec3 p) const {return (occupied[slot(block(p))]&flag(id))!=0;}

    void include(int id,std::span<const Cell> cells) {
        auto bit=flag(id);
        int previous=-1;
        for(Cell c:cells) {
            int k=slot(block(index(c)));
            if(k!=previous) mark(k,bit);
            previous=k;
        }
    }

    // A greedy solid is a filled, axis-aligned range in the source grid.
    // Round both rest corners to lattice coordinates before converting the
    // exclusive upper boundary to the last occupied cell. Never use a
    // transformed bounding box, which could span gaps between runs.
    void include(int id,std::span<const Box> solids) {
        auto bit=flag(id);
        auto cornerBlock=[](Vec3 p,int delta) {
            auto cell=[&](double x){return int(std::round(x/pitch))+delta;};
            return block({cell(p.x),cell(p.y),cell(p.z)});
        };
        for(const auto& box:solids) {
            auto lo=cornerBlock(box.center-box.half,0);
            auto hi=cornerBlock(box.center+box.half,-1);
            for(int y=lo.y;y<=hi.y;++y) for(int z=lo.z;z<=hi.z;++z)
                for(int x=lo.x;x<=hi.x;++x) mark(slot({x,y,z}),bit);
        }
    }
};
} // namespace voxics::lab::mill::detail
