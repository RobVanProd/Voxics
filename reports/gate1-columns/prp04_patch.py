"""Passive scan for first-touch speculative pressure on a cold spanning patch."""
from argparse import ArgumentParser
from pathlib import Path
import csv
import json
import os
import resource
import subprocess
from pair_capture import ROOT,HERE,FLAGS,OBJECTS,replace
from prp03_live import CASES,collect
from prp03_tape import LINKED,DRIVER
from fixed_runs import sha,require

def build(out):
    out.mkdir(parents=True)
    w=ROOT/'src/world.cpp'
    d=HERE/'observe.cpp'
    require((sha(w),sha(d))==(LINKED,DRIVER),"source drift")
    t=replace(w.read_text(),"            std::size_t alert_heap{};", "            std::size_t alert_heap{};bool first{},warn{};")
    k="                    output.alert_heap=raw.capacity()*sizeof(Contact);"
    t=replace(t,k,k+"""
                    if(!plane && !history_view)output.first=p4::firstPatch(a,b,margin,quantum,h,manifold);
                    if(inspect)output.warn=p4::front(a,b,margin,quantum,h,config_.penetration_slop_m,raw,manifold);""")
    k="            addStats(output.stats);"
    t=replace(t,k,r"""
            if(output.first || output.warn)
                std::cout<<"F,"<<tick_+1<<','<<substep<<','<<a.id<<','<<b.id<<','<<output.first
                         <<','<<output.warn<<','<<unsigned(manifold.count)<<'\n';
"""+k)
    (out/"world.cpp").write_text('#include <iostream>\n#include "prp04_patch.hpp"\n#include "prp04_front.hpp"\n'+t)
    app=replace(d.read_text(),"Rng rng{0x564f5849U};",'Rng rng{std::uint32_t(std::stoul(std::getenv("P4_SEED")))};')
    app=replace(app,"    World world(config);","    config.research_linked_rubble=true;\n    World world(config);")
    i=app.index("        for(const Body& b:world.bodies())")
    j=app.index("    // The optional full projection")
    (out/"app.cpp").write_text("#include <cstdlib>\n"+app[:i]+"    }\n"+app[j:])
    objects=[p.replace("build/","build/fixed-work/") for p in OBJECTS]
    subprocess.run([*FLAGS,"-DVOXICS_PRP02_FIXED_WORK=1",out/"world.cpp",out/"app.cpp",*objects,"-o",out/"observer"],
                   cwd=ROOT,check=True)

def run(out,base,k):
    r,h=collect(base,k,4,'rub',False,True,run=False)
    f=out/(k+'.csv')
    env=dict(os.environ,P4_SEED=str(CASES[k]))
    begin=resource.getrusage(resource.RUSAGE_CHILDREN)
    with f.open('xb')as writer:
        subprocess.run([out/'observer','full','4','--research-load-horizon'],env=env,stdout=writer,cwd=ROOT,check=True)
    end=resource.getrusage(resource.RUSAGE_CHILDREN)
    data=list(csv.reader(f.open()))
    hashes=[x[1 if x[0]=='I' else 2]for x in data if x[0]in ('I','H')]
    require(hashes==h,'observer changed state')
    hits=[list(map(int,row[1:]))for row in data if row[0]=='F']
    result=dict(binary=sha(out/'observer'),source=sha(HERE/'prp04_patch.hpp'),file=sha(f),states=r['states'],
                cpu_s=end.ru_utime+end.ru_stime-begin.ru_utime-begin.ru_stime,triggers=hits)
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
