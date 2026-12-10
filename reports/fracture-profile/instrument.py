"""Generate instrumentation-only copies in a scratch build, not the source tree."""
from pathlib import Path
import sys
root,out=map(Path,sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)

def modify(path,edits):
    text=(root/path).read_text()
    for before,after in edits:
        if text.count(before)!=1:
            raise SystemExit(f"{path}: expected one frozen marker {before!r}; got {text.count(before)}")
        text=text.replace(before,after)
    (out/Path(path).name).write_text('#include "phase_probe.hpp"\n'+text)

modify("src/lab/support_graph.cpp",[
    ("""ToySupportBatchStep stepToySupportBatch(World& world,std::span<const ToySupportModel> models,
                                      CollisionFieldBuild field_build,ToySupportFieldSchedule schedule) {""",
     """ToySupportBatchStep stepToySupportBatch(World& world,std::span<const ToySupportModel> models,
                                      CollisionFieldBuild field_build,ToySupportFieldSchedule schedule) {
    probe::Timer plan(probe::plan);"""),
    ("    World staged=world;\n", "    plan.stop();\n    probe::Timer copy(probe::outer);\n    World staged=world;\n    copy.stop();\n"),
    ("    report.physics=staged.step();", "    probe::Timer dynamics(probe::stock);\n    report.physics=staged.step();\n    dynamics.stop();"),
    ("    world=std::move(staged);\n    return report;", "    probe::Timer publication(probe::commit);\n    world=std::move(staged);\n    return report;"),
])
modify("src/lab/live_split.cpp",[
    ("""std::vector<BodyId> StaticSplitExperiment::cutTransaction(World& world,const CutRequest& request,
        CollisionFieldBuild field_build,bool omit_anchor_map,bool reuse_retained) {""",
     """std::vector<BodyId> StaticSplitExperiment::cutTransaction(World& world,const CutRequest& request,
        CollisionFieldBuild field_build,bool omit_anchor_map,bool reuse_retained) {
    probe::Timer split(probe::split);"""),
    ("    const auto& [source,voxel,anchors]=request;",
     "    probe::Timer checks(probe::checks);\n    const auto& [source,voxel,anchors]=request;"),
    ("    const auto pose = parent.gridTransform();","    checks.stop();\n    probe::Timer topology(probe::topology);\n    const auto pose = parent.gridTransform();"),
    ("    const auto before=reuse_retained?currentField(world.body(cut.source)):nullptr;",
     "    probe::Timer retained_shape(probe::retained);\n    const auto before=reuse_retained?currentField(world.body(cut.source)):nullptr;"),
    ("    // Copy for failure atomicity, as in the original one-source path.",
     "    retained_shape.stop();\n    // Copy for failure atomicity, as in the original one-source path."),
    ("    World staged = world;", "    probe::Timer local_copy(probe::inner);\n    World staged = world;\n    local_copy.stop();\n    probe::Timer handoff(probe::handoff);"),
])
modify("src/collision.cpp",[
    ("void CollisionShape::rebuild(const BrickMap& map,CollisionFieldBuild mode,DeterministicPairExecutor* field_workers,\n                             const RetainedFieldSource* old) {",
     "void CollisionShape::rebuild(const BrickMap& map,CollisionFieldBuild mode,DeterministicPairExecutor* field_workers,\n                             const RetainedFieldSource* old) {\n    probe::Timer shape(probe::shape),construction(probe::construction);"),
    ("    BoundaryDistanceTree tree(std::move(faces));","    construction.stop();\n    probe::Timer field(probe::field);\n    BoundaryDistanceTree tree(std::move(faces));"),
    ("    sdf_bricks_.reserve(allocated);", "    if(probe::active){probe::active->field_bricks+=allocated;probe::active->field_nodes+=allocated*1728ULL;}\n    sdf_bricks_.reserve(allocated);"),
    ("            for(int k=0;k<12;++k)for(int j=0;j<12;++j)for(int i=0;i<12;++i) {",
     "            if(probe::active)probe::active->distance_evals+=(previous_x>=0?8:12)*(previous_y>=0?8:12)*(previous_z>=0?8:12);\n"
     "            for(int k=0;k<12;++k)for(int j=0;j<12;++j)for(int i=0;i<12;++i) {"),
    ("    rebuildProjectionCache();\n}", "    field.stop();\n    probe::Timer projection(probe::projection);\n    rebuildProjectionCache();\n}"),
])
