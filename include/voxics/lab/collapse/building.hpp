#pragma once

#include "voxics/brickmap.hpp"

#include <array>
#include <vector>

namespace voxics::lab::collapse {

// Fictional modular game kit. Local Y is up. One cell is 10 cm.
inline constexpr double cell = 0.1;
inline constexpr int nx = 4, nz = 2, stories = 4, bays = nx * nz, nodes = bays * stories;
inline constexpr int width = 40, depth = 36, height = 34;
inline constexpr int node(int x,int z,int level) { return (level*nz+z)*nx+x; }
inline constexpr int levelOf(int n) { return n/bays; }
inline constexpr Vec3 metric(IVec3 p) { return {p.x*cell,p.y*cell,p.z*cell}; }

enum class Kind { Pier, Slab, Front, Side, Trim, Plant };
struct Run { IVec3 lo, hi; }; // integer half-open bounds in the intact scene
struct Cuboid { Vec3 center, half; }; // exact occupied run, relative to the local COM

struct Part {
    int node;
    Kind kind;
    int parent; // negative for an original intact piece
    std::array<int,2> children{{-1,-1}};
    IVec3 origin;
    BrickMap map;
    MassProperties mass;
    Vec3 rest;
    std::vector<Cuboid> solids;
    double radius{};
    bool splittable() const { return children.front()>=0; }
};

struct Bay {
    int pier{-1}, slab{-1}, front{-1}, side{-1}, trim{-1}, plant{-1};
    std::array<int,6> parts() const { return {pier,slab,front,side,trim,plant}; }
};

struct Building {
    std::vector<Part> pieces;
    std::array<Bay,nodes> cells;
    std::uint64_t voxel_count{};
    double mass{};

    Building();
};

} // namespace voxics::lab::collapse
