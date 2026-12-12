"""Audit C01 native states and body movement; no input to the simulation."""
from argparse import ArgumentParser
import csv
import json
import math
from pathlib import Path
from collections import defaultdict
from fixed_runs import require,sha
from prp04_live import collect
from prp04_controls import sequence
from live_gate import digest

def append(h,x):
    for b in int(x).to_bytes(8,'little'):
        h=((h^b)*1099511628211)%(1<<64)
    return h

def tag(s):
    return str(append(int(s),0x5052503034433031))

def one(d,k,mode,awake=False):
    r,history=collect(d,k,4,mode,awake,True,run=False)
    label=r['label']
    src=d/'origin'/(label+'.csv')
    meta=json.loads(src.with_suffix('.json').read_bytes())
    require(meta['file']==sha(src) and meta['binary']==sha(d/'origin'/'observe') and
            meta['states']==r['states'],'observer provenance')
    tags,events,active,quiet=defaultdict(dict),defaultdict(list),defaultdict(list),defaultdict(dict)
    seen=[]
    with src.open() as f:
        for row in csv.reader(f):
            x=row[0]
            if x in ('I','H'):seen.append(row[1 if x=='I' else 2]);continue
            t=int(row[1])
            if x=='D':
                body=int(row[2])
                require(body not in tags[t],'repeated body')
                tags[t][body]=int(row[3])
            elif x=='K':events[t].append(list(map(int,row[2:])))
            elif x=='A':active[t].append(int(row[2]))
            elif x=='Q':
                body=int(row[2])
                data=list(map(float,row[3:]))
                require(len(data)==15 and all(math.isfinite(x)for x in data),"missing reason")
                quiet[t][body]=data
            elif x!='R':raise ValueError(x)
    require(seen==history and list(tags)==list(range(1,361)) and all(list(v)==list(range(1,217))for v in tags.values()),
            'gate or body history')
    with (d/(label+'.csv')).open() as f:rows=list(csv.DictReader(f))
    for row in rows:
        t=int(row["tick"])
        if t>=180:
            require(len(active[t])==int(row["active"]),"active body mismatch")
        if mode=='rub':
            require(not events,'opt-out emitted event')
            continue
        data=events.get(t,[])
        require(sum(x[3]for x in data)==int(row['prp04_edge_rows'])
                and sum(not x[3]for x in data)==int(row['prp04_fronts']),'event count')
        h=1469598103934665603 if data else 0
        for s,a,b,edge,count in data:
            require(count in ((1,) if edge else (3,4)),'admission class')
            for value in (s,a,b,1 if edge else 2):h=append(h,value)
        require(int(row['prp04_event_digest'])==h,'wrong event order or type')
    return r,history,tags,events,active,quiet,meta

def reason(q):
    keys=('linear_m_s','angular_rad_s','position_linear','position_angular','depth_m','raw_depth_m')
    miss={name:z for name,z in zip(keys,q[3:9])if (z>.003 if 'depth' in name else z>=.05)}
    if not q[9]:miss['reach']=False
    if not q[10]:miss['supported']=False
    require(bool(q[2])==(not miss),'quiet mismatch')
    return miss

def body(q,b):
    series={t:m[b]for t,m in q.items()if b in m}
    bad=[t for t,x in series.items() if t<=300 and reason(x)]
    if not series:return dict(awake_after_179=False)
    last=bad[-1] if bad else None
    v,s=max(((x[3],t)for t,x in series.items() if t>=301),default=(None,None))
    p=series.get(300)
    return dict(last_disqualified=last,reason=reason(series[last]) if last else None,
                timer_before_300_s=p[1]if p else None,group_at_300=int(p[0]) if p else None,
                max_m_s_301_360=v,speed_tick=s,vertical_m_s_at_peak=series[s][14] if s else None,
                y_delta_300_360_m=series[360][12]-p[12] if 360 in series and p else None)

def compare(d,k):
    a,base,lo,_,ba,bq,pre=one(d,k,'rub')
    c,hist,hi,events,ca,cq,post=one(d,k,'cov')
    first=min(events,default=None)
    state_first=next((i for i,(x,y)in enumerate(zip(base,hist)) if tag(x)!=y),None)
    onset=next((t for t in lo if lo[t]!=hi[t]),None)
    require((not state_first and not onset) or (first and state_first and first<=state_first and
            (onset is None or onset>=state_first)),'unexplained motion')
    lost=[b for b in ca[300] if b not in ba[300]]
    linked=sorted({b for t in range(300,361) for b in ca[t]+ba[t]})
    at0=[b for b in hi[onset]if hi[onset][b]!=lo[onset][b]]if onset else []
    bodies={b:dict(earliest_delta=next((t for t in lo if lo[t][b]!=hi[t][b]),None),
                   a=body(bq,b),c=body(cq,b))for b in linked}
    return dict(a=pre,c=post,first_event=first,ordered_tags=events,
                first_state_change=state_first,first_body_change=onset,initial_delta=at0,
                affected_at_300=lost,base_active_300=ba[300],base_active_360=ba[360],
                candidate_active_300=ca[300],candidate_active_360=ca[360],late_bodies=bodies)

if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("cases",nargs="+")
    a=p.parse_args()
    print(json.dumps({k:compare(a.folder.resolve(),k) for k in a.cases},sort_keys=True,indent=2,allow_nan=False))
