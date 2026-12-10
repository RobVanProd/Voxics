#pragma once

#include "voxics/world.hpp"

#include <optional>
#include <vector>

namespace voxics::lab {
// Opt-in planar toy rule. Compare the magnitude of a signed cell-space
// Z moment to an authored dimensionless threshold; no material calibration.
struct ToyBendingLink {
    IVec3 voxel;
    double capacity{};
};
struct ToyBendingModel {
    BodyId source{};
    std::vector<IVec3> anchors;
    std::vector<ToyBendingLink> links;
};
struct ToyBendingReading {
    IVec3 voxel;
    std::size_t downstream_cells{};
    double downstream_mass_units{}, signed_mean_lever_cells{};
    double downward_weight{}, signed_z_moment{}, capacity{};
    bool operator==(const ToyBendingReading&) const=default;
};
struct ToyBendingStep {
    std::uint64_t source_tick{};
    std::vector<ToyBendingReading> readings;
    std::optional<IVec3> opened;
    std::vector<BodyId> released;
    StepMetrics physics;
};

// Read only. Supports exactly one uniquely detached island on one side
// of a horizontal X neck, planar with respect to the connector center.
std::vector<ToyBendingReading> inspectToyBending(const World&,const ToyBendingModel&);

// Select at most one over-capacity X neck and use the existing atomic native
// split before a normal World step. Ordinary callers never use this rule.
ToyBendingStep stepToyBending(World&,const ToyBendingModel&);
} // namespace voxics::lab
