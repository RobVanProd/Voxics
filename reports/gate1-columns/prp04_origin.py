"""Post-freeze C01 observer: per-body lineage and reason to withhold sleep.
Compile in scratch. Every launch must match all 361 official hashes."""
from argparse import ArgumentParser
from pathlib import Path
import csv
import json
import os
import resource
import subprocess
from pair_capture import HERE,ROOT,FLAGS,OBJECTS,replace
from prp03_tape import DRIVER
from prp04_live import CASES,collect
from fixed_runs import sha,require
WORLD="088415c5a8670546c4c35f783ab74dd288bf868f9da8365ac3514d13318f6fb1"

K=r"""
                    std::cout<<"K,"<<tick_+1<<','<<substep<<','<<a.id<<','<<b.id<<','
                             <<d.admitted<<','<<unsigned(manifold.count)<<'\n';
"""
Q=r"""
        std::uint64_t tag=1469598103934665603ULL;
        hashVec(tag,b.position);hashVec(tag,b.linear_velocity);hashVec(tag,b.angular_velocity);
        hashDouble(tag,b.orientation.w);hashDouble(tag,b.orientation.x);
        hashDouble(tag,b.orientation.y);hashDouble(tag,b.orientation.z);
        hashWord(tag,b.sleeping);hashDouble(tag,b.sleep_timer);
        std::cout<<"D,"<<tick_+1<<','<<b.id<<','<<tag<<'\n';
        if(tick_>=179 && !b.sleeping){
            const auto p=b.position;
            std::cout<<"Q,"<<tick_+1<<','<<b.id<<','<<sleep_uf.root(b.id)<<','<<b.sleep_timer
                     <<','<<quiet<<','<<speed<<','<<angular<<','<<correction_speed<<','<<correction_angular
                     <<','<<body_penetration[b.id]<<','<<discovery_penetration[b.id]
                     <<','<<envelope_valid_tick[b.id]<<','<<supported[sleep_uf.root(b.id)]
                     <<','<<p.x<<','<<p.y<<','<<p.z<<','<<b.linear_velocity.y<<'\n';
        }
"""
S=r"""
        if(tick_>=179 && !b.sleeping)std::cout<<"A,"<<tick_+1<<','<<b.id<<'\n';
"""

def build(out):
    out.mkdir(parents=True)
    src=ROOT/'src/world.cpp'
    app=HERE/'observe.cpp'
    require((sha(src),sha(app))==(WORLD,DRIVER),"bad observer base")
    w=src.read_text()
    for anchor,extra in [('                    v.edge_rows+=d.admitted;v.fronts+=d.front;',K),
                         ('        if(!quiet || !config_.sleep_enabled)b.sleep_timer=0;',Q),
                         ('        if(b.sleeping)++metrics.sleeping_bodies;else ++metrics.active_bodies;',S)]:
        w=replace(w,anchor,extra+anchor)
    (out/'observer-world.cpp').write_text('#include <iostream>\n'+w)
    a=replace(app.read_text(),'Rng rng{0x564f5849U};','Rng rng{std::uint32_t(std::stoul(std::getenv("ORIGIN_SEED")))};')
    a=replace(a,'    World world(config);','''    config.research_linked_rubble=true;
    config.research_collision_coverage=std::getenv("ORIGIN_C")!=nullptr;
    config.sleep_enabled=std::getenv("ORIGIN_AWAKE")==nullptr;
    World world(config);''')
    a=a[:a.index("        for(const Body& b:world.bodies())")]+"    }\n"+a[a.index("    // The optional full projection"):]
    (out/'driver.cpp').write_text('#include <cstdlib>\n'+a)
    libs=[name.replace('build/','build/fixed-work/')for name in OBJECTS]
    subprocess.run([*FLAGS,"-DVOXICS_PRP02_FIXED_WORK=1",out/'observer-world.cpp',out/'driver.cpp',
                    *libs,'-o',out/'observe'],cwd=ROOT,check=True)

def run(out,d,key,mode,awake):
    r,history=collect(d,key,4,mode,awake,True,run=False)
    env={k:v for k,v in os.environ.items() if not k.startswith('ORIGIN_')}
    env['ORIGIN_SEED']=str(CASES[key])
    if mode=='cov':env['ORIGIN_C']='1'
    if awake:env['ORIGIN_AWAKE']='1'
    f=out/(r['label']+'.csv')
    b=resource.getrusage(resource.RUSAGE_CHILDREN)
    with f.open('xb') as writer:
        subprocess.run([out/'observe','full','4','--research-load-horizon'],stdout=writer,cwd=ROOT,env=env,check=True)
    e=resource.getrusage(resource.RUSAGE_CHILDREN)
    with f.open() as reader:seq=[x[1 if x[0]=='I' else 2]for x in csv.reader(reader)if x[0] in ('I','H')]
    require(seq==history,"observed dynamics diverged")
    meta=dict(binary=sha(out/'observe'),file=sha(f),states=r['states'],
              cpu_s=e.ru_utime+e.ru_stime-b.ru_utime-b.ru_stime)
    f.with_suffix('.json').write_text(json.dumps(meta,sort_keys=True)+'\n')
    print(key,mode,meta['cpu_s'],flush=True)

if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('actions',nargs='+')
    p.add_argument('--awake',action='store_true')
    p.add_argument('--mode',choices=('rub','cov'),default='cov')
    a=p.parse_args()
    for item in a.actions:
        d=a.folder.resolve()
        if item=='compile':build(d/'origin')
        else:run(d/'origin',d,item,a.mode,a.awake)
