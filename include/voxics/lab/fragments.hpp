#pragma once

#include "voxics/lab/connectivity.hpp"

namespace voxics::lab {
// The pre-edit instantaneous rigid velocity field in WORLD coordinates. Supplying
// an explicit reference point avoids silently changing velocity when an edit moves the COM.
struct RigidMotion {
    Vec3 reference_point{};
    Vec3 velocity_at_reference{};
    Vec3 angular_velocity{};
};
struct PreparedFragment {
    IVec3 source_grid_offset{};  // child voxel coordinate + offset = source voxel coordinate
    BrickMap map;
    Transform grid_to_world;
    Vec3 center_velocity{}, angular_velocity{};
    std::size_t anchored_cells{};
};
// Return one cropped, independently owned brickmap per canonical island. Copy
// every packed voxel and the source palette. No impulses, scene mutation, dynamic
// splicing, retained-contact policy, or sleeping-state handling is implied.
std::vector<PreparedFragment> prepareFragments(const BrickMap& edited_source,
    std::span<const IVec3> anchors, Transform grid_to_world, RigidMotion motion = {});

namespace detail {
struct DetachedFragmentPlan {
    std::size_t anchored_islands{};
    std::vector<PreparedFragment> fragments;
};
// Only for a static split retaining its existing rollback-owned source map.
// Validate all canonical island crops, but only the published loose ones need maps.
DetachedFragmentPlan prepareDetachedAndValidateRetained(const BrickMap&,std::span<const IVec3>,Transform);
}
} // namespace voxics::lab
