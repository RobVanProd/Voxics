#pragma once

#include "voxics/brickmap.hpp"

#include <span>

namespace voxics::lab {
// A reference read-only full rebuild, not a per-tick update or a fracture model.
// Occupied cells are bonded on shared faces only, including across 8³ bricks.
struct VoxelIsland {
    std::vector<IVec3> cells; // canonical (z,y,x) order; first cell is stable island key
    std::size_t anchored_cells{}; // unique occupied coordinates in supplied anchors
    bool anchored() const { return anchored_cells != 0; }
    bool operator==(const VoxelIsland&) const = default;
};
struct Connectivity {
    std::vector<VoxelIsland> islands; // sorted by stable key
    std::size_t active_bricks{};
    std::size_t local_components{};
    std::size_t face_bonds{}; // occupied cross-brick face pairs (not just successful unions)
};
// Empty or out-of-bounds anchors have no effect; no implicit ground, gravity or capacity.
Connectivity analyzeConnectivity(const BrickMap& map, std::span<const IVec3> anchors = {});
} // namespace voxics::lab
