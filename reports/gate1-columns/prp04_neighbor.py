"""Passive i5 check: when did the changed stack transfer motion to 213?"""
from argparse import ArgumentParser
from pathlib import Path
import json,math,os,resource,subprocess
from pair_capture import HERE,ROOT,FLAGS,OBJECTS,replace
from prp04_live import CASES,collect
from fixed_runs import sha,require
from prp04_origin import WORLD
from prp04_shapes import Scene,read,near

def build(out):
    out.mkdir(parents=True)
    src=ROOT/'src/world.cpp'
    require(sha(src)==WORLD,'observer base')
    header=replace((HERE/'prp04_tape.hpp').read_text(),'tick<=t+2;', 'tick<=t+39;')
    (out/'prp04_tape.hpp').write_text(header)
    w=src.read_text()
    for anchor,code in [
            ('        std::sort(pairs.begin(),pairs.end());',"p4::poses(bodies_,tick_+1,substep,'B');"),
            ('        metrics.solver_ms+=elapsed(velocity_start);',"p4::poses(bodies_,tick_+1,substep,'I');"),
            ('        if(substep+1==config_.substeps)final_rows=',"p4::poses(bodies_,tick_+1,substep,'C');"),
            ('        tick_history.advance(constraints,','p4::solved(constraints,tick_+1,substep);')]:
        w=replace(w,anchor,'        '+code+'\n'+anchor)
    inc='#include "prp04_tape.hpp"\n'
    app=(out.parent/'origin'/'driver.cpp').read_text()
    anchor='    for(int t=1;t<=selection.ticks;++t) {'
    app=replace(app,anchor,'    p4::vertices(world);\n'+anchor)
    (out/'observer-world.cpp').write_text(inc+w)
    (out/'driver.cpp').write_text(inc+app)
    libs=[name.replace('build/','build/fixed-work/')for name in OBJECTS]
    subprocess.run([*FLAGS,"-DVOXICS_PRP02_FIXED_WORK=1",out/'observer-world.cpp',
                    out/'driver.cpp',*libs,'-o',out/'observe'],cwd=ROOT,check=True)

def run(d,mode,live):
    out=d/'neighbor'
    r,h=collect(d,'i5',4,mode,False,True,run=False)
    env={k:v for k,v in os.environ.items() if not k.startswith(('P4_','ORIGIN_'))}
    env.update(ORIGIN_SEED=str(CASES['i5']),P4_LO='212',P4_HI='213',P4_T='60',P4_TIP='0')
    if mode=='cov':env['ORIGIN_C']='1'
    f=out/(r['label']+'.csv')
    if live:
        b=resource.getrusage(resource.RUSAGE_CHILDREN)
        with f.open('xb')as writer:
            subprocess.run([out/'observe','full','4','--research-load-horizon'],stdout=writer,cwd=ROOT,env=env,check=True)
        e=resource.getrusage(resource.RUSAGE_CHILDREN)
        meta=dict(binary=sha(out/'observe'),file=sha(f),states=r['states'],cpu_s=e.ru_utime+e.ru_stime-b.ru_utime-b.ru_stime)
        f.with_suffix('.json').write_text(json.dumps(meta,sort_keys=True)+'\n')
    meta=json.loads(f.with_suffix('.json').read_bytes())
    require(meta['binary']==sha(out/'observe')and meta['file']==sha(f) and meta['states']==r['states'],'detached tape')
    tape=read(f)
    require([x[0]for x in tape['I']]+[x[1]for x in tape['H']]==h,'trajectory')
    s=Scene(tape)
    require(s.ids==[212,213]and len(s.poses)==44*4*3,'pose window')
    ledger=[]
    for t in range(56,100):
        for u in range(4):
            g=near(*s.pair(t,u))
            js=s.select('J',t,u)
            require(all(x[:2]==['212','213']for x in js),'incorrect dynamic pair')
            impulse=math.fsum(float(x[4])for x in js)
            require(impulse>=0,'negative normal')
            ledger.append([t,u,g['gap_m']*1000,g['overlaps'],len(js),impulse,
                           min((float(x[3])*1000 for x in js),default=None)])
    pos=[x for x in ledger if x[5]>0]
    return dict(meta=meta,columns='tick substep signed_gap_mm overlap_cells rows normal_Ns min_row_gap_mm',
                observation_ticks=[56,99],first_row=next((x for x in ledger if x[4]),None),
                first_positive=pos[0]if pos else None,last_positive=pos[-1]if pos else None,
                min_gap=min(ledger,key=lambda x:x[2]),positive_substeps=len(pos),
                cumulative_normal_Ns=math.fsum(x[5]for x in pos),
                records=[x for x in ledger if 57<=x[0]<=61 or x[5]>0])
if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("--run",action="store_true")
    a=p.parse_args()
    d=a.folder.resolve()
    if a.run:build(d/'neighbor')
    print(json.dumps({mode:run(d,mode,a.run)for mode in ('rub','cov')},sort_keys=True,allow_nan=False,indent=2))
