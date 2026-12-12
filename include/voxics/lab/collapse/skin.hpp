#pragma once

#include "voxics/lab/collapse/simulation.hpp"

namespace voxics::lab::collapse {

// Mesh attachment contract. Vertex coordinates in metres start at the
// lower corner of voxel (0,0,0) in the piece's unrotated local BrickMap.
// A mesh stored in the original building frame can instead use from_rest.
// Neither transform includes scale. Stable IDs index Building::pieces.
struct SkinPose {
    int id,parent;
    Phase phase;
    Transform grid,from_rest;
    bool sleeping;
    bool visible() const { return phase==Phase::Fixed || phase==Phase::Loose; }
};

inline SkinPose skinPose(const Simulation& sim,int id) {
    const auto& p=sim.building().pieces.at(id);
    const auto& b=sim.bodies()[id];
    return {id,p.parent,b.phase,b.grid(p),{b.position-rotate(b.rotation,p.rest),b.rotation},b.sleeping};
}
} // namespace voxics::lab::collapse
