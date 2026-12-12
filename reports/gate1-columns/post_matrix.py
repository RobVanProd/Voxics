#!/usr/bin/env python3
"""Ticketed detached, post-discovery response timings. No trajectory feedback."""
import argparse
from datetime import datetime,timezone
import json
from pathlib import Path
import statistics
import subprocess
import time

from pair_report import sha,check_trace
from verify import require

PIN="5c226f1d644c839bc1514e69a9f98ade960872aa0c66795461656e385c43661d"
PHASES=("inertia","solve","cache","integrate","groups","position")


def read(path):
    data=[]
    for line in path.read_text().splitlines():
        items=tuple(map(int,line.split()))
        require(len(items)==10+len(PHASES) and min(items)>=0 and
                items[:2]==(len(data)//4+1,len(data)%4),"row layout")
        data.append(items)
    require(len(data)==1440 and sum(r[2] for r in data)==231400 and
            data[-1][9]==63,"partial response")
    return data


def stable(ref,test):
    require(all(r[:10]==t[:10] for r,t in zip(ref,test,strict=True)),"different work or counters")


def validate(root,tape,gate,order):
    trace=check_trace(tape/"1.trace",gate,1)
    require(sha(tape/"post.bin")==PIN,"unreviewed post inputs")
    ref=read(root/order[0]/"verify1.out")
    for mode in order:
        for n in (1,2,4,8):
            stable(ref,read(root/mode/f"verify{n}.out"))
    return ref,trace


def measure(root,tape,gate,order,repeat):
    validate(root,tape,gate,order)
    with (root/"measure.log").open("x") as log:
        for r in range(repeat):
            for n in ((1,8,2,4) if r%2==0 else (4,2,8,1)):
                for mode in (order if r%2==0 else list(reversed(order))):
                    start=time.monotonic()
                    dt=datetime.now(timezone.utc).isoformat()
                    folder=root/mode
                    with (folder/f"m{r+1}-{n}.out").open("x") as dest:
                        subprocess.run([folder/"run",tape/"post.bin",str(n)],stdout=dest,check=True)
                    print(dt,mode,n,r+1,round(time.monotonic()-start,5),file=log,flush=True)


def sample(data):
    out={}
    for label,a,b in (("all",1,360),("crowded",36,65),("quiet",141,360)):
        rows=data[4*(a-1):4*b]
        times=[sum(r[10+j] for r in rows) for j in range(len(PHASES))]
        out[label]=[sum(times),*times]
    return out


def summarize(data,base):
    result={}
    for label,count in (("all",360),("crowded",30),("quiet",220)):
        ratios=[x[label][0]/y[label][0] for x,y in zip(data,base,strict=True)]
        result[label]=dict(median_ms_per_tick={
            tag:round(statistics.median(x[label][k] for x in data)/count/1e6,6)
            for k,tag in enumerate(["sum",*PHASES])},
            paired_rollup_ns=[x[label][0] for x in data],
            median_ratio=round(statistics.median(ratios),6),
            wins=sum(x<1 for x in ratios),
            min_max_ratio=[round(min(ratios),6),round(max(ratios),6)])
    return result


def summary(root,tape,gate,order,repeat):
    ref,trace=validate(root,tape,gate,order)
    samples={}
    result={}
    for mode in order:
        folder=root/mode
        result[mode]={"binary_sha256":sha(folder/"run")}
        for n in (1,2,4,8):
            measured=[]
            for r in range(repeat):
                trial=read(folder/f"m{r+1}-{n}.out")
                stable(ref,trial)
                measured.append(sample(trial))
            samples[mode,n]=measured
            result[mode][str(n)]=summarize(measured,samples[order[0],n])
    print(json.dumps(dict(scope="Isolated post-discovery R4B response; each substep reloaded. Not a live test.",
                          order=order,repeat=repeat,trace_sha256=trace,tape_sha256=PIN,
                          totals=dict(substeps=len(ref),contacts=sum(r[2] for r in ref),
                                      cache_input=sum(r[3] for r in ref),cache_output=sum(r[4] for r in ref),
                                      queried=sum(r[5] for r in ref),challenged_mask=ref[-1][9]),results=result),
                     indent=2,sort_keys=True,allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=("measure","summary"))
    p.add_argument("root",type=Path)
    p.add_argument("tape",type=Path)
    p.add_argument("gate",type=Path)
    p.add_argument("order",nargs="+")
    p.add_argument("--repeat",type=int,default=6)
    args=p.parse_args()
    require(args.repeat>=2 and not args.repeat%2,"use an even repeat count")
    (measure if args.action=="measure" else summary)(args.root,args.tape,args.gate,args.order,args.repeat)
