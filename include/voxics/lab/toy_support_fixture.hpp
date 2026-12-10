#pragma once

#include "voxics/lab/support_graph.hpp"

namespace voxics::lab {
// Shared fixed game puzzle geometry for the support graph test and replay profile.
inline constexpr double toy_support_edge=.1;
inline constexpr Transform toy_support_pose{{0,.4,0},{}};
inline constexpr IVec3 toy_support_anchor{2,7,2};
inline constexpr IVec3 toy_support_a{2,6,2};
inline constexpr IVec3 toy_support_b{5,6,2};

inline BrickMap makeToySupportCells(){
    BrickMap cells({10,10,8},toy_support_edge,{{0},{128}});
    for(int x=2;x<=5;++x){
        for(int z=2;z<=3;++z)cells.setVoxel(x,7,z,0x401);
        for(int z=2;z<=4;++z)cells.setVoxel(x,5,z,0xc01);
    }
    cells.setVoxel(toy_support_a,0x801);
    cells.setVoxel(toy_support_b,0x801);
    return cells;
}

inline ToySupportModel toySupportModel(BodyId source,double capacity_b){
    return {source,{toy_support_anchor},{{toy_support_b,2,capacity_b},{toy_support_a,1,5}}};
}
} // namespace voxics::lab
