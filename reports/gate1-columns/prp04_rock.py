"""Passive C4 rocking-contact census. No crossing flag reaches the A solver."""
from argparse import ArgumentParser
import csv
from pathlib import Path
import json
import os
import resource
import subprocess
from pair_capture import ROOT,HERE,FLAGS,OBJECTS,replace
from prp03_live import CASES,collect
from prp03_tape import LINKED,DRIVER
from fixed_runs import sha,require

SHOW=r"""
            const auto& r=output.rock;
            if(r.compact && r.approach)
                std::cout<<"W,"<<tick_+1<<','<<substep<<','<<a.id<<','<<b.id
                         <<','<<r.flag()<<','<<r.opening<<','<<r.closing<<','<<r.kept_min
                         <<','<<r.kept_max<<','<<r.fastest<<','<<r.far_gap<<','<<r.arrival<<'\n';
"""

def build(out):
    out.mkdir(parents=True)
    w=ROOT/'src/world.cpp'
    d=HERE/'observe.cpp'
    require((sha(w),sha(d))==(LINKED,DRIVER),"source drift")
    t=replace(w.read_text(),"            std::size_t alert_heap{};","            std::size_t alert_heap{};projection::Rock rock;")
    k="                    output.alert_heap=raw.capacity()*sizeof(Contact);"
    t=replace(t,k,k+"\n                    if(inspect)output.rock=projection::survey(a,b,margin,quantum,h,raw,manifold);")
    k="            addStats(output.stats);"
    t=replace(t,k,SHOW+k)
    (out/"world.cpp").write_text('#include <iostream>\n#include "prp04_rock.hpp"\n'+t)
    app=replace(d.read_text(),"Rng rng{0x564f5849U};",'Rng rng{std::uint32_t(std::stoul(std::getenv("P4_SEED")))};')
    app=replace(app,"    World world(config);","    config.research_linked_rubble=true;\n    World world(config);")
    i=app.index("        for(const Body& b:world.bodies())")
    j=app.index("    // The optional full projection")
    (out/"app.cpp").write_text("#include <cstdlib>\n"+app[:i]+"    }\n"+app[j:])
    objects=[p.replace("build/","build/fixed-work/") for p in OBJECTS]
    subprocess.run([*FLAGS,"-DVOXICS_PRP02_FIXED_WORK=1",out/"world.cpp",out/"app.cpp",*objects,"-o",out/"rock"],
                   cwd=ROOT,check=True)

def run(out,base,k):
    r,h=collect(base,k,4,'rub',False,True,run=False)
    f=out/(k+'.csv')
    env=dict(os.environ,P4_SEED=str(CASES[k]))
    begin=resource.getrusage(resource.RUSAGE_CHILDREN)
    with f.open('xb')as writer:
        subprocess.run([out/'rock','full','4','--research-load-horizon'],env=env,stdout=writer,cwd=ROOT,check=True)
    end=resource.getrusage(resource.RUSAGE_CHILDREN)
    data=list(csv.reader(f.open()))
    hashes=[x[1 if x[0]=='I' else 2]for x in data if x[0]in ('I','H')]
    require(hashes==h,'observer changed state')
    hits=[[*map(int,row[1:8]),*map(float,row[8:])]for row in data if row[0]=='W']
    result=dict(binary=sha(out/'rock'),source=sha(HERE/'prp04_rock.hpp'),file=sha(f),states=r['states'],
                cpu_s=end.ru_utime+end.ru_stime-begin.ru_utime-begin.ru_stime,arrivals=hits)
    (out/(k+'.json')).write_text(json.dumps(result,sort_keys=True)+'\n')
    print(k,len(hits),[x[:4]for x in hits if x[4]],flush=True)

if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("base",type=Path)
    p.add_argument("actions",nargs="+")
    a=p.parse_args()
    out=a.folder.resolve()
    for item in a.actions:
        if item=="compile":build(out)
        elif item=='report':
            print(json.dumps({k:json.loads((out/(k+'.json')).read_bytes())for k in CASES},sort_keys=True))
        else:run(out,a.base.resolve(),item)
