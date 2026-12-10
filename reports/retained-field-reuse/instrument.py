"""Generate an instrumented scratch copy; it must not be used for whole-cut latency."""
from pathlib import Path
import sys
root,out=map(Path,sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)

def transform(path,edits):
    src=(root/path).read_text()
    for a,b in edits:
        assert src.count(a)==1,(path,a)
        src=src.replace(a,b)
    (out/Path(path).name).write_text('#include "probe.hpp"\n'+src)

transform("src/lab/live_split.cpp",[
    ("    const auto before=reuse_retained?currentField(world.body(cut.source)):nullptr;",
     "    {\n    probe::Retained field_clock;\n    const auto before=reuse_retained?currentField(world.body(cut.source)):nullptr;"),
    ("    cut.retained_shape=buildCutField(cut.retained,field_build,before.get(),cut.first_removed,cut.last_removed);",
     "    cut.retained_shape=buildCutField(cut.retained,field_build,before.get(),cut.first_removed,cut.last_removed);\n    }"),
])
transform("src/collision.cpp",[
    ("    const auto compute=[&]<bool reuse_bounds>(IVec3 cell) {",
     """    const auto compute=[&]<bool reuse_bounds>(IVec3 cell) {
        if(probe::tally)++(probe::retained?probe::tally->retained_evals:probe::tally->detached_evals);"""),
    ("                        values=old->before.sdf_bricks_[source].values;",
     """                        if(probe::tally&&probe::retained)++probe::tally->copied_bricks;
                        values=old->before.sdf_bricks_[source].values;"""),
    ("            std::int32_t previous_x=-1,previous_y=-1,previous_z=-1;",
     """            if(probe::tally&&probe::retained)++probe::tally->rebuilt_bricks;
            std::int32_t previous_x=-1,previous_y=-1,previous_z=-1;"""),
])
