#!/usr/bin/env python3
"""Check immutable R9 references beside A1 fresh process output. Controls are not timings."""
import argparse
from pathlib import Path
import json
from clocks import CHECK, CLOCKS, read, load, require, sha, receipt
from qualification import controls, primary, validate, check_rows, MATRIX, CONTROLS, EXT, digest
from fixed_checks import canonical

SAME=[k for k in CHECK if k not in ('pass','timing_pass','reset_ms')]


def expected(section,case):
    if section=='matrix':
        return next(e for e in MATRIX['runs'] if e['id']==case.name)['bundle_sha256']
    if section=='awake':
        return CONTROLS['awake']['details']['F']['bundle']
    if section=='transfer':
        return CONTROLS['transfer']['receipts'][case.name]['bundle']
    raise ValueError(section)


def nonclock(rows):
    return [{k:v for k,v in r.items() if k not in CLOCKS} for r in rows]


def check(folder,history,section,job):
    identity,r,rows=receipt(folder,job,validate)
    signature=check_rows(job,rows)
    c=job.case
    if c.series=='pair' and c.n==8:
        c=c._replace(index=0)
    old=history/('r9-'+section)
    files=load(old/(c.name+'.cost.json'))['files']
    require(digest(files)==expected(section,c) and set(files)==set(EXT) and
            all(sha(old/(c.name+k))==v for k,v in files.items()),'historic bundle '+c.name)
    ref=read(old/(c.name+'.csv'))
    before=load(old/(c.name+'.json'))
    now=load(folder/(job.name+'.json'))
    if job.arm=='G':
        from atlas_controls import adjust
        adjust(now,before,rows,ref)
    require(signature==digest(canonical(ref)) and nonclock(rows)==nonclock(ref)
            and all(r['files'][k]==files[k] for k in ('-peak-sat.json','-peak-floor.json'))
            and all(before[k]==now[k] for k in SAME)
            and before['research_fixed_work']==now['research_fixed_work'],
            'work, measurement, memory or peak geometry changed '+job.name)
    for tick in (0,34,300,360):
        states=[int(now['initial_state_hash'])]+[int(v['state_hash']) for v in rows]
        original=digest(states)
        states[tick]^=1<<(tick%64)
        require(digest(states)!=original,'undetected negative')
    return dict(label=job.name,seed=c.seed,binary=identity['binary_sha256'],before=c.name,reference=digest(files),
                files=r['files'],canonical=signature,nonclock_sha256=digest(nonclock(rows)),
                reset_replay=now['replay_compared_ticks'],sleep300=now['sleeping_at_300'],sleep360=now['final_sleeping'],
                peak_sat_m=now['max_independent_voxel_overlap_m'],peak_floor_m=now['max_floor_penetration_m'],
                sleep=now['sleeping_pass'],penetration=now['penetration_pass'],work=now['research_fixed_work'],
                peak_engine=now['peak_engine_memory_bytes'],peak_rss=now.get('peak_process_rss_bytes'),
                start=r['start_utc'],end=r['end_utc'],exit=r['exit_code'],user_s=r['user_s'],sys_s=r['sys_s'])


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('history',type=Path,help='PRP-02 build directory with r9-matrix, r9-awake and r9-transfer')
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args()
    jobs=[('matrix',j) for i in range(8) for j in primary(i) if j.arm=='F']+list(controls())
    records=[check(a.folder,a.history,s,j) for s,j in jobs]
    require(len(records)==34 and len({r['binary'] for r in records})==1,'missing or mixed candidates')
    out=dict(scope='Additional controls: shared CPU lock; no timing inference. Primary timings are paired separately.',
             exact_runs=len(jobs),exact_rows=len(jobs)*360,peak_files=len(jobs)*2,hash_negatives=len(jobs)*4,
             reference_counts=CONTROLS['transfer']['counts'],runs=records)
    a.output.write_text(json.dumps(out,indent=2,sort_keys=True)+'\n')


if __name__=='__main__':
    main()
