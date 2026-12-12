"""Passively capture C01 late motion with sleeping disabled. All full states must match the native CLI."""
from argparse import ArgumentParser
from pathlib import Path
import csv,json,os,resource,subprocess
from pair_capture import HERE,ROOT,FLAGS,OBJECTS,replace
from prp04_live import CASES,collect
from fixed_runs import sha,require
from prp04_origin import WORLD

TOP={'h6':211,'h7':216,'i5':213,'h2':184}
def build(out):
    out.mkdir(parents=True)
    src=ROOT/'src/world.cpp'
    require(sha(src)==WORLD,'source')
    w=src.read_text()
    anchor='            coverage::Receipt observed;'
    w=replace(w,anchor,anchor+'std::vector<Contact> late;')
    w=replace(w,'inspect?&raw:nullptr','(inspect || tip04::observe(tick_+1,a.id,b.id))?&raw:nullptr')
    anchor='                    output.alert_heap=raw.capacity()*sizeof(Contact);'
    w=replace(w,anchor,anchor+"""
                    if(tip04::observe(tick_+1,a.id,b.id))output.late=raw;
""")
    anchor='            addStats(output.stats);'
    w=replace(w,anchor,anchor+"""
            for(const auto& p:output.late)
                tip04::contact(tick_+1,substep,'U',a,b,p);
""")
    anchor='        if(fixed_work::enabled && config_.research_contact_blocks) {'
    w=replace(w,anchor,"        tip04::body(bodies_[tip04::target],tick_+1,substep,'B');\n"+anchor)
    anchor='        tick_history.advance(constraints,'
    w=replace(w,anchor,"""
        tip04::body(bodies_[tip04::target],tick_+1,substep,'V');
        if(tick_>=200)for(const auto& r:constraints)
            tip04::contact(tick_+1,substep,'J',bodies_[r.key.a],bodies_[r.key.b],r.contact,r.normal_impulse,r.tangent);
"""+anchor)
    (out/'world.cpp').write_text('#include "prp04_tip_tape.hpp"\n'+w)
    libs=[name.replace('build/','build/fixed-work/')for name in OBJECTS]
    subprocess.run([*FLAGS,'-I'+str(Path(__file__).resolve().parent),"-DVOXICS_PRP02_FIXED_WORK=1",
                    out/'world.cpp',out.parent/'origin'/'driver.cpp',*libs,'-o',out/'observe'],cwd=ROOT,check=True)
def run(d,key,mode):
    out=d/'tip'
    r,h=collect(d,key,4,mode,True,True,run=False)
    env={k:v for k,v in os.environ.items() if not k.startswith('ORIGIN_')}
    env.update(ORIGIN_SEED=str(CASES[key]),TIP_ID=str(TOP[key]),ORIGIN_AWAKE='1')
    if mode=='cov':env['ORIGIN_C']='1'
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
    print(key,mode,meta['cpu_s'],f.stat().st_size,flush=True)
if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('action',choices=['compile',*TOP],nargs='+')
    p.add_argument('--mode',choices=['cov','rub'],default='cov')
    a=p.parse_args()
    d=a.folder.resolve()
    for key in a.action:
        if key=='compile':build(d/'tip')
        else:run(d,key,a.mode)
