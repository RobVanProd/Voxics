#!/usr/bin/env python3
"""Observed batch envelopes; the diagnostic clocks are never qualification clocks."""
import argparse
from collections import Counter, defaultdict
import csv
from statistics import median
from clocks import HERE, WINDOWS, read, ns, require, load, sha, json, encode


def tab(path):
    with path.open() as f:
        for row in csv.DictReader(f,delimiter='\t'):
            yield {k:v if k in ('kind','batch') else int(v) for k,v in row.items()}


def duration(j):
    return j['end']-j['begin']


def batch(work, span):
    """Bounds assume each elapsed job is indivisible and has fixed cost."""
    lanes = Counter()
    previous = defaultdict(int)
    for idx,job in enumerate(work):
        lane = job['lane']
        require(job['index']==idx and job['begin'] >= previous[lane] and lane in range(8)
                and 0<=job['prepare']<=duration(job) and job['end']<=span, 'overlap/order')
        lanes[lane] += duration(job)
        previous[lane] = job['end']
    longest=max(map(duration,work),default=0)
    busy=max(lanes.values(),default=0)
    summed=sum(lanes.values())
    lower=max((summed+7)//8,longest)
    require(0<=lower<=busy<=span, 'bad bound')
    out=dict(n=len(work),work=summed,largest=longest,lane=busy,lower=lower,
                skew=busy-lower,other=span-busy,first=min((j['begin'] for j in work),default=0),
                tail=span-max(previous.values(),default=0))
    if work and 'cpu' in work[0]:
        cpu=sum(j['cpu'] for j in work)
        clarge=max(j['cpu'] for j in work)
        out.update(cpuwork=cpu,cpularge=clarge,cpulower=max(clarge,(cpu+7)//8),
                   gap=max(0,max(duration(j)-j['cpu'] for j in work)),
                   over=max(0,max(j['cpu']-duration(j) for j in work)))
    return out


def analyze(folder,sample):
    groups=defaultdict(list)
    selected=[]
    for j in tab(folder/'jobs.tsv'):
        groups[j['tick'],j['sub'],j['batch']].append(j)
        if j['tick']==34 or j['kind']=='I' or ('cpu' in j and j['tick']==83):
            selected.append(dict(sample=sample,**j))
    receipt=load(folder/'receipt.json')
    require(all(sha(folder/k)==h for k,h in receipt['raw'].items()), 'trace changed')
    official=read(folder/'probe.csv')
    batches=list(tab(folder/'batches.tsv'))
    require(len(batches)==1440 and len(official)==360,'coverage')
    ticks=[]
    for i,x in enumerate(official):
        tick=i+1
        t=Counter(sample=sample,tick=tick,caller=ns(x,'step_return_ms'),inner=ns(x,'physics_ms'))
        for sub in range(4):
            b=batches[4*i+sub]
            require((b.pop('tick'),b.pop('sub'))==(tick,sub),'batch order')
            t.update(b)
            for stage,role in (('collision','C'),('response','V')):
                jobs=groups.pop((tick,sub,role),[])
                summary=batch(jobs,b[stage])
                t.update({role+'_'+k:v for k,v in summary.items()})
                t[role+'_maxjob']=max(t[role+'_maxjob'],summary['largest'])
                if 'cpuwork' in summary:
                    t[role+'_maxcpu']=max(t[role+'_maxcpu'],summary['cpularge'])
                    t[role+'_maxgap']=max(t[role+'_maxgap'],summary['gap'])
                    t[role+'_maxover']=max(t[role+'_maxover'],summary['over'])
                for j in jobs:
                    kind=j['kind']
                    t[kind+'_jobs']+=1
                    t[kind+'_duration']+=duration(j)
                    if 'cpu' in j:t[kind+'_cpu']+=j['cpu']
                    if role=='V':
                        t['rows']+=j['rows']
                        t['solves']+=j['work']
                        t[kind+'_prepare']+=j['prepare']
                    else:
                        t['queries']+=j['work']
                        t['raw']+=j['raw']
        t['solver']=t['velocity']+t['positions']+t['finalize']
        t['split_velocity']=t['velocity']-t['response']-t['advance']
        t['split_narrow']=t['narrow']-t['collision']-t['merge']
        require(min(t.values())>=0,'negative stage')
        for actual,expected in dict(rows='total_contact_rows',solves='block_linearizations',
                                   C_n='narrowphase_pair_calls',F_jobs='narrowphase_sdf_pair_calls',
                                   P_jobs='narrowphase_plane_pair_calls',queries='sdf_queries',
                                   I_jobs='block_impact_trials',L_jobs='block_load_trials').items():
            require(t[actual]==int(x[expected]),f'{tick}: {actual}: {t[actual]} != {x[expected]}')
        require(t['solver']<=ns(x,'solver_ms') and t['narrow']<=ns(x,'narrowphase_ms'),'stage intrusion')
        ticks.append(t)
    require(not groups,'unexpected batches')
    return receipt,ticks,selected


def summarize(trials):
    result={}
    for region,w in WINDOWS.items():
        runs=[r[w] for r in trials]
        keys=sorted(set().union(*(t.keys() for r in runs for t in r))-{'sample','tick'})
        out={}
        for k in keys:
            values=[[t[k] for t in r] for r in runs]
            if k.endswith(('_jobs','_n')) or k in ('queries','solves','rows','raw'):
                sums=list(map(sum,values))
                require(len(set(sums))==1,'nonrepeatable work '+k)
                out[k]=sums[0]
            else:
                out[k]=round(median([sum(v)/len(v) for v in values])/1e6,6)
        result[region]=out
    return result


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    from pathlib import Path
    p.add_argument('folder',type=Path)
    p.add_argument('--archive',type=Path,default=HERE)
    p.add_argument('--prefix',choices=['p0','a2'],default='p0')
    args=p.parse_args()
    receipts, trials, selected=zip(*(analyze(args.folder/str(i),i) for i in range(4)))
    data=[x for t in trials for x in t]
    fields=['sample','tick',*sorted(set().union(*(x.keys() for x in data))-{'sample','tick'})]
    raw=[x for group in selected for x in group]
    files={(args.prefix+'-job-totals.csv'):encode([{k:t[k] for k in fields} for t in data],fields),
           (args.prefix+'-critical-jobs.csv'):encode(raw,list(raw[0]))}
    for k,b in files.items():
        (args.archive/k).write_bytes(b)
    summary=summarize(trials)
    report=dict(receipts=receipts,archive={k:sha(args.archive/k) for k in files},summary=summary)
    (args.archive/(args.prefix+'-jobs.json')).write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
    print(json.dumps(summary,indent=2))
