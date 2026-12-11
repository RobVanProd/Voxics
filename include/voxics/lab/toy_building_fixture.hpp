#pragma once

#include "voxics/lab/support_graph.hpp"

#include <array>
#include <cstdint>

namespace voxics::lab {
// One fixed game prefab, not a structural material model. A and B connect
// each deck to the same windowed spine. Trim belongs only to the spine.
struct ToyBuildingLevel {
    IVec3 origin,a,b,trim;
    std::uint16_t packed;
};
inline constexpr std::array toy_building_levels{
    ToyBuildingLevel{{3,10,3},{4,10,2},{9,10,2},{4,11,1},0xc01},
    ToyBuildingLevel{{8,20,3},{9,20,2},{14,20,2},{9,21,1},0x1001}
};
inline constexpr IVec3 toy_building_deck{8,2,6};

inline BrickMap makeToyBuildingCells(){
    BrickMap cells({18,26,10},.1);
    for(int y=0;y<26;++y){
        const bool beam=y<2||(y>=10&&y<12)||(y>=20&&y<22)||y>=24;
        for(int x=0;x<18;++x)for(int z=0;z<2;++z)
            if(beam||x%8<2)cells.setVoxel(x,y,z,0x401);
        for(int z=2;z<10;++z)for(int x=0;x<2;++x)
            if(beam||z>=8)cells.setVoxel(x,y,z,0x401);
    }
    for(const auto& level:toy_building_levels){
        for(int x=0;x<toy_building_deck.x;++x)
            for(int y=0;y<toy_building_deck.y;++y)
                for(int z=0;z<toy_building_deck.z;++z)
                    cells.setVoxel(level.origin+IVec3{x,y,z},level.packed);
        cells.setVoxel(level.a,0x801);
        cells.setVoxel(level.b,0x801);
    }
    return cells;
}

inline ToySupportModel toyBuildingModel(BodyId source,double capacity_b=14000){
    ToySupportModel model{source,{{0,0,0}},{}};
    for(const auto& level:toy_building_levels){
        model.sockets.push_back({level.a,1,8829});
        model.sockets.push_back({level.b,2,capacity_b});
    }
    return model;
}
} // namespace voxics::lab
