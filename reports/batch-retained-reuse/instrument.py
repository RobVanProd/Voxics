"""Count actual worker tasks, old ownership, and distance work in scratch only."""
from pathlib import Path
import sys
root,out=map(Path,sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
def transform(p,edits):
    s=(root/p).read_text()
    for a,b in edits:
        assert s.count(a)==1,(p,a)
        s=s.replace(a,b)
    (out/Path(p).name).write_text('#include "probe.hpp"\n'+s)
transform("src/lab/live_split.cpp",[
    ("        *slot.output=buildCutField(*slot.map,field_build,slot.before.get(),slot.first_removed,slot.last_removed);",
     "        probe::Start observe(i,slot.before.get());\n        *slot.output=buildCutField(*slot.map,field_build,slot.before.get(),slot.first_removed,slot.last_removed);"),
])
transform("src/collision.cpp",[
    ("    const auto compute=[&]<bool reuse_bounds>(IVec3 cell) {",
     "    const auto compute=[&]<bool reuse_bounds>(IVec3 cell) {\n        if(probe::slot)++probe::slot->calls;"),
    ("                        values=old->before.sdf_bricks_[source].values;",
     "                        if(probe::slot)++probe::slot->copied;\n                        values=old->before.sdf_bricks_[source].values;"),
])
