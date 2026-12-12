"""Separate simulation observer. Record the i5 propagation and two late energy balances."""
from argparse import ArgumentParser
from pathlib import Path
import csv,json,os,resource,subprocess
from pair_capture import HERE,ROOT,FLAGS,OBJECTS,replace
from prp03_tape import DRIVER
from prp04_live import CASES,collect
from fixed_runs import sha,require
from prp04_origin import WORLD

D=r"""
        if(link04::propagation(tick_+1))for(const auto& b:bodies_)if(!b.is_static){
            std::uint64_t tag=1469598103934665603ULL;
            hashVec(tag,b.position);hashVec(tag,b.linear_velocity);hashVec(tag,b.angular_velocity);
            hashQuat(tag,b.orientation);hashWord(tag,b.sleeping);hashDouble(tag,b.sleep_timer);
            std::cout<<"D,"<<tick_+1<<','<<substep<<','<<b.id<<','<<tag<<'\n';
        }
"""

def build(out):
    out.mkdir(parents=True)
    src=ROOT/'src/world.cpp'
    require(sha(src)==WORLD,"bad observer base")
    w=src.read_text()
    for anchor,name in [('        auto constraints=discover(substep);','B'),
                        ('        if(fixed_work::enabled && config_.research_contact_blocks) {','G'),
                        ('        tick_history.advance(constraints,','V'),
                        ('        metrics.solver_ms+=elapsed(velocity_start);','I'),
                        ('        if(substep+1==config_.substeps)final_rows=','P'),
                        ('    ++tick_;','A')]:
        code='        link04::stage(bodies_,config_.gravity,tick_+1,'+('4'if name=='A'else 'substep')+",'"+name+"');\n"
        if name=='P':code+=D
        if name=='V':code+='        link04::contacts(constraints,tick_+1,substep);\n'
        w=replace(w,anchor,code+anchor)
    (out/'observer-world.cpp').write_text('#include "prp04_link.hpp"\n'+w)
    libs=[name.replace('build/','build/fixed-work/')for name in OBJECTS]
    subprocess.run([*FLAGS,'-I'+str(Path(__file__).resolve().parent),"-DVOXICS_PRP02_FIXED_WORK=1",
                    out/'observer-world.cpp',out.parent/'origin'/'driver.cpp',*libs,'-o',out/'observe'],cwd=ROOT,check=True)

def run(d,key,mode):
    out=d/'link'
    r,h=collect(d,key,4,mode,False,True,run=False)
    env={k:v for k,v in os.environ.items() if not k.startswith('ORIGIN_')}
    env.update(ORIGIN_SEED=str(CASES[key]),ORIGIN_COL=str({'h6':31,'h7':36,'i5':33}[key]))
    if mode=='cov':env['ORIGIN_C']='1'
    f=out/(r['label']+'.csv')
    b=resource.getrusage(resource.RUSAGE_CHILDREN)
    with f.open('xb')as writer:
        subprocess.run([out/'observe','full','4','--research-load-horizon'],stdout=writer,cwd=ROOT,env=env,check=True)
    e=resource.getrusage(resource.RUSAGE_CHILDREN)
    with f.open()as reader:seen=[x[1 if x[0]=='I' else 2]for x in csv.reader(reader)if x[0] in ('I','H')]
    require(seen==h,'live path drift')
    meta=dict(binary=sha(out/'observe'),file=sha(f),states=r['states'],cpu_s=e.ru_utime+e.ru_stime-b.ru_utime-b.ru_stime)
    f.with_suffix('.json').write_text(json.dumps(meta,sort_keys=True)+'\n')
    print(key,mode,meta['cpu_s'],flush=True)

if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('actions',nargs='+')
    a=p.parse_args()
    d=a.folder.resolve()
    for item in a.actions:
        if item=='compile':build(d/'link')
        else:
            for mode in ('rub','cov'):run(d,item,mode)
