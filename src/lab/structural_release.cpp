#include "voxics/lab/structural_release.hpp"
#include "voxics/lab/live_split.hpp"

#include <chrono>
#include <stdexcept>

namespace voxics::lab {
StructuralRelease releaseStructure(World& world, BodyId source, const structure::Config& config) {
    using Clock = std::chrono::steady_clock;
    const auto& body = world.body(source);
    if (body.kind != BodyKind::Voxel || !body.is_static)
        throw std::invalid_argument("structural release needs a static voxel parent");
    if (config.anchors.empty())
        throw std::invalid_argument("structural release needs anchors");
    for (auto a : config.anchors)
        if (!body.map.inBounds(a) || !body.map.occupied(a))
            throw std::invalid_argument("structural release needs occupied anchors");
    if (StaticSplitExperiment::hasQueuedSourceEvents(world, source))
        throw std::invalid_argument("queued source edits must be resolved before release");

    StructuralRelease out;
    auto start = Clock::now();
    out.report = structure::analyze(body.map, config);
    out.analyze_ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    if (!out.report.failure.empty()) throw std::runtime_error(out.report.failure);

    std::vector<std::vector<IVec3>> pieces;
    pieces.reserve(out.report.detached.size());
    for (const auto& d : out.report.detached) pieces.push_back(d.voxels);
    if (pieces.empty()) return out;
    start = Clock::now();
    out.released = StaticSplitExperiment::detach(world, source, pieces, config.anchors);
    out.split_ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    return out;
}
} // namespace voxics::lab
