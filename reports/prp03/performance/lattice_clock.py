#!/usr/bin/env python3
"""Three-arm complete balanced order. Isolated discovery queries, never a World tick."""
import argparse
from collections import Counter
import csv
import fcntl
import json
from pathlib import Path
import resource
from statistics import median
import subprocess as sp
from time import monotonic
from clocks import HERE,read,load,sha,stats,WINDOWS,require
from jobs import utc
from lattice import PINS,digest
from qualification import LOCK

ORDER=('BLR','LRB','RBL','BRL','RLB','LBR')
ARMS={'B':'base','L':'lower','R':'rank'}


def normalize(p):
    rows=[v.split() for v in p.read_text().splitlines() if v.startswith('F ')]
    require(len(rows)==360 and all(int(row[1])==i for i,row in enumerate(rows,1)), 'incomplete replay')
    return [x[:-2] for x in rows],[[int(r[-2]),int(r[-1])] for r in rows]


def run(build,tape,out):
    require(all(digest(tape/(k+'.bin'))==v for k,v in PINS.items()),'wrong tape')
    out.mkdir(parents=True)
    checks={k:load(build/v/'reason.json') for k,v in ARMS.items()}
    samples=[]
    with LOCK.open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        for i,order in enumerate(ORDER):
            for arm in order:
                b=build/ARMS[arm]
                prefix=out/f'{i}-{arm}'
                require(sha(b/'bench')==checks[arm]['binary'] and checks[arm]['tapes']==PINS,'changed build')
                r=dict(arm=arm,batch=i,start=utc())
                t=monotonic()
                u=resource.getrusage(resource.RUSAGE_CHILDREN)
                with prefix.with_suffix('.log').open('x') as f:
                    sp.run([b/'bench',tape,'timed'],stdout=f,check=True)
                v=resource.getrusage(resource.RUSAGE_CHILDREN)
                r.update(end=utc(),wall_s=monotonic()-t,user_s=v.ru_utime-u.ru_utime,sys_s=v.ru_stime-u.ru_stime)
                logged,ns=normalize(prefix.with_suffix('.log'))
                require(logged==normalize(b/'raw.log')[0] and sha(b/'bench')==checks[arm]['binary'],
                        'changed queries, path, or work')
                r['digest']=sha(prefix.with_suffix('.log'))
                prefix.with_suffix('.json').write_text(json.dumps(r,sort_keys=True)+'\n')
                print(i,arm,r['end'],sum(a for a,_ in ns)//1000000,flush=True)
                samples.append(r)
        fcntl.flock(lock,fcntl.LOCK_UN)
    data=dict(order=ORDER,builds=checks,samples=samples)
    with (out/'run.json').open('x') as f:
        json.dump(data,f,sort_keys=True,indent=2)


def analyze(build,out,publish):
    obj=load(out/'run.json')
    ordered=[(i,k) for i,order in enumerate(ORDER) for k in order]
    require([(s['batch'],s['arm']) for s in obj['samples']]==ordered and
            set(ORDER)=={'BLR','BRL','LBR','LRB','RBL','RLB'},'imbalanced or missing runs')
    require(all(a['end']<=b['start'] for a,b in zip(obj['samples'],obj['samples'][1:])), 'concurrent')
    publish.mkdir(parents=True,exist_ok=True)
    path=publish/'lattice-times.csv'
    stats_by_arm={k:{tag:[] for tag in WINDOWS} for k in ARMS}
    with path.open('w') as stream:
        w=csv.writer(stream,lineterminator='\n')
        w.writerow(['batch','arm','tick','sdf_ns','plane_ns'])
        for r in obj['samples']:
            i,k=r['batch'],r['arm']
            logfile=out/f'{i}-{k}.log'
            require(sha(logfile)==r['digest'],'corrupt timing file')
            counts,ns=normalize(logfile)
            require(counts==normalize(build/ARMS[k]/'raw.log')[0],'work changed')
            w.writerows((i,k,t,a,b) for t,(a,b) in enumerate(ns,1))
            for tag,window in WINDOWS.items():
                stats_by_arm[k][tag].append(sum(a for a,_ in ns[window]))
    obj.update(work=stats_by_arm,times=sha(path))
    obj['screen']={}
    for k in ('L','R'):
        record={}
        for tag in WINDOWS:
            arm=stats_by_arm[k][tag]
            ref=stats_by_arm['B'][tag]
            paired=[a/b for a,b in zip(arm,ref,strict=True)]
            record[tag]=dict(ref_ms=stats(ref),arm_ms=stats(arm),ratio=median(paired),
                             wins=sum(p<1 for p in paired),ratios=paired)
        record['passed']=(record['crowded']['ratio']<=.93 and record['crowded']['wins']>=5
                          and record['full']['ratio']<=1.)
        obj['screen'][k]=record
    (publish/'lattice-timing.json').write_text(json.dumps(obj,indent=2,sort_keys=True)+'\n')
    print(json.dumps(obj['screen'],sort_keys=True))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('build',type=Path)
    p.add_argument('out',type=Path)
    p.add_argument('--run',type=Path,metavar='TAPE')
    p.add_argument('--publish',type=Path)
    a=p.parse_args()
    if a.run:run(a.build.resolve(),a.run.resolve(),a.out)
    if a.publish:analyze(a.build,a.out,a.publish)
