#!/usr/bin/env python3
"""A2 untimed controls: match all R9 physical observations, charge exact storage and audit work."""
import argparse
import fcntl
import json
from pathlib import Path
from clocks import HERE,read,sha,require,git,load
from qualification import LOCK,CONTROLS
from atlas_qualification import ORDER,extra,primary
from physical_checks import check
import contact_audit as audit

TREE='51679c28d58a2300fbcbde48661d1535c8733b4c'
DELTA=216*(32768+24)
PROBES=('sdf_queries','scalar_field_probes','full_field_probes')


def expect_primary():
    ref=read(HERE/'baseline-R9-work.csv')
    for r,v in zip(ref,[x for x in read(HERE/'atlas-work.csv') if x['arm']=='S'],strict=True):
        require(r['tick']==v['tick'],'probe ordering')
        r.update(memory_bytes=str(int(r['memory_bytes'])+DELTA),sdf_queries=v['probes'],
                 scalar_field_probes=v['scalar'],full_field_probes=v['full'])
    return ref


def adjust(now,before,rows,ref):
    """Only charge the frozen additional shape storage and permit independently checked probe counts."""
    require(now['research_stencil_atlas']['enabled'] and len(ref)==len(rows)==360,'missing policy or rows')
    before['peak_engine_memory_bytes']+=DELTA
    for x,y in zip(rows,ref,strict=True):
        y['memory_bytes']=str(int(y['memory_bytes'])+DELTA)
        require(int(x[PROBES[0]])==int(x[PROBES[1]])+int(x[PROBES[2]])
                and all(int(x[k])>=0 for k in PROBES),'probe count failed')
        for k in PROBES:
            y[k]=x[k]
    for k in PROBES[1:]:
        require(sum(int(r[k]) for r in rows)==now['performance_work'][k],'aggregate work '+k)


def physical(folder,hist,path):
    jobs=[('matrix',j) for i in range(len(ORDER)) for j in primary(i) if j.arm=='G']+extra()
    records=[]
    for section,j in jobs:
        row=check(folder,hist,section,j)
        a=load(folder/(j.name+'.json'))
        old=load(hist/('r9-'+section)/(row['before']+'.json'))
        row['probes']={name:[run['performance_work'][k] for k in PROBES[1:]]
                       for name,run in [('R',old),('G',a)]}
        row['net_storage']=a['peak_engine_memory_bytes']-old['peak_engine_memory_bytes']
        records.append(row)
    require(len(records)==38 and len({r['binary'] for r in records})==1 and
            {r['net_storage'] for r in records}=={DELTA},'missing or mixed candidates')
    result=dict(scope='Physical checks only. Probe counts [scalar, full] are work, not physical outcomes.',
                exact_physical_runs=len(jobs),exact_physical_rows=len(jobs)*360,
                peak_files=len(jobs)*2,hash_negatives=len(jobs)*4,
                reference_counts=CONTROLS['transfer']['counts'],runs=records)
    path.write_text(json.dumps(result,sort_keys=True,indent=2)+'\n')


def ordered(root,old,d,path):
    r=load(HERE/'a1-ordered.json')
    reference=r['runs'][0]
    require(reference['arm']=='R' and reference['workers']==1 and
            sha(old/'R/1/0.bin')==reference['stream0']==reference['stream1'],'wrong R9 bytes')
    require(git(root,'rev-parse','HEAD^{tree}')==TREE,'candidate tree changed')
    d.mkdir(parents=True)
    (d/'R').symlink_to(old/'R',target_is_directory=True)
    audit.build(root,d/'G','G')
    build=load(d/'G/build.json')
    prep=load(HERE/'atlas-ready.json')['build']['object_sha256']
    require(all(prep['build/stencil-atlas/'+name]==h for name,h in build['objects'].items()),
            'wrong observer library')
    slots=[]
    for n in (1,2,4,8):
        audit.run(d,'G',n)
        slots.append(load(d/'G'/str(n)/'receipt.json'))
    require(all(s['stream0']==s['stream1']==reference['stream0'] and s['counts']==reference['counts']
                and s['bytes']==reference['bytes'] and s['exact_state']==s['replay']==360 for s in slots),
            'ordered contact result')
    path.write_text(json.dumps(dict(build=build,reference=reference,runs=slots),indent=2,sort_keys=True)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('path',type=Path)
    g=p.add_mutually_exclusive_group(required=True)
    g.add_argument('--physical',nargs=2,metavar=('A2_RAW','HIST'),type=Path)
    g.add_argument('--ordered',nargs=3,metavar=('ROOT','A1_CONTACT','A2_CONTACT'),type=Path)
    a=p.parse_args()
    with LOCK.open('a') as f:
        fcntl.flock(f,fcntl.LOCK_SH)
        if a.physical:
            physical(*[p.resolve() for p in a.physical],a.path)
        else:
            ordered(*[p.resolve() for p in a.ordered],a.path)
