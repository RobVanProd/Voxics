#pragma once

#include "voxics/world.hpp"

#include <span>

namespace voxics::lab {
// Between-step lab transaction for one connected static voxel body with an
// explicit retained anchor island. No changes to scheduled cuts or the solver.
// Keeps the source ID and grid coordinates; appends children in canonical order.
// Pending events on the source, dynamic parents, and zero/multiple retained
// islands are rejected without changing the world. No event remapping.
struct StaticSplitExperiment {
    static bool hasQueuedSourceEvents(const World& world, BodyId source);
    static std::vector<BodyId> cut(World& world, BodyId source, IVec3 voxel,
                                   std::span<const IVec3> anchors);
    static std::vector<BodyId> cutWithFieldBuild(World& world,BodyId source,IVec3 voxel,
                                               std::span<const IVec3> anchors,CollisionFieldBuild field_build);
};
} // namespace voxics::lab
