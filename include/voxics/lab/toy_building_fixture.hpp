#pragma once

#include "voxics/lab/support_graph.hpp"

#include <array>
#include <cstdint>
#include <span>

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
inline constexpr std::array toy_three_story_levels{
    toy_building_levels[0], toy_building_levels[1],
    ToyBuildingLevel{{6,30,3},{7,30,2},{12,30,2},{7,31,1},0x1401}
};
inline std::span<const ToyBuildingLevel> toyBuildingLevels(bool three_story) {
    return three_story ? std::span<const ToyBuildingLevel>(toy_three_story_levels)
                       : std::span<const ToyBuildingLevel>(toy_building_levels);
}
inline constexpr IVec3 toy_building_deck{8,2,6};

inline BrickMap makeToyBuildingCells(bool three_story=false){
    const int height=three_story?36:26;
    BrickMap cells({18,height,10},.1);
    for(int y=0;y<height;++y){
        const bool beam=y<2||(y%10<2)||y>=height-2;
        for(int x=0;x<18;++x)for(int z=0;z<2;++z)
            if(beam||x%8<2)cells.setVoxel(x,y,z,0x401);
        for(int z=2;z<10;++z)for(int x=0;x<2;++x)
            if(beam||z>=8)cells.setVoxel(x,y,z,0x401);
    }
    for(const auto& level:toyBuildingLevels(three_story)){
        for(int x=0;x<toy_building_deck.x;++x)
            for(int y=0;y<toy_building_deck.y;++y)
                for(int z=0;z<toy_building_deck.z;++z)
                    cells.setVoxel(level.origin+IVec3{x,y,z},level.packed);
        cells.setVoxel(level.a,0x801);
        cells.setVoxel(level.b,0x801);
    }
    return cells;
}

inline ToySupportModel toyBuildingModel(BodyId source,double capacity_b=14000,bool three_story=false){
    ToySupportModel model{source,{{0,0,0}},{}};
    for(const auto& level:toyBuildingLevels(three_story)){
        model.sockets.push_back({level.a,1,8829});
        model.sockets.push_back({level.b,2,capacity_b});
    }
    return model;
}
} // namespace voxics::lab
