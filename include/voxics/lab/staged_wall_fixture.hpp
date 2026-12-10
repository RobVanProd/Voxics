#pragma once

#include "voxics/world.hpp"

#include <array>
#include <utility>

namespace voxics::lab {
// Shared authored game prefab for the staged-wall acceptance and replay lab.
inline constexpr double staged_wall_edge = .1;
inline constexpr unsigned staged_wall_warm_ticks = 40;
inline constexpr Transform staged_wall_pose{{.15,0,-.25},{}};
inline constexpr std::array staged_wall_anchors{IVec3{8,0,0}, IVec3{15,0,3}};

struct StagedWallBodies { BodyId floor, wall, witness; };
inline StagedWallBodies addStagedWallFixture(World& world) {
    const auto floor = world.addStaticPlane();
    BrickMap m({24,11,4},staged_wall_edge,{{0},{1000},{2100},{3400}});
    for(int z=0;z<4;++z) {
        for(int y=0;y<11;++y) for(int x=8;x<16;++x) m.setVoxel(x,y,z,0x401);
        for(int y=7;y<11;++y) for(int x=0;x<4;++x) {
            m.setVoxel(x,y,z,0x802);
            m.setVoxel(x+20,y,z,0xc03);
        }
    }
    for(int x=4;x<8;++x) m.setVoxel(x,7,1,1);
    for(int x=16;x<20;++x) m.setVoxel(x,7,1,1);
    const auto wall = world.addBody(std::move(m),staged_wall_pose,true);
    BrickMap unit({1,1,1},staged_wall_edge);
    unit.setVoxel(0,0,0,1);
    const auto witness=world.addBody(std::move(unit),{{3.5,0,0},{}});
    return {floor,wall,witness};
}
} // namespace voxics::lab
