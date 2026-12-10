#pragma once

#include "voxics/world.hpp"

#include <span>

namespace voxics::lab {
struct ToySupportModel;
struct ToySupportBatchStep;
enum class ToySupportFieldSchedule : std::uint8_t;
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
    // Explicit research variant: validate the cropped retained island without
    // building its unnecessary map; retain the native source copy and journal.
    static std::vector<BodyId> cutWithoutRetainedFragmentMap(World&,BodyId,IVec3,std::span<const IVec3>,
                                                             CollisionFieldBuild);
    // Explicit between-step lab: reuse old retained field bytes only outside
    // the complete capped influence of actual removals. Normal rebuild on doubt.
    static std::vector<BodyId> cutWithRetainedFieldReuse(World&,BodyId,IVec3,std::span<const IVec3>,CollisionFieldBuild);
private:
    friend ToySupportBatchStep stepToySupportBatch(World&,std::span<const ToySupportModel>,CollisionFieldBuild,
                                                  ToySupportFieldSchedule);
    struct CutRequest {
        BodyId source;
        IVec3 voxel;
        std::span<const IVec3> anchors;
    };
    struct PreparedCut;
    static std::vector<BodyId> cutTransaction(World&,const CutRequest&,CollisionFieldBuild,
                                               bool omit_anchor_map,bool reuse_retained=false);
    static PreparedCut prepare(const World&,const CutRequest&,bool omit_anchor_map=false,bool record_removals=false);
    static std::shared_ptr<const CollisionShape> currentField(const Body&);
    static std::shared_ptr<const CollisionShape> buildCutField(const BrickMap&,CollisionFieldBuild,
        const CollisionShape* before,IVec3 first_removed,IVec3 last_removed);
    static std::vector<BodyId> applyPrepared(World&,PreparedCut,CollisionFieldBuild);
    // Requires a distinct, private staging World; the batch owner publishes it.
    static std::vector<std::vector<BodyId>> prepareFieldsAndApply(World&,std::span<const CutRequest>,
                                                                 CollisionFieldBuild,ToySupportFieldSchedule);
};
} // namespace voxics::lab
