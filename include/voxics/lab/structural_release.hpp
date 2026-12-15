#pragma once
// Gate 2 release wiring (docs/gate2-release-protocol.md). Between World steps,
// analyse one static voxel body with voxics::structure and move every
// component the analysis detaches into a new dynamic body. Opt-in lab call:
// World::step and every default path are unchanged. Not a Gate 2
// qualification.
#include "voxics/structure.hpp"
#include "voxics/world.hpp"

#include <vector>

namespace voxics::lab {
struct StructuralRelease {
    structure::Report report;
    std::vector<BodyId> released; // one per report.detached entry, same order
    double analyze_ms{}, split_ms{};
};
// Read-only analysis of the source map with config.anchors as voxel anchors,
// then one atomic StaticSplitExperiment::detach. Throws, with the World
// unchanged, on a non-static source, unoccupied anchors, queued source
// events, an invalid config or a numerical failure of the analysis.
StructuralRelease releaseStructure(World& world, BodyId source, const structure::Config& config);
} // namespace voxics::lab
