#pragma once
#include "voxics/brickmap.hpp"

// Exact frozen Cycle 2 tick-40 Body 26 geometry and state.
// Input: reports/cycle2-remaining-failure-floor.json
// SHA-256: 64424971138400533c15d89de2e2a0ce892dd4b9ef493efde66f50b825361d6d
// Expected world hash: 13888417760927808123
// This fixture is unchanged geometry, not a new acceptance scene.
namespace voxics::fixtures::cycle3_floor {

inline BrickMap mapBody26() {
    BrickMap map({5,5,5},0.1);
    constexpr IVec3 occupied[]={
        {1,0,0},{2,0,0},{0,1,0},{1,1,0},{2,1,0},{3,1,0},{4,1,0},{1,2,0},
        {2,2,0},{3,2,0},{4,2,0},{1,3,0},{2,3,0},{3,3,0},{4,3,0},{2,4,0},
        {3,4,0},{0,0,1},{1,0,1},{2,0,1},{3,0,1},{4,0,1},{0,1,1},{1,1,1},
        {2,1,1},{3,1,1},{4,1,1},{0,2,1},{1,2,1},{2,2,1},{3,2,1},{4,2,1},
        {0,3,1},{1,3,1},{2,3,1},{3,3,1},{4,3,1},{0,4,1},{1,4,1},{2,4,1},
        {3,4,1},{4,4,1},{0,0,2},{1,0,2},{2,0,2},{3,0,2},{0,1,2},{1,1,2},
        {2,1,2},{3,1,2},{4,1,2},{0,2,2},{1,2,2},{2,2,2},{3,2,2},{4,2,2},
        {0,3,2},{1,3,2},{2,3,2},{3,3,2},{4,3,2},{0,4,2},{1,4,2},{2,4,2},
        {3,4,2},{4,4,2},{1,0,3},{2,0,3},{3,0,3},{4,0,3},{0,1,3},{1,1,3},
        {2,1,3},{3,1,3},{4,1,3},{0,2,3},{1,2,3},{2,2,3},{3,2,3},{4,2,3},
        {0,3,3},{1,3,3},{2,3,3},{3,3,3},{4,3,3},{0,4,3},{1,4,3},{2,4,3},
        {3,4,3},{4,4,3},{1,0,4},{2,0,4},{3,0,4},{0,1,4},{1,1,4},{2,1,4},
        {3,1,4},{0,2,4},{1,2,4},{2,2,4},{3,2,4},{4,2,4},{1,3,4},{2,3,4},
        {3,3,4},{4,3,4},{2,4,4},{3,4,4}
    };
    for(IVec3 p:occupied)map.setVoxel(p,1);
    return map;
}

inline BrickMap mapFloor() {
    BrickMap map({48,4,48},0.15);
    for(int z=0;z<48;++z)for(int y=0;y<4;++y)
        for(int x=0;x<48;++x)map.setVoxel(x,y,z,1);
    return map;
}

inline constexpr Transform bodyPose{{0.781817825522012,0.0065271767585863005,2.7810927381945407},{0.9945115946446103,0.02565943555634527,-0.09887284256198815,-0.022637192583812187}};
inline constexpr Vec3 bodyVelocity{0.04486265158930328,-0.08995115006126247,0.05356936310154043};
inline constexpr Vec3 bodyAngularVelocity{0.2983795001583044,-0.018563416351841826,0.06011127923701892};
inline constexpr Transform floorPose{{-1.6,-0.6,-1.6},{1,0,0,0}};
inline constexpr double expectedIntrusion=0.0371471171437594;
inline constexpr Vec3 deepestCorner{0.5,0,0.4};
inline constexpr std::uint64_t deepestReverseFeature=9223372036854776786ULL;

} // namespace voxics::fixtures::cycle3_floor
