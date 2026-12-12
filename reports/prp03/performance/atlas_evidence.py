#!/usr/bin/env python3
"""Cross-check A2 against frozen source inputs and expose maxima, debt, work, position and order."""
from pathlib import Path
from statistics import median
import argparse
import json
from clocks import HERE,WINDOWS,STAGES,read,load,sha,ns,require,verify
from atlas_qualification import ORDER,LEADS,compare
from paired_clocks import summary
from atlas_controls import TREE,expect_primary

TREES=dict(R='a2ec60998a00a6e177e6056c147eb70107961ffb',
           F='d38864206e1a728013e72bac5913cc26e2ef4aae',G=TREE)
LABELS={'tick34':('solver_ms','narrowphase_ms','step_return_ms'),
        'crowded':('narrowphase_ms','step_return_ms','excess_ms'),
        'full':('step_return_ms','maximum','p99','misses','excess_ms')}
WORK=('narrowphase_pair_calls','narrowphase_sdf_pair_calls','narrowphase_plane_pair_calls',
      'sdf_queries','scalar_field_probes','full_field_probes','optimized_patches',
      'patch_search_limit_hits','projection_probes','projection_face_tests','raw_contacts','contacts',
      'block_linearizations','block_impact_trials','block_load_trials')
def check(root):
    scores=summary(root,'a2',ORDER,compare)
    require(json.loads(json.dumps(scores))==load(root/'a2-summary.json'),'published scores differ')
    meta=load(root/'a2-receipt.json')
    earlier=load(HERE/'a1-receipt.json')['inputs']
    expected={'R':earlier['R'],'F':earlier['F'],'G':load(HERE/'atlas-ready.json')['build']}
    trials=verify(root,'a2')
    raw=read(root/'a2-time.csv')
    sorted_trials={}
    for a in 'RFG':
        s=meta['inputs'][a]
        require(all(s[k]==v for k,v in expected[a].items()),'changed inputs '+a)
        require(all(s[k]==earlier['R'][k] for k in ('platform','cpu_affinity','cpu','compiler')),'host')
        ordered=[x for x in meta['runs'] if x['tag']==a]
        require(all(x['source_tree']==TREES[a] and x['files']['.csv'] and x['exit_code']==int(not x['engine']['pass'])
                    and all(x[k] for k in ('engine_source_unchanged_during_run','objects_unchanged_during_run',
                                            'binary_unchanged_during_run','reported_policy_matches'))
                    for x in ordered),'arm '+a)
        sorted_trials[a]=[t for t in trials if t['tag']==a]
    data=dict(start=meta['runs'][0]['start_utc'],end=meta['runs'][-1]['end_utc'],trees=TREES,
              user_system_s=sum(x['user_s']+x['sys_s'] for x in meta['runs']),order=ORDER,
              candidates={},paired={},checks={k:scores[k] for k in ('solver','tick34','collision','sustained','strict_clocks')})
    expected_primary=expect_primary()
    for a in 'RFG':
        work=read(HERE/'baseline-R9-work.csv') if a!='G' else expected_primary
        urls={x['work'] for x in meta['runs'] if x['tag']==a}
        require(len(urls)==1 and read(root/next(iter(urls)))==work,'work columns changed '+a)
        v=data['candidates'][a]={}
        clocks=[raw[360*i:360*i+360] for i,r in enumerate(meta['runs']) if r['tag']==a]
        for region,w in WINDOWS.items():
            rows=[t[w] for t in clocks]
            total=lambda r,k:sum(ns(z,k) for z in r)/1e6
            q=v[region]=dict(work={k:sum(int(r[k]) for r in work[w]) for k in WORK})
            combined=[ns(t,'broadphase_ms')+ns(t,'narrowphase_ms') for rr in rows for t in rr]
            from clocks import stats
            q['broad_narrow_ms']=stats(combined)
            q['pair_sum_ms_per_tick']=median(total(rr,'narrowphase_pair_elapsed_ms')/len(rr) for rr in rows)
            q['all_late_inner_and_caller']=sum(all(min(ns(x,k) for k in ('physics_ms','step_return_ms'))>=4500000
                                                          for x in tick) for tick in zip(*rows,strict=True))
            # Sensitivity check only: clock residuals under a fixed, additive decomposition.
            pinned=[(ns(x,'step_return_ms'),ns(x,'solver_ms'),ns(x,'narrowphase_ms')) for rr in rows for x in rr]
            q['counterfactual_misses']=dict(n=len(pinned),
                   no_solver=sum(t-s>=4500000 for t,s,c in pinned),no_narrow=sum(t-c>=4500000 for t,s,c in pinned),
                   half_both=sum(2*t-s-c>=9000000 for t,s,c in pinned))
            for k in ('solver_ms','narrowphase_ms','physics_ms','step_return_ms'):
                peak=max((ns(x,k),i,int(x['tick'])) for i,row in enumerate(rows) for x in row)
                q[k]=dict(ms=peak[0]/1e6,block=peak[1],tick=peak[2])
    for lead in LEADS:
        a,b=lead
        d=data['paired'][lead]={}
        for region,metrics in LABELS.items():
            for field in metrics:
                def values(tag):
                    for t in sorted_trials[tag]:
                        q=t[region]
                        if field in STAGES:
                            yield q[field]['mean']
                        else:
                            yield q['step_return_ms']['at_or_above' if field=='misses' else field]
                pairs=list(zip(values(a),values(b),strict=True))
                def report(idx):
                    x=[pairs[i] for i in idx]
                    ratios=[v/u for v,u in x]
                    return dict(ratio=median(ratios),difference=median(v-u for v,u in x),wins=sum(v<u for v,u in x),
                                count=len(x))
                alt=d[region+'_'+field]=dict(all=report(range(12)),first=report(range(6)),second=report(range(6,12)),
                       candidate_before=report([i for i,s in enumerate(ORDER) if s.index(a)<s.index(b)]),
                       candidate_after=report([i for i,s in enumerate(ORDER) if s.index(a)>s.index(b)]))
                if field in STAGES or region=='crowded' and field=='excess_ms':
                    ref=scores['table'][lead][region+'_'+('excess' if field=='excess_ms' else field)]
                    require(all(alt['all'][k]==ref[k] for k in ('wins','ratio')),'pairing verification')
    return data


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path,nargs='?',default=HERE)
    a=p.parse_args()
    print(json.dumps(check(a.root),indent=2,sort_keys=True))
