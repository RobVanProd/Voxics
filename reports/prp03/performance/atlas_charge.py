#!/usr/bin/env python3
"""An optimistic fixed-job cost screen using intrusive A2 worker-CPU measurements only."""
from pathlib import Path
from statistics import median
import argparse
import json
from clocks import HERE,WINDOWS,read,load,sha,require,stats
from atlas_controls import expect_primary

LIMIT=4_500_000


def summarize(rows):
    """All delay outside these callbacks is free in this hypothetical screen.

    Eight workers, indivisible jobs per stage/substep, no launch or join cost.
    A second screen removes the barriers and permits arbitrary subdivisions.
    No constancy of CPU cost for a different implementation is assumed.
    """
    keys=('C_cpuwork','V_cpuwork','F_cpu','P_cpu','I_cpu','L_cpu','S_cpu',
          'C_cpulower','V_cpulower','C_maxcpu','V_maxcpu','C_maxgap','V_maxgap',
          'C_maxover','V_maxover','C_work','V_work','C_lower','V_lower',
          'C_other','V_other','C_skew','V_skew','caller','inner','broad','narrow',
          'solver','collision','response','positions','advance','merge','split_narrow',
          'split_velocity','finalize')
    def assess(fn):
        vals=[fn(r) for r in rows]
        return dict(**stats(vals),over=sum(v>=LIMIT for v in vals),n=len(vals))
    out={k:assess(lambda r:r[k]) for k in keys}
    out['cpu_job_floor']=assess(lambda r:r['C_cpulower']+r['V_cpulower'])
    out['wall_job_floor']=assess(lambda r:r['C_lower']+r['V_lower'])
    out['cpu_no_barriers']=assess(lambda r:(r['C_cpuwork']+r['V_cpuwork']+7)//8)
    # Sensitivity only. Discount an entire microsecond of callback CPU per job
    # for clock instrumentation, ignoring every other cost. Apply before
    # division and after allowing arbitrary subdivisions.
    def discounted(r):
        return max(0,r['C_cpuwork']+r['V_cpuwork']-1000*(r['C_n']+r['V_n']))
    out['cpu_no_barriers_discounted']=assess(lambda r:(discounted(r)+7)//8)
    # How much of just the dynamic field pair callbacks would this idealized
    # schedule have to avoid? Grant free savings of a fraction of the *original*
    # instrumented F charge in addition to the full timer credit.
    out['field_fraction_screen']={
        'over_after_removing_percent':{
            str(pct):sum(100*discounted(r)-pct*r['F_cpu']>=800*LIMIT for r in rows)
            for pct in (0,20,40,50,60,80,100)},
        'field_share_of_collision':sum(r['F_cpu'] for r in rows)/sum(r['C_cpuwork'] for r in rows),
        'field_share_of_callbacks':sum(r['F_cpu'] for r in rows)/
                                   sum(r['C_cpuwork']+r['V_cpuwork'] for r in rows)}
    # Only evaluate the required fraction where the target can be expressed
    # as a fraction of a nonempty field callback group.
    needs=[max(0,discounted(r)-8*LIMIT)/r['F_cpu'] for r in rows if r['F_cpu']]
    require(all(r['F_cpu'] or discounted(r)<8*LIMIT for r in rows),'no available field work')
    out['field_fraction_screen']['n_active']=len(needs)
    out['field_fraction_screen']['median_active']=median(needs)
    out['field_fraction_screen']['maximum_active']=max(needs)
    return out


def report(folder):
    meta=load(folder/'a2-jobs.json')
    require(all(sha(folder/f)==h for f,h in meta['archive'].items()),'counter archive changed')
    receipts=meta['receipts']
    require(len(receipts)==4 and len({r['binary'] for r in receipts})==1 and
            all(r['charged'] and r['policy']=='stencil-atlas' and
                r['exact_work_and_state']==r['exact_reset_and_replay']==360 for r in receipts),'not A2')
    groups=read(folder/'a2-job-totals.csv')
    rows=[{k:int(v) for k,v in r.items()} for r in groups]
    root=expect_primary()
    require(len(rows)==4*360,'tick count')
    for i,x in enumerate(rows):
        y=root[i%360]
        require((x['tick'],x['sample'])==(i%360+1,i//360) and
                x['C_n']==int(y['narrowphase_pair_calls']) and x['rows']==int(y['total_contact_rows'])
                and x['solves']==int(y['block_linearizations']) and x['queries']==int(y['sdf_queries']),
                'changed work or order')
        for k,kinds in (('C','FP'),('V','ILS')):
            require(x[k+'_cpuwork']==sum(x[c+'_cpu'] for c in kinds) and
                    x[k+'_cpulower']>=x[k+'_maxcpu'] and x[k+'_cpulower']*8>=x[k+'_cpuwork'] and
                    x[k+'_cpulower']<=x[k+'_cpuwork'] and
                    bool(x[k+'_cpuwork'])==bool(x[k+'_n']),'callback or floor mismatch')
    critical=read(folder/'a2-critical-jobs.csv')
    matched=[]
    for r in rows:
        if r['tick'] not in (34,83):continue
        cb=[job for job in critical if int(job['tick'])==r['tick'] and int(job['sample'])==r['sample']]
        for k in 'CV':
            jobs=[job for job in cb if job['batch']==k]
            def bound(sub):
                costs=[int(job['cpu']) for job in jobs if int(job['sub'])==sub]
                return max(max(costs,default=0),(sum(costs)+7)//8)
            require(r[k+'_n']==len(jobs) and r[k+'_cpuwork']==sum(int(job['cpu']) for job in jobs)
                    and r[k+'_cpulower']==sum(map(bound,range(4))),'raw worker charge mismatch')
        impacts=[job for job in cb if job['kind']=='I']
        expected=[(2,20,59),(3,20,85)] if r['tick']==34 else []
        require([(int(job['sub']),int(job['rows']),int(job['work'])) for job in impacts]==expected,
                'impact or substep changed')
        for job in impacts:
            peers=[j for j in cb if j['batch']=='V' and j['sub']==job['sub']]
            require(all(max(peers,key=lambda j:int(j[key]))==job for key in ('cpu','end')),
                    'turnover no longer both last and most expensive')
        matched.append(dict(sample=r['sample'],tick=r['tick'],impact_jobs=r['I_jobs'],
                            load_jobs=r['L_jobs'],solver_ms=r['solver']/1e6,
                            caller_ms=r['caller']/1e6,
                            largest_thread_gaps_ms={k:r[k+'_maxgap']/1e6 for k in 'CV'}))
    result={}
    for key,w in dict(**WINDOWS,tick83=slice(82,83)).items():
        trials=[rows[i*360:(i+1)*360][w] for i in range(4)]
        vals=[r for seq in trials for r in seq]
        detail=summarize(vals)
        detail['ordered_trials']=[{k:v for k,v in summarize(seq).items()
                           if k in ('C_cpulower','V_cpulower','cpu_job_floor','cpu_no_barriers_discounted')}
                           for seq in trials]
        result[key]=detail
    return dict(scope='Diagnostic only. Clock reads charged; no extrapolation to uninstrumented or other hardware.',
                tick_counts=matched,by_window=result,raw_receipt=sha(folder/'a2-jobs.json'),
                user_system_s=sum(x['user_s']+x['sys_s'] for x in receipts),
                first=receipts[0]['start'],last=receipts[-1]['end'])


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path,nargs='?',default=HERE)
    a=p.parse_args()
    print(json.dumps(report(a.folder),indent=2,sort_keys=True))
