#!/usr/bin/env python3
"""A2: two complete three-arm permutations, original policies and clean live clocks."""
from pathlib import Path
import argparse,fcntl,json
from statistics import median
from clocks import HERE,WINDOWS,STAGES,read,load,require,pack,verify
from qualification import Case,Job,observe,validate,controls,LOCK
from paired_clocks import summary

# Each six-case half contains every order, hence two observations per position
# and three comparisons per pair orientation. No early success stop.
ORDER=('RFG','FGR','GRF','RGF','GFR','FRG',
       'GFR','RGF','FRG','GRF','RFG','FGR')
LEADS=('GR','GF','FR')


class Trial(Job):
    @property
    def name(self):
        return super().name.replace('prp03-a1-','prp03-a2-')


def primary(i):
    return [Trial(k,Case('pair','F',8,i,True)) for k in ORDER[i]]


def extra():
    return [(section,Trial('G',j.case)) for section,j in controls()]


def compare(parsed):
    by_arm={a:[r for r in parsed if r['tag']==a] for a in 'RFG'}
    require([r['label'] for r in parsed]==[j.name for i in range(len(ORDER)) for j in primary(i)],'trial order')
    require(all(len(set(ORDER[i:i+6]))==6 for i in (0,6)),'unbalanced order')
    data={}
    for lead in LEADS:
        a,b=lead
        def merged(region,k,metric):
            x=[r[region][k][metric] for r in by_arm[a]]
            y=[r[region][k][metric] for r in by_arm[b]]
            ratios=[v/u if u>0 else (1. if not v else None) for v,u in zip(x,y,strict=True)]
            return dict(candidate=median(x),reference=median(y),wins=sum(v<u for v,u in zip(x,y,strict=True)),
                        ratio=median(ratios) if None not in ratios else None,pairs=ratios)
        score=data[lead]={}
        for region in WINDOWS:
            for k in STAGES:
                score[region+'_'+k]=merged(region,k,'mean')
        score['crowded_excess']=merged('crowded','step_return_ms','excess_ms')
    def accept(k,limit,lead):
        x=data[lead][k]
        return x['wins']>=9 and x['ratio'] is not None and x['ratio']<=limit
    return dict(table=data,solver=accept('tick34_solver_ms',.8,'GR'),
                tick34=accept('tick34_step_return_ms',1,'GR') and data['GR']['tick34_step_return_ms']['ratio']<1,
                collision=all(accept('crowded_narrowphase_ms',.93,k) for k in ('GR','GF')),
                sustained=all(accept('crowded_step_return_ms',.95,k) and accept('crowded_excess',.95,k)
                              for k in ('GR','GF')),strict_clocks=all(
                                  not x['full'][k]['at_or_above'] for x in by_arm['G']
                                  for k in ('physics_ms','step_return_ms')))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('--reference',type=Path)
    p.add_argument('--front',type=Path)
    p.add_argument('--candidate',type=Path)
    p.add_argument('--block',type=int,nargs='+')
    p.add_argument('--control',type=int,nargs='+')
    p.add_argument('--pack',type=Path)
    p.add_argument('--report',type=Path)
    a=p.parse_args()
    folders={'R':a.reference,'F':a.front,'G':a.candidate}
    d=a.out.resolve()
    if a.block or a.control:
        d.mkdir(parents=True,exist_ok=True)
        with LOCK.open('a') as lock:
            if a.block:
                fcntl.flock(lock,fcntl.LOCK_EX)
                for i in a.block:
                    for job in primary(i):
                        observe(job,folders[job.arm].resolve(),d)
                fcntl.flock(lock,fcntl.LOCK_UN)
            for i in a.control or []:
                fcntl.flock(lock,fcntl.LOCK_SH)
                observe(extra()[i][1],a.candidate.resolve(),d)
                fcntl.flock(lock,fcntl.LOCK_UN)
    if a.pack:
        a.pack.mkdir(parents=True,exist_ok=True)
        pack(d,a.pack,'a2',[(j.arm,j) for i in range(len(ORDER)) for j in primary(i)],validate)
        a.report=a.pack
    if a.report:
        score=summary(a.report,'a2',ORDER,compare)
        (a.report/'a2-summary.json').write_text(json.dumps(score,sort_keys=True,indent=2)+'\n')
        print({k:v for k,v in score.items() if k not in ('arms','table')})


if __name__=='__main__':
    main()
