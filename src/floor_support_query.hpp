#pragma once

#include "voxics/collision.hpp"

namespace voxics::detail {
// Request-scoped scratch, never shared between tasks or retained by the plane.
struct FloorSupportQuery {
    static constexpr unsigned capacity=32;
    bool canonical{};
    bool collect{};
    bool overflow{};
    std::array<Contact,capacity> contacts;
    unsigned count{};
};

ContactManifold discoverInfinitePlane(
    const CollisionBodyView& voxel,Transform plane_pose,bool plane_is_a,
    double margin,NarrowphaseStats& stats,double priority_margin,
    const ManifoldHistory* history,FloorSupportQuery* query);
} // namespace voxics::detail
