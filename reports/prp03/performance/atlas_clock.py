#!/usr/bin/env python3
"""Single-worker isolated SDF query sums. Separate from live Gate 1 qualification."""
import argparse,csv,fcntl,json,os,resource,subprocess as sp
from pathlib import Path
from statistics import median
from time import monotonic
from clocks import sha,load,require,stats,WINDOWS
from qualification import LOCK
from lattice_clock import normalize
from lattice import digest,PINS
from jobs import utc
from atlas_checks import check_image

ORDER=('BWS','WSB','SBW','BSW','SWB','WBS')


def collect(builds,checks,tape,out):
    require(all(digest(tape/(k+'.bin'))==v for k,v in PINS.items()),'wrong tape')
    out.mkdir(parents=True)
    c=load(checks)
    b={'B':load(builds['B']/'reason.json')}
    for k in 'WS':
        b[k]=check_image(builds[k].parent)
        require(b[k]==c[k]['build'],'changed held-out image')
    samples=[]
    pinned={k:normalize(d/'raw.log')[0] for k,d in builds.items()}
    with LOCK.open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        for i,order in enumerate(ORDER):
            for k in order:
                path=builds[k]/'bench'
                require(sha(path)==b[k]['binary'] and b[k]['tapes']==PINS,'changed image')
                file=out/f'{i}-{k}.log'
                r=dict(batch=i,arm=k,start=utc(),cpu=sorted(os.sched_getaffinity(0)))
                t=monotonic()
                u=resource.getrusage(resource.RUSAGE_CHILDREN)
                with file.open('x') as f:
                    sp.run([path,tape,'timed'],stdout=f,check=True)
                v=resource.getrusage(resource.RUSAGE_CHILDREN)
                r.update(end=utc(),wall_s=monotonic()-t,user_s=v.ru_utime-u.ru_utime,sys_s=v.ru_stime-u.ru_stime)
                counts,times=normalize(file)
                require(counts==pinned[k] and sha(path)==b[k]['binary'],'counts or binary changed')
                r.update(digest=sha(file))
                with file.with_suffix('.json').open('x') as f:json.dump(r,f,sort_keys=True)
                samples.append(r)
                print(i,k,r['end'],sum(a for a,_ in times)//1000000,flush=True)
        fcntl.flock(lock,fcntl.LOCK_UN)
    obj=dict(order=ORDER,base=b['B'],controls=sha(checks),samples=samples)
    with (out/'run.json').open('x') as f:json.dump(obj,f,sort_keys=True,indent=2)


def summarize(builds,checks,out,dest):
    obj=load(out/'run.json')
    require(obj['controls']==sha(checks),'controls changed')
    for k in 'WS':
        require(check_image(builds[k].parent)==load(checks)[k]['build'],'wrong checks')
    expected=[(i,k) for i,order in enumerate(ORDER) for k in order]
    rows=obj['samples']
    require({''.join(sorted(t)) for t in ORDER}=={'BSW'} and len(set(ORDER))==6
            and [(r['batch'],r['arm']) for r in rows]==expected,'expected six complete balanced blocks')
    require(all(x['end']<=y['start'] and x['cpu']==y['cpu'] for x,y in zip(rows,rows[1:])),'overlap/affinity')
    dest.mkdir(parents=True,exist_ok=True)
    p=dest/'atlas-times.csv'
    ctr={k:normalize(d/'raw.log')[0] for k,d in builds.items()}
    work={k:{tag:[] for tag in WINDOWS} for k in builds}
    with p.open('w') as f:
        w=csv.writer(f,lineterminator='\n');w.writerow(('batch','arm','tick','sdf_ns','plane_ns'))
        for r in rows:
            i,k=r['batch'],r['arm']
            file=out/f'{i}-{k}.log'
            require(sha(file)==r['digest'] and load(file.with_suffix('.json'))==r,'changed logs')
            counts,times=normalize(file)
            require(counts==ctr[k],'unexpected work')
            w.writerows((i,k,t,u,v) for t,(u,v) in enumerate(times,1))
            for tag,window in WINDOWS.items():
                work[k][tag].append(sum(a for a,_ in times[window]))
    h=dest/'atlas-work.csv'
    with h.open('w') as f:
        w=csv.writer(f,lineterminator='\n');w.writerow(('arm','tick','probes','scalar','full'))
        for k,rows in ctr.items():
            w.writerows((k,row[1],*row[8:11]) for row in rows)
    obj.update(times=sha(p),counters=sha(h),ns=work)
    score=obj['score']={}
    for cmp in ('WB','SB','SW'):
        k,b=cmp
        s=score[cmp]={}
        for tag in WINDOWS:
            ref=work[b][tag]
            arm=work[k][tag]
            ratios=[x/y for x,y in zip(arm,ref,strict=True)]
            s[tag]=dict(base=stats(ref),candidate=stats(arm),ratios=ratios,
                        ratio=median(ratios),wins=sum(int(x<1) for x in ratios))
        limit,n=(.98,4) if b=='W' else (.93,5)
        s['passed']=s['crowded']['ratio']<=limit and s['crowded']['wins']>=n and s['full']['ratio']<=1
        print(cmp,s['passed'],{t:(round(s[t]['ratio'],4),s[t]['wins']) for t in WINDOWS})
    obj['lead']='S' if score['SB']['passed'] and score['SW']['passed'] else ('W' if score['WB']['passed'] else None)
    (dest/'atlas-timing.json').write_text(json.dumps(obj,indent=2,sort_keys=True)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('base','warps','samples','checks','output'):p.add_argument(n,type=Path)
    p.add_argument('--run',type=Path)
    p.add_argument('--publish',type=Path)
    a=p.parse_args()
    arms={'B':a.base.resolve(),'W':a.warps.resolve()/'fast','S':a.samples.resolve()/'fast'}
    if a.run:collect(arms,a.checks,a.run.resolve(),a.output)
    if a.publish:summarize(arms,a.checks,a.output,a.publish)
