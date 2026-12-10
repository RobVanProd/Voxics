#pragma once

#include "voxics/world.hpp"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace voxics::lab {
// Small scalar, dimensionless toy-network rule. Node values are virtual
// potentials, not displacements, and do not modify the source voxel pose.
struct ToySupportSocket {
    IVec3 voxel;
    double stiffness{},capacity{};
    bool operator==(const ToySupportSocket&) const=default;
};
struct ToySupportModel {
    BodyId source{};
    std::vector<IVec3> anchors;
    std::vector<ToySupportSocket> sockets;
    bool operator==(const ToySupportModel&) const=default;
};
struct ToySupportNode {
    std::size_t cells{};
    bool rooted{};
    double mass_units{},applied_load{},potential{};
    bool operator==(const ToySupportNode&) const=default;
};
struct ToySupportReading {
    IVec3 voxel;
    std::size_t a{},b{}; // signed_load is positive in the declared a->b direction
    double stiffness{},capacity{},signed_load{};
    bool operator==(const ToySupportReading&) const=default;
};
struct ToySupportGraph {
    std::vector<ToySupportNode> nodes;
    std::vector<ToySupportReading> links;
    double rooted_reaction{},max_balance_residual{};
    bool operator==(const ToySupportGraph&) const=default;
};
struct ToySupportStep {
    std::uint64_t source_tick{};
    ToySupportGraph graph;
    std::optional<IVec3> opened;
    std::vector<BodyId> released;
    StepMetrics physics;
};

// Build graph islands by removing all active marked connectors on a read-only
// copy of a small static source. A socket links precisely two non-socket
// face neighbors, in distinct islands. This reference always rebuilds.
ToySupportGraph inspectToySupportGraph(const World&,const ToySupportModel&);

// At most one strictly over-capacity marked connector opens per boundary,
// with the stock atomic split. Then the normal native World step advances.
// No implicit edit, material model, or behavior on ordinary World::step.
ToySupportStep stepToySupportGraph(World&,const ToySupportModel&);

inline constexpr std::size_t max_toy_support_batch_sources=8;
struct ToySupportSourceStep {
    BodyId source{};
    ToySupportGraph graph; // shared pre-step graph, prior to any automatic cut
    std::optional<IVec3> opened;
    std::vector<BodyId> released;
    bool operator==(const ToySupportSourceStep&) const=default;
};
struct ToySupportBatchStep {
    std::uint64_t source_tick{};
    std::vector<ToySupportSourceStep> sources; // ascending native source ID
    StepMetrics physics;
};

// Opt-in correctness path: request unique static sources with disjoint
// closed world bounds and no queued source events. Plan from their
// shared boundary, apply native
// cuts on a staged World, and advance it once before committing.
// No cache, hidden retry or physics change; unsupported input and a
// failed native split/step leave the caller's physical World untouched.
ToySupportBatchStep stepToySupportBatch(World&,std::span<const ToySupportModel>);
// Explicit field construction optimization only; the exact same native
// brick/halo bytes and transaction rules are required in either mode.
ToySupportBatchStep stepToySupportBatch(World&,std::span<const ToySupportModel>,CollisionFieldBuild);

// Optional only: prepare independently owned immutable fields using the existing
// World worker policy, then perform the same canonical serial native handoff.
// The third scheduling choice requires exact halo/tree reuse. It spends the
// same worker budget inside a field only for one retained + one moving shape.
enum class ToySupportFieldSchedule : std::uint8_t {
    Serial, ParallelFields, ParallelNodesForSingleRelease,
    // Same worker policy as ParallelFields. Reuse only proven bytes from
    // each retained source's own old field (not a node-worker composition).
    ParallelFieldsWithRetainedReuse
};
ToySupportBatchStep stepToySupportBatch(World&,std::span<const ToySupportModel>,CollisionFieldBuild,
                                      ToySupportFieldSchedule);

// Optional one-entry analysis cache for consecutive steps in one World.
// Not simulation state: callers need not restore it after a World rollback.
class ToySupportAnalysisCache {
public:
    struct Work {
        std::uint64_t rebuilds{},hits{}; // rebuilds count attempted inspections
        bool operator==(const Work&) const=default;
    };
    Work work() const {return work_;}
private:
    friend ToySupportStep stepToySupportGraph(World&,const ToySupportModel&,ToySupportAnalysisCache&);
    struct Entry {
        const World* world{}; // identity only; never dereferenced
        std::weak_ptr<const CollisionShape> shape;
        std::uint64_t revision{},next_tick{};
        std::array<std::uint64_t,7> frame_bits{};
        int rounding{};
        ToySupportModel model;
        ToySupportGraph graph;
    };
    std::optional<Entry> entry_;
    Work work_;
};
ToySupportStep stepToySupportGraph(World&,const ToySupportModel&,ToySupportAnalysisCache&);
} // namespace voxics::lab
