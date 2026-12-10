#pragma once

#include "voxics/world.hpp"

#include <optional>
#include <vector>

namespace voxics::lab {
// Opt-in toy rule for compact, unique vertical load paths, not continuum stress.
// Density 128 means one unit of normalized cell mass in this synthetic catalog;
// the force scale is one unit of local downward acceleration.
inline constexpr double toy_link_density_unit=128.0;
struct ToyGravityLink {
    IVec3 voxel;
    double capacity{};
};
struct ToyGravityModel {
    BodyId source{};
    std::vector<IVec3> anchors;
    std::vector<ToyGravityLink> links;
};
struct ToyLinkReading {
    IVec3 voxel;
    std::size_t downstream_cells{};
    double downstream_mass_units{}, load{}, capacity{};
    bool operator==(const ToyLinkReading&) const=default;
};
struct ToyGravityStep {
    std::uint64_t source_tick{};
    std::vector<ToyLinkReading> readings;
    std::optional<IVec3> opened;
    std::vector<BodyId> released;
    StepMetrics physics;
};

// Read-only authoritative pre-step evaluation, using an isolated connectivity copy.
// Absent marked voxels (a prior opening/detachment) are skipped. All remaining
// marked links must have exactly two occupied vertical neighbors, no side neighbors,
// and a unique all-below downstream island separated from all explicit anchors.
std::vector<ToyLinkReading> inspectToyGravity(const World&,const ToyGravityModel&);

// Apply at most one qualified opening before the native step, using the existing
// atomic static split. A failed inspection cannot mutate World. This opt-in wrapper
// does not change World::step itself or promise rollback of a failed native step.
ToyGravityStep stepToyGravity(World&,const ToyGravityModel&);
} // namespace voxics::lab
