#!/usr/bin/env python3
"""Report all fresh primary clocks including misses, tails and sustained excess. No filters."""
import argparse
from statistics import median
from pathlib import Path
import json
from clocks import HERE, STAGES, WINDOWS, stats, ns, read, load, verify, require, sha
from qualification import ORDER, compare


def distribution(values):
    return dict(low=min(values),high=max(values),median=median(values))


def summary(archive,prefix='a1',order=ORDER,comparator=compare):
    runs=verify(archive,prefix)
    rec=load(archive/(prefix+'-receipt.json'))
    ordered=rec['runs']
    clocks=read(archive/rec['clocks'])
    require(''.join(r['tag'] for r in ordered)==''.join(order) and
            all(prev['end_utc']<=now['start_utc'] for prev,now in zip(ordered,ordered[1:])),
            'wrong order, incomplete or concurrent')
    obj=comparator(runs)
    obj.update(scope='Whole 216-body physics only, eight workers. Pooled nearest-rank tails; '
                     'paired ratios and per-process quantities are separate.',
               order=order,receipt=sha(archive/(prefix+'-receipt.json')),arms={})
    for arm in sorted(set(''.join(order))):
        idx=[i for i,v in enumerate(ordered) if v['tag']==arm]
        require(len(idx)==len(order),'missing run')
        group=[ordered[i] for i in idx]
        times=[clocks[i*360:i*360+360] for i in idx]
        per=[runs[i] for i in idx]
        result=obj['arms'][arm]=dict(
              wall_s=sum(r['wall_s'] for r in group),user_s=sum(r['user_s'] for r in group),
              sys_s=sum(r['sys_s'] for r in group),peak_rss=distribution([r['peak_process_rss_bytes'] for r in group]),
              peak_engine=distribution([r['engine']['peak_engine_memory_bytes'] for r in group]),
              peak_caller_debt_ms=distribution([s['caller_debt']['peak_ms'] for s in per]))
        if all('setup_ms' in r['engine'] for r in group):
            result['setup_ms']=distribution([r['engine']['setup_ms'] for r in group])
        for tag,window in WINDOWS.items():
            pool=[r for run in times for r in run[window]]
            s=result[tag]={'observations':len(pool)}
            for k in STAGES:
                q=s[k]=stats([ns(r,k) for r in pool])
                q['process_means']=distribution([r[tag][k]['mean'] for r in per])
                q['process_p95']=distribution([r[tag][k]['p95'] for r in per])
                q['process_p99']=distribution([r[tag][k]['p99'] for r in per])
                if k in ('physics_ms','step_return_ms'):
                    misses=[r[tag][k]['at_or_above'] for r in per]
                    q['total_misses']=sum(misses)
                    q['misses']=distribution(misses)
                    q['streak']=distribution([r[tag][k]['longest_miss_streak'] for r in per])
                    q['excess_ms']=distribution([r[tag][k]['excess_ms'] for r in per])
                    q['always_late']=sum(all(ns(v,k)>=4500000 for v in tick)
                                         for tick in zip(*(v[window] for v in times),strict=True))
        result['tick34_rows']=[{k:ns(r[33],k)/1e6 for k in STAGES} for r in times]
    return obj


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive',type=Path,default=HERE,nargs='?')
    a=p.parse_args()
    print(json.dumps(summary(a.archive),indent=2,sort_keys=True))
