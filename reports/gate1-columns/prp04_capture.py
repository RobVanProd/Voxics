"""Sparse read-only discovery probe. Compile against unchanged, pinned Physics A."""
from argparse import ArgumentParser
from pathlib import Path
import hashlib
import json
import os
import resource
import subprocess
from pair_capture import ROOT, HERE, FLAGS, OBJECTS, replace
from prp03_live import collect, CASES
from prp03_tape import LINKED, DRIVER
from fixed_runs import sha, require
COLLISION="cfdcedfab4357eae9aef668dec7fbcab38100f54d0031b1d644c1e964f3ca317"
FILES=Path(__file__).resolve().parent


def compile_probe(out):
    out.mkdir(parents=True)
    w=ROOT/"src/world.cpp"
    c=ROOT/"src/collision.cpp"
    driver=HERE/"observe.cpp"
    require((sha(w),sha(c),sha(driver))==(LINKED,COLLISION,DRIVER),"engine or observer drift")
    sources={k:p.read_text() for k,p in (("w",w),("c",c),("app",driver))}
    def swap(k,before,after):
        sources[k]=replace(sources[k],before,after)
    def pre(k,before,insertion):
        swap(k,before,insertion+"\n"+before)
    for stage,anchor in (("B","        std::sort(pairs.begin(),pairs.end());"),
                         ("I","        metrics.solver_ms+=elapsed(velocity_start);"),
                         ("C","        if(substep+1==config_.substeps)final_rows=")):
        pre("w",anchor,f"        p4::poses(bodies_,tick_+1,substep,'{stage}');")
    pre("w","        tick_history.advance(constraints,", "        p4::solved(constraints,tick_+1,substep);")
    pre("w","                    manifold=plane?*plane:collide(view_a,", """                    p4::active=p4::observe(tick_+1,a.id,b.id);
                    p4::step=tick_+1; p4::part=substep;""")
    swap("w","inspect?&raw:nullptr","(inspect || p4::active)?&raw:nullptr")
    pre("w","                    output.hidden=inspect", """                    if(p4::active)p4::pair(manifold,stats,discovery_margin,raw);
                    p4::active=false;""")
    pre("c","            if(!source_compatible(q.normal_local)) {", """            if(p4::active) {
                const auto opposite=[&](Vec3 n){return -inverseRotate(source.transform.rotation,
                    rotate(target.transform.rotation,n));};
                p4::sample(reverse,sample,target_point,raw,q,opposite(raw.normal_local),opposite(q.normal_local),
                           source_compatible(raw.normal_local),source_compatible(q.normal_local));
            }""")
    swap("app","Rng rng{0x564f5849U};",'Rng rng{p4::number("P4_SEED")};')
    swap("app","    World world(config);","    config.research_linked_rubble=true;\n    World world(config);")
    pre("app","    for(int t=1;t<=selection.ticks;++t)","    p4::vertices(world);")
    app=sources["app"]
    sources["app"]=app[:app.index("        for(const Body& b:world.bodies())")]+"    }\n"+app[app.index("    // The optional full projection"):]
    for k,source in sources.items():
        (out/(k+".cpp")).write_text('#include "prp04_tape.hpp"\n'+source)
    objects=[p.replace("build/","build/fixed-work/") for p in OBJECTS if not p.endswith("/collision.o")]
    subprocess.run([*FLAGS,"-I"+str(FILES),"-DVOXICS_PRP02_FIXED_WORK=1",*[out/(k+".cpp") for k in sources],
                    *objects,"-o",out/"observe"],cwd=ROOT,check=True)


def run(out,base,key):
    r,h=collect(base,key,4,"rub",False,True,run=False)
    a,b=sorted(r["peaks"]["pair"])
    env={k:v for k,v in os.environ.items() if not k.startswith("P4_")}
    env.update(P4_SEED=str(CASES[key]),P4_LO=str(a),P4_HI=str(b),P4_T=str(r["peaks"]["sat"][1]),
               P4_TIP=str({"h6":211,"h7":216}.get(key,0)))
    f=out/(key+".csv")
    begin=resource.getrusage(resource.RUSAGE_CHILDREN)
    with f.open("xb") as writer:
        subprocess.run([out/"observe","full","4","--research-load-horizon"],env=env,stdout=writer,cwd=ROOT,check=True)
    end=resource.getrusage(resource.RUSAGE_CHILDREN)
    rows=[r.strip().split(",") for r in f.read_text().splitlines() if r[:2] in ("I,","H,")]
    require([r[1] if r[0]=="I" else r[2] for r in rows]==h,"passive probe changed history")
    result=dict(file=sha(f),binary=sha(out/"observe"),states=r["states"],
                cpu_s=end.ru_stime+end.ru_utime-begin.ru_stime-begin.ru_utime)
    (out/(key+".json")).write_text(json.dumps(result,sort_keys=True)+"\n")
    print(key,result,flush=True)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("base",type=Path)
    p.add_argument("actions",nargs="+")
    a=p.parse_args()
    d=a.folder.resolve()
    for action in a.actions:
        if action=="compile":
            compile_probe(d)
        else:
            run(d,a.base.resolve(),action)
