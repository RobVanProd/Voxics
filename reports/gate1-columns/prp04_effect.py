"""Bind per-layout PRP-04 effects to complete state identities, not final counts."""
from argparse import ArgumentParser
from pathlib import Path
import csv,json
from prp04_live import collect
from prp04_controls import CASES9,HOLDOUT,FRESH,read
from prp04_origin_report import tag
from fixed_runs import require,ROOT
from live_gate import physical_records,digest

def rows(d,r):
    with (d/(r["label"]+".csv")).open()as f:return list(csv.DictReader(f))

def result(d,cases,n,awake):
    out={}
    published={}
    for code in (['awake-all'] if awake else ['nine','transfer']):
        published.update(read(ROOT/"reports/prp03/physics"/('a-'+code+'.json'))['cases'])
    for k in cases:
        a,h=collect(d,k,n,"rub",awake,True,run=False)
        c,g=collect(d,k,n,"cov",awake,True,run=False)
        left,right=rows(d,a),rows(d,c)
        old=published.get(k)
        if old:
            require(a['states']==old['states'] and digest(physical_records(left))==old['observations'],
                    "opt-out divergence "+k)
        first=next((t for t,(x,y)in enumerate(zip(h,g)) if tag(x)!=y),None)
        event=c["first_event"]
        require((first is None or (event and first>=event[0]))and tag(h[0])==g[0],"unexplained state change")
        if first is not None:
            require(int(right[first-1]['prp04_edge_rows'])+int(right[first-1]['prp04_fronts'])>0,
                    "delayed change without a new event")
        # Administrative fields are allocations/threads, performance counters or
        # opt-in-only telemetry. All common physical fields are exact before onset.
        count=event[0]-1 if event else 360
        A=physical_records(left[:count])
        C=physical_records(right[:count])
        for x,y in zip(A,C):
            x['state_hash']=tag(x['state_hash'])
            require({k:v for k,v in y.items() if not k.startswith('prp04_')}==x,'early change')
        fields=('physical','states','sleeping','peaks','residual_301_360','all_wakes')
        out[k]=dict(prp03_archive_match=bool(old),first_event=event,first_state_delta=first,
                    shared_physical_prefix=count,coverage=c["coverage"],
                    a={q:a[q] for q in fields},c={q:c[q] for q in fields})
    return out

if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("--fresh",action='store_true')
    p.add_argument("--awake",action='store_true')
    p.add_argument("--worker",type=int,default=4)
    args=p.parse_args()
    print(json.dumps(result(args.folder.resolve(),FRESH if args.fresh else CASES9+HOLDOUT,
                            args.worker,args.awake),sort_keys=True,allow_nan=False))
