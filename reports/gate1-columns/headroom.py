#!/usr/bin/env python3
"""Per-tick strict latency sensitivity, not a hardware throughput forecast."""
import argparse
from hashlib import sha256
import json
import math
from pathlib import Path
import statistics as st

BUDGET=4_500_000
PHASES="broad query_staging wake hydrate sort inertia solve cache integrate groups position full".split()
PATTERN=[1,8,4,2,2,4,8,1]
GROUPS={"query":[1],"parallel":[1,6],"all":[11]}


def check(ok,name):
    if not ok: raise ValueError(name)


def split(lines):
    check(len(lines)==len(PATTERN)*361,"wrong count")
    rows={n:[] for n in (1,2,4,8)}
    for i,n in enumerate(PATTERN):
        start=i*361
        check(lines[start+360].split()==["PASS",str(n),"63861","57537","61505"],"wrong worker")
        run=[]
        for j,row in enumerate(lines[start:start+360]):
            v=list(map(int,row.split()))
            t=v[-len(PHASES):]
            check(v[0]==j+1 and min(t)>=0 and t[-1]>=sum(t[:-1]),"bad clock")
            run.append(t)
        rows[n].append(run)
    return rows


def read(root,reference):
    r=json.loads(reference.read_text())
    check(r["within_process"]==PATTERN,"changed replay pattern")
    work=r["results"]["work"]
    passes={n:[] for n in (1,2,4,8)}
    for i,h in enumerate(work["samples"]):
        path=root/"work"/f"time{i}.out"
        check(sha256(path.read_bytes()).hexdigest()==h,"changed tick record")
        raw=path.read_text().splitlines()
        for which in (360,1):
            bad=raw.copy()
            bad[which]=("PASS 8 63861 57537 61505" if which==360 else raw[1].rsplit(maxsplit=1)[0]+" -1")
            try: split(bad)
            except ValueError as e:
                check(str(e)==("wrong worker" if which==360 else "bad clock"),"wrong corruption")
            else: raise ValueError("accepted corrupt input")
        for n,runs in split(raw).items():
            passes[n].extend(runs)
    for n,runs in passes.items():
        check(len(runs)==4,"expected four passes")
        for name,window in (("crowded",slice(35,65)),("all",slice(None))):
            ref=work["timing"][str(n)][name]
            # Recompute the aggregate from the original stage clocks.
            for k,phase in enumerate(PHASES):
                value=ref["mean"] if phase=="full" else ref["stages"][phase]
                samples=[st.mean(t[k] for t in run[window])/1e6 for run in runs]
                check(abs(value-st.median(samples))<=.000000051,"changed mean")
                if phase=="full":
                    check(all(abs(a-b)<.0000000051 for a,b in zip(samples,ref["samples"],strict=True)),
                          "swapped pass")
    return passes,work["samples"]


def costs(t,fields):
    x=sum(t[i] for i in fields)
    return t[-1]-x,x


def needed(rest,target,count=1):
    room=BUDGET*count-rest
    if room<=0:return None
    # Smallest integral acceleration a >= 1 with rest + target/a < budget.
    a=target//room+1
    check(a*room>target and (a-1)*room<=target,"division")
    return a


def sensitivity(runs,group):
    data=[[costs(t,GROUPS[group]) for t in r] for r in runs]
    def at(r,scale):
        return [(rest*scale+x) for rest,x in r]
    result=[]
    for r in data:
        a=sum(x for x,_ in r)
        b=sum(x for _,x in r)
        room=len(r)*BUDGET-a
        required=[needed(*v) for v in r]
        values=at(r,4)
        crossing=sum(x>=4*BUDGET for x in values)
        check(crossing==sum(a is None or a>4 for a in required),"threshold")
        result.append(dict(free_misses=required.count(None),
            mean_scale_over=round(b/room,6) if room>0 else None,mean_integer=needed(a,b,len(r)),
            max_integer=None if None in required else max(required),misses_4x=crossing,
            mean_ms_4x=round(st.mean(values)/4e6,6),p99_ms_4x=round(sorted(values)[math.ceil(.99*len(r))-1]/4e6,6),
            max_ms_4x=round(max(values)/4e6,6)))
    return {k:[v[k] for v in result] for k in result[0]}


def calibration(passes,window):
    # Match ascending and descending worker passes separately.
    out={}
    for n in (1,2,4):
        actual=[st.mean(t[-1] for t in r[window])/1e6 for r in passes[n*2]]
        def prediction(t):
            r,x=costs(t,GROUPS["parallel"])
            return r+.5*x
        model=[st.mean(map(prediction,r[window]))/1e6 for r in passes[n]]
        out[str(n)+"->"+str(n*2)]=dict(prediction_ms=[round(x,6) for x in model],
            observed_ms=[round(x,6) for x in actual],
            error_pct=[round(100*(a/b-1),4) for a,b in zip(actual,model,strict=True)])
    return out


def report(root,reference):
    check(needed(0,BUDGET)==2 and needed(BUDGET,0) is None and
          needed(BUDGET-1,0)==1 and needed(BUDGET-1,1)==2 and
          needed(BUDGET*2-1,4,2)==5,"strict boundary")
    passes,hashes=read(root,reference)
    out={}
    for name,w in (("crowded",slice(35,65)),("all",slice(None))):
        out[name]={k:sensitivity([r[w] for r in passes[8]],k) for k in GROUPS}
        out[name]["calibration"]=calibration(passes,w)
    print(json.dumps(dict(scope="R7D detached Work only. Per tick, scale indicated measured clocks and freeze the rest.",
        units="clock ms; mean_scale_over is strict before rounding; null means no finite factor for that test",
        workers=8,source_sha256=hashes,groups={k:[PHASES[i] for i in v] for k,v in GROUPS.items()},
        budget_ns=BUDGET,results=out),allow_nan=False,indent=2))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("--reference",type=Path,default=Path("reports/prp02/r7d-handoff.json"))
    a=p.parse_args()
    report(a.root,a.reference)
