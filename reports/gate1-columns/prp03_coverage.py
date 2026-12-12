#!/usr/bin/env python3
"""Trace the worst held-out pair in an observer build, with no returned impulses."""
from argparse import ArgumentParser
import json
from pathlib import Path
import os
import subprocess

from pair_capture import ROOT, HERE, FLAGS, OBJECTS, replace
from prp03_live import collect, CASES
from prp03_tape import LINKED, DRIVER
from fixed_runs import require, sha

ORACLE="687b2413554731c5881210fc95336ddaabeef4b365ac151c90010b788560f64b"
FIELDS="sdf_queries candidate_contacts reduced_contacts invalid_gradients saturated_queries outside_band_queries omitted_normal_groups rejected_speculative_normals rejected_penetrating_normals".split()


def compile_observer(d):
    d.mkdir(parents=True)
    src=ROOT/"src/world.cpp"
    oracle=ROOT/"tests/overlap_oracle.hpp"
    driver=HERE/"observe.cpp"
    require((sha(src),sha(oracle),sha(driver))==(LINKED,ORACLE,DRIVER),"observer sources")
    # Same validator; filter only which dynamic bodies it inspects.
    body=oracle.read_text()
    func=body[body.index("inline VoxelOverlapStats validateDynamicOverlap"):body.index("} // namespace voxics")]
    func=replace(func,"validateDynamicOverlap(","reportedPair(")
    func=replace(func,"if (!body.is_static)","if (!body.is_static && (body.id==157 || body.id==193))")
    src=src.read_text()
    condition="tick_>=34 && tick_<=37"
    def before(anchor,observer):
        nonlocal src
        src=replace(src,anchor,observer+"\n"+anchor)
    for tag,anchor in (("before","        std::sort(pairs.begin(),pairs.end());"),
                       ("integrated","        metrics.solver_ms+=elapsed(velocity_start);"),
                       ("corrected","        if(substep+1==config_.substeps)final_rows=")):
        before(anchor, f'''        if({condition}) {{
            const auto q=reportedPair(*this);
            std::cout<<"G,"<<(tick_+1)<<','<<substep<<",{tag},"<<q.max_overlap
                     <<','<<q.overlapping_voxel_pairs<<'\\n';
        }}''')
    output="".join("<<','<<output.stats."+k for k in FIELDS)
    before("            addStats(output.stats);", f'''            if({condition} &&
                ((a.id==157 && b.id==193)||(b.id==157 && a.id==193))) {{
                std::cout<<"N,"<<(tick_+1)<<','<<substep{output}
                         <<','<<unsigned(manifold.count)<<'\\n';
            }}''')
    src='#include "overlap_oracle.hpp"\n#include <iostream>\nnamespace voxics {\n'+func+'}\n'+src
    (d/"coverage.cpp").write_text(src)
    app=replace(driver.read_text(),"Rng rng{0x564f5849U};",'Rng rng{std::uint32_t(std::stoul(std::getenv("P3_SEED")))};')
    app=replace(app,"    World world(config);",'''    config.research_linked_rubble=std::getenv("P3_A")!=nullptr;
    World world(config);''')
    k=app.index("        for(const Body& b:world.bodies())")
    j=app.index("    // The optional full projection",k)
    (d/"run.cpp").write_text("#include <cstdlib>\n"+app[:k]+"    }\n"+app[j:])
    objects=[p.replace("build/","build/fixed-work/") for p in OBJECTS]
    subprocess.run([*FLAGS,"-DVOXICS_PRP02_FIXED_WORK=1",d/"coverage.cpp",d/"run.cpp",*objects,
                    "-o",d/"observer"],cwd=ROOT,check=True)


def inspect(d,folder,mode,run):
    active=mode=="rub"
    direct,history=collect(folder,"h6",8 if active else 4,mode,False,True,run=False)
    path=d/(mode+".trace")
    if run:
        env={a:b for a,b in os.environ.items() if not a.startswith("P3_")}
        env["P3_SEED"]=str(CASES["h6"])
        if active:
            env["P3_A"]="1"
        with path.open("xb") as out:
            subprocess.run([d/"observer","full","4","--research-load-horizon"],env=env,stdout=out,check=True)
    data=[line.split(",") for line in path.read_text().splitlines()]
    require([r[1] if r[0]=="I" else r[2] for r in data if r[0] in ("I","H")]==history,"direct CLI parity")
    frame={}
    for rec in data:
        if rec[0] not in ("G","N"):
            continue
        key=rec[1]+"."+rec[2]
        row=frame.setdefault(key,{})
        if rec[0]=="G":
            require(rec[3] not in row,"duplicate sampling stage")
            row[rec[3]]=dict(depth_m=float(rec[4]),overlapping_cells=int(rec[5]))
        else:
            require("discovery" not in row,"duplicate pair query")
            row["discovery"]=dict(zip(FIELDS+["kept"],map(int,rec[3:]),strict=True))
    require(len(frame)==16 and all(all(x in row for x in ("before","integrated","corrected"))
                    for row in frame.values()),"missing stages")
    for t in (36,37):
        depth=next(float(r[8]) for r in data if r[:2]==["H",str(t)])
        require(depth==frame[f"{t}.3"]["corrected"]["depth_m"],"world vs pair maximum")
    return dict(states=direct["states"],trace=sha(path),rows=frame)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("outputs",type=Path)
    p.add_argument("action",choices=("compile","ref","rub","read"))
    a=p.parse_args()
    d=a.folder.resolve()
    if a.action=="compile":
        compile_observer(d)
    elif a.action=="read":
        r={m:inspect(d,a.outputs,m,False) for m in ("ref","rub")}
        print(json.dumps(r,sort_keys=True,indent=2,allow_nan=False))
    else:
        inspect(d,a.outputs,a.action,True)
