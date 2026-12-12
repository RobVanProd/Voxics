#!/usr/bin/env python3
"""Offline receipt consistency check. Does not replace replay of the pinned worlds and byte streams."""
import json
from clocks import HERE,load,require,sha
from atlas_charge import report
from atlas_controls import TREE,DELTA
from atlas_evidence import check
from atlas_qualification import extra
from atlas_rounding import NEW,OLD,VALUE


def verify():
    def get(name):
        return load(HERE/('a2-'+name+'.json'))
    evidence=check(HERE)
    evidence["order"]=list(evidence["order"])
    require(evidence==get('evidence') and report(HERE)==get('charge'),'changed native or probe results')
    require(evidence['checks']==dict(collision=True,solver=True,tick34=True,sustained=True,
                                     strict_clocks=False),'A2 result changed')
    primary=get('receipt')
    checks=get('physical')
    run=checks['runs']
    measured=[r for r in primary['runs'] if r['tag']=='G']
    require(len(measured)==12 and len(run)==38 and
            all(x['files']==y['files'] and x['label']==y['label'] for x,y in zip(run,measured))
            and [r['label'] for r in run[12:]]==[j.name for _,j in extra()],'control set changed')
    require(all(r['net_storage']==DELTA and r['reset_replay']==360 and
                r['binary']==primary['inputs']['G']['binary_sha256'] for r in run) and
            (checks['exact_physical_rows'],checks['peak_files'],checks['hash_negatives'])==(13680,76,152),
            'coverage')
    def select(s):
        return [r for r in run if '-'+s+'-' in r['label']]
    h=select('pair-h')
    require(len(h)==15 and len({r['canonical'] for r in h})==1 and
            all(r['penetration'] and r['sleep'] and r['sleep300']==r['sleep360']==216 for r in h),
            'required layout')
    require(len(select('stock-s'))==4 and all(r['sleep300']==210 and
            not r['penetration'] for r in select('stock-s')) and
            [(r['sleep300'],r['sleep360']) for r in select('awake')]==[(0,0)],'stock or awake')
    transfers=select('transfer-h-8')
    failures=[i for i,r in enumerate(transfers) if not (r['sleep'] and r['penetration'])]
    require(len(transfers)==8 and failures==[1,4,7] and
            transfers[1]['canonical']==select('transfer-h-4')[0]['canonical'],'held layouts')
    ordered=get('ordered')
    ref=ordered['reference']
    require(ref==load(HERE/'a1-ordered.json')['runs'][0] and ref['counts']==[63861,245488,231400,1440]
            and [x['workers'] for x in ordered['runs']]==[1,2,4,8] and
            all(x['stream0']==x['stream1']==ref['stream0'] and x['bytes']==ref['bytes'] and
                x['counts']==ref['counts'] and x['replay']==x['exact_state']==360 for x in ordered['runs']),
            'ordered contacts')
    a=get('asan')
    target=next(r for r in h if r['label']==a['exact_release'])
    require(a['policy']=='stencil-atlas' and len(set(a['test_names']))==12 and a['compared']==a['replay']==360
            and a['reset'] and not a['leak_sanitizer'] and a['exit']==1
            and a['nonclock_sha256']==target['nonclock_sha256'] and
            all(a['files']['checked'+s]==target['files'][s] for s in ('-peak-floor.json','-peak-sat.json')),
            'sanitizers')
    r=get('rounding')
    require(r['initial']['passed']==54 and r['old']==OLD and r['new']==NEW and
            r['trials']['original']['status']==-6 and r['trials']['rounding_aware']['status']==0 and
            all(t['messages']==[VALUE] for t in r['trials'].values()),'diagnostic discrepancy')
    receipts=get('regression')
    require(all(r['tree']==TREE for r in receipts.values()),'regression source')
    older=load(HERE/'a1-regression.json')
    current={k:v['result'] for k,v in receipts.items()}
    old={k:v['result'] for k,v in older.items()}
    require(all(current[k]==old[k] for k in ('repeated','reduced')),'repeat or reduced traces')
    require(all(current['pairs'][k]==v for k,v in old['pairs'].items() if k!='executable'),
            'pair output changed')
    require(all(current['columns'][name][k]==v for name,t in old['columns'].items()
                for k,v in t.items() if k not in ('binary_sha256','source','tick_csv_sha256')),
            'column result changed')
    tests=current['suites']['forced_ticks']
    require(tests==old['suites']['forced_ticks'] and
            int(r['trials']['rounding_aware']['counts'].split()[0])==tests['gate2_support_cascade']['ticks'],
            'forced coverage changed')
    return dict(tree=TREE,strict_gate='FAIL',reason='timing',engineering_screens='4/4',
                exact_rows=len(run)*360,streams=2*len(ordered['runs']),ordered_bytes=ref['bytes'],
                repeat_steps=2*current['repeated']['ticks']*current['repeated']['per_mode'],
                reduced_traces=len(current['reduced']['traces']),forced_traces=len(tests),
                forced_steps=sum(t['ticks'] for t in tests.values()),transfer_failures=failures,
                raw_dynamic=current['pairs']['sdf_raw'],sanitizer_tests=len(a['test_names']),
                primary_end=evidence['end'],controls_end=max(v['end'] for v in receipts.values()),
                untimed_child_cpu_s={k:round(sum(x['user_s']+x['sys_s'] for x in group),4)
                                     for k,group in [('gate',run[12:]),('ordered',ordered['runs'])]},
                fingerprints={f.name:sha(f) for f in sorted(HERE.glob('a2-*.json')) if f.name!='a2-verdict.json'})


if __name__=='__main__':
    print(json.dumps(verify(),indent=2,sort_keys=True))
