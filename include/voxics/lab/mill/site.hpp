#pragma once

#include "voxics/math.hpp"

#include <cstdint>
#include <vector>

// Original destructible masonry kit. All asset coordinates, including
// vertices used for skinning, are in metres in the intact building frame.
namespace voxics::lab::mill {
using Cell=int;
inline constexpr double pitch=.1, tickTime=1./60;
inline constexpr int sx=224,sz=96,sy=176,plane=sx*sz,capacity=plane*sy;
inline constexpr int strata=4,storey=32;
inline constexpr int stride[3]={1,plane,sx};
inline constexpr int adj[6]={1,-1,plane,-plane,sx,-sx};
inline constexpr Vec3 axes[3]={{1,0,0},{0,1,0},{0,0,1}};
constexpr Cell key(int x,int y,int z) {return (y+1)*plane+(z+sz/2)*sx+x+sx/2;}
constexpr Cell key(IVec3 p) {return key(p.x,p.y,p.z);}
constexpr IVec3 index(Cell c) {return {c%sx-sx/2,c/plane-1,c/sx%sz-sz/2};}
constexpr Vec3 corner(IVec3 p) {return {p.x*pitch,p.y*pitch,p.z*pitch};}
constexpr Vec3 center(Cell c) {return corner(index(c))+Vec3{.05,.05,.05};}
constexpr bool inside(IVec3 p) {
    return p.x>=1-sx/2 && p.x<sx/2-1 && p.y>=0 && p.y<sy-2 && p.z>=1-sz/2 && p.z<sz/2-1;
}
constexpr std::uint32_t scatter(std::uint32_t h) {
    h=(h^(h>>16))*0x7feb352du;
    h=(h^(h>>15))*0x846ca68bu;
    return h^(h>>16);
}
constexpr double variation(std::uint32_t h) {return double(scatter(h)>>8)/16777216.;}

enum class Material : std::uint8_t {
    Air, Brick, Lime, Base, Sill, Lining, Oak, Beam, Roof, Trim, Iron, Glass, Copper, Count
};
enum class Part : std::uint8_t {
    Air, Front, Back, East, West, Divider, Deck, Gable, Roof, Joinery, Stack, Landing, Stair
};
struct Properties {
    double mass;  // kg per game cell
    double cohesion;
    std::uint32_t albedo;
};
constexpr Properties finishes[]={
    {0,0,0},{1.65,1,0xdab897},{1.55,1,0xe8d2ad},{2.1,1.8,0x91867d},
    {1.8,1.2,0xeee0c9},{1.05,.72,0xcecabe},{.72,1.24,0xb88f64},{.85,1.45,0x946844},
    {.62,.72,0x697a82},{.65,.85,0xb9bba9},{1.08,1.6,0x4f6268},{.09,.04,0x49687c},
    {.76,.8,0x699787}
};
static_assert(std::size(finishes)==size_t(Material::Count));
constexpr Properties properties(Material m) {return finishes[int(m)];}
struct Voxel {
    Material material{};
    Part part{};
};
struct Site {
    std::vector<Voxel> grid;
    std::vector<Cell> cells;
    double mass{};
    Vec3 com{};
    Site();
    Voxel operator[](Cell c) const {return grid[c];}
};
} // namespace voxics::lab::mill
