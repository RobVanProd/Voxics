#!/usr/bin/env python3
"""Verify detached receiver alternatives against A2 ordered output; no live gate."""
from receiver import *
from observe import tape_check,PINS,digest
from clocks import read,HERE,WINDOWS
import time,resource,os
from pathlib import Path


def obj(d):
    return A2/'collision.o' if d.name=='A' else d/'collision.o'


def image(d):
    v=load(d/'build.json')
    require(sha(d/'bench')==v['image'] and sha(obj(d))==v['object'] and
            sha(d/'compiled.hpp')==v['header'] and sha(d/'collision.cpp')==v['source'] and
            (d.name=='A' or sha(d/'measured')==v['trace']),'changed build')
    src,cache=source(d.name)
    require((d/'collision.cpp').read_text()==src and (d/'compiled.hpp').read_text()==cache,'recipe changed')
    return v


def run(d,tape,name,raw):
    path=d/(name+'-'+raw+'.log')
    start=utc();u=resource.getrusage(resource.RUSAGE_CHILDREN)
    with path.open('x') as f:
        x=sp.run([d/name,tape,raw],cwd=d,check=True,text=True,stdout=f,stderr=sp.PIPE)
    v=resource.getrusage(resource.RUSAGE_CHILDREN)
    data=dict(binary=sha(d/name),log=sha(path),start=start,end=utc(),
              cpu=v.ru_stime-u.ru_stime+v.ru_utime-u.ru_utime)
    rows=normalize(path)[0]
    if name=='measured':
        keys='tests hits virtuals finals packed accepted declines cells maps shape_memory summed_scratch'.split()
        line=x.stderr.split()
        require(line[0]=='counts','no counters')
        counts=dict(zip(keys,map(int,line[1:]),strict=True))
        require(0<counts['hits']<=counts['tests'] and counts['maps']==216 and counts['cells'] and
                (d.name=='B' or counts['virtuals']>0) and
                (d.name!='D' or counts['packed']==counts['finals']==counts['accepted']+counts['declines']),
                'trace coverage')
        data['counters']=counts
    else:require(not x.stderr,'unexpected diagnostics')
    print(d.name,name,raw,data['end'],data.get('counters',''),flush=True)
    return data,rows


def proof(d,tape):
    colors=['bench']+(['measured'] if d.name!='A' else [])
    result=dict(build=image(d),runs={})
    rows=[]
    for key in colors:
        mode='raw' if key=='bench' else 'timed'
        v,table=run(d,tape,key,mode)
        require(not rows or rows==table,'probe side effect')
        rows=table
        result['runs'][key]=v
    if d.name=='D':
        v,table=run(d,tape,'bench','timed')
        require(rows==table,'packing changed work')
        result['runs']['no_raw']=v
    reference=read(HERE/'a2-G-work.csv')
    require(all(t[1]==y['tick'] and t[2]==y['narrowphase_sdf_pair_calls'] and
                t[3]==y['narrowphase_plane_pair_calls'] and
                int(t[8])==int(t[9])+int(t[10]) and
                (d.name=='D' or t[8]==y['sdf_queries']) for t,y in zip(rows,reference,strict=True)),
            'task coverage or costs')
    require(sum(int(t[4]) for t in rows)==6157251,'raw count')
    if d.name!='A':
        seen=normalize(d.parent/'A/bench-raw.log')[0]
        for t,y in zip(rows,seen,strict=True):
            require(t[:8]==y[:8] and (t==y if d.name!='D' else t[9]==y[9] and t[11:]==y[11:]),
                    'new counters beyond final probes')
    counts={k:{q:sum(int(x[n]) for x in rows[s]) for n,q in
                       [(4,'sdf_raw'),(6,'kept'),(8,'all_probes'),(9,'scalar'),(10,'full'),(11,'patches')]}
            for k,s in WINDOWS.items()}
    result.update(counts=counts,tapes=PINS)
    (d/'proof.json').write_text(json.dumps(result,sort_keys=True,indent=2)+'\n')


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('root','tape'):p.add_argument(n,type=Path)
    p.add_argument('arms',nargs='+',choices=ARMS)
    a=p.parse_args()
    with LOCK.open('a') as f:
        fcntl.flock(f,fcntl.LOCK_SH)
        checked();tape_check(a.tape.resolve())
        for k in a.arms:
            fcntl.flock(f,fcntl.LOCK_SH)
            proof(a.root.resolve()/k,a.tape.resolve())
            fcntl.flock(f,fcntl.LOCK_UN)


if __name__=='__main__':main()
