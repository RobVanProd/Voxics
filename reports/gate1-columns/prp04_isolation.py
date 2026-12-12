"""Separate whole-scene clearance observer to challenge the floor-only interpretation."""
from argparse import ArgumentParser
from pathlib import Path
import csv,json,os,resource,subprocess
from pair_capture import ROOT,FLAGS,OBJECTS,replace
from prp04_origin import WORLD
from prp04_tip_tape import TOP
from prp04_live import collect,CASES
from fixed_runs import sha,require

def build(out):
    out.mkdir(parents=True)
    src=ROOT/'src/world.cpp'
    require(sha(src)==WORLD,'base')
    a='        auto constraints=discover(substep);'
    w=replace(src.read_text(),a,"        alone04::test(bodies_,tick_+1,substep);\n"+a)
    (out/'world.cpp').write_text('#include "prp04_isolation.hpp"\n'+w)
    libs=[name.replace('build/','build/fixed-work/')for name in OBJECTS]
    subprocess.run([*FLAGS,'-I'+str(Path(__file__).resolve().parent),"-DVOXICS_PRP02_FIXED_WORK=1",
                    out/'world.cpp',out.parent/'origin'/'driver.cpp',*libs,'-o',out/'observe'],cwd=ROOT,check=True)

def check(d,key,mode,live):
    out=d/'isolation'
    r,h=collect(d,key,4,mode,False,True,run=False)
    path=out/(r['label']+'.csv')
    if live:
        env={k:v for k,v in os.environ.items()if not k.startswith('ORIGIN_')}
        env.update(ORIGIN_SEED=str(CASES[key]),TIP_ID=str(TOP[key]))
        if mode=='cov':env['ORIGIN_C']='1'
        b=resource.getrusage(resource.RUSAGE_CHILDREN)
        with path.open('xb')as f:
            subprocess.run([out/'observe','full','4','--research-load-horizon'],stdout=f,cwd=ROOT,env=env,check=True)
        e=resource.getrusage(resource.RUSAGE_CHILDREN)
        meta=dict(binary=sha(out/'observe'),file=sha(path),states=r['states'],target=TOP[key],
                  cpu_s=e.ru_utime+e.ru_stime-b.ru_utime-b.ru_stime)
        path.with_suffix('.json').write_text(json.dumps(meta,sort_keys=True)+'\n')
    meta=json.loads(path.with_suffix('.json').read_bytes())
    require(sha(path)==meta['file']and meta['binary']==sha(out/'observe')and
            meta['states']==r['states']and meta['target']==TOP[key],'source')
    rows=list(csv.reader(path.open()))
    require([x[1 if x[0]=='I'else 2]for x in rows if x[0] in ('I','H')]==h,'observer drift')
    bounds=[[*map(int,x[1:-1]),float(x[-1])]for x in rows if x[0]=='L']
    require([x[:3]for x in bounds]==[[t,s,215]for t in range(277,361)for s in range(4)],'missing means')
    def summarize(series):
        return dict(n=len(series),box_pairs=sum(x[2]for x in series),rechecked=sum(x[3]for x in series),
                    cell_pairs=sum(x[4]for x in series),minimum=min(series,key=lambda x:x[-1]),
                    inconclusive_5mm=sum(x[-1]<=.005+1.e-9 for x in series))
    return dict(meta=meta,through300=summarize(bounds[:96]),tail=summarize(bounds[96:]))
if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('--run',action='store_true')
    a=p.parse_args()
    d=a.folder.resolve()
    if a.run:build(d/'isolation')
    result={k:check(d,k.split('-')[0],'rub'if '-' in k else 'cov',a.run)for k in ('h6','h7','i5','i5-A')}
    print(json.dumps(result,sort_keys=True,indent=2,allow_nan=False))
