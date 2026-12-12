"""Late contact-support geometry. Passive observation, no collider edits."""
from argparse import ArgumentParser
from pathlib import Path
import csv,json,os,resource,subprocess
from pair_capture import HERE,ROOT,FLAGS,OBJECTS,replace
from prp04_live import CASES,collect
from fixed_runs import sha,require
from prp04_origin import WORLD
from prp04_tip_tape import TOP

def build(out):
    out.mkdir(parents=True)
    src=ROOT/'src/world.cpp'
    require(sha(src)==WORLD,'observer base')
    hdr=replace((HERE/'prp04_tape.hpp').read_text(),'tick+4>=t && tick<=t+2','tick>=t && tick<=360')
    (out/'prp04_tape.hpp').write_text(hdr)
    w=src.read_text()
    a='        auto constraints=discover(substep);'
    w=replace(w,a,"        p4::poses(bodies_,tick_+1,substep,'B');\n"+a)
    inc='#include "prp04_tape.hpp"\n'
    driver=(out.parent/'origin'/'driver.cpp').read_text()
    a='    for(int t=1;t<=selection.ticks;++t) {'
    driver=replace(driver,a,'    p4::vertices(world);\n'+a)
    (out/'observer-world.cpp').write_text(inc+w)
    (out/'driver.cpp').write_text(inc+driver)
    libs=[name.replace('build/','build/fixed-work/')for name in OBJECTS]
    subprocess.run([*FLAGS,"-DVOXICS_PRP02_FIXED_WORK=1",out/'observer-world.cpp',
                    out/'driver.cpp',*libs,'-o',out/'observe'],cwd=ROOT,check=True)

def run(d,key,mode,awake):
    out=d/'floor'
    r,h=collect(d,key,4,mode,awake,True,run=False)
    env={k:v for k,v in os.environ.items()if not k.startswith(('P4_','ORIGIN_'))}
    env.update(ORIGIN_SEED=str(CASES[key]),P4_LO=str(TOP[key]-36),P4_HI=str(TOP[key]),P4_T='201',P4_TIP='0')
    if mode=='cov':env['ORIGIN_C']='1'
    if awake:env['ORIGIN_AWAKE']='1'
    f=out/(r['label']+'.csv')
    b=resource.getrusage(resource.RUSAGE_CHILDREN)
    with f.open('xb')as writer:
        subprocess.run([out/'observe','full','4','--research-load-horizon'],stdout=writer,cwd=ROOT,env=env,check=True)
    e=resource.getrusage(resource.RUSAGE_CHILDREN)
    with f.open()as reader:seen=[x[1 if x[0]=='I' else 2] for x in csv.reader(reader)if x[0] in ('I','H')]
    require(seen==h,'changed trajectory')
    meta=dict(binary=sha(out/'observe'),file=sha(f),states=r['states'],target=TOP[key],
              cpu_s=e.ru_utime+e.ru_stime-b.ru_utime-b.ru_stime)
    f.with_suffix('.json').write_text(json.dumps(meta,sort_keys=True)+'\n')
    print(key,mode,awake,meta['cpu_s'],f.stat().st_size,flush=True)

if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('action',choices=['compile',*TOP],nargs='+')
    p.add_argument('--mode',choices=['cov','rub'],default='cov')
    p.add_argument('--awake',action='store_true')
    a=p.parse_args()
    d=a.folder.resolve()
    for key in a.action:
        if key=='compile':build(d/'floor')
        else:run(d,key,a.mode,a.awake)
