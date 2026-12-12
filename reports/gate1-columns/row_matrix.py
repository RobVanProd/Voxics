#!/usr/bin/env python3
"""Compare detached seed/velocity costs on the exact same pre-solve data, no pose feedback."""
import argparse
from datetime import datetime,timezone
import json
from pathlib import Path
import statistics
import subprocess
import time

from row_report import read,stable
from pair_report import sha,canonical
from verify import require

TAPE_SHA="0d7a44b96a7f86444ce733d2d5a09261dc80b8d72aaff719e7315d52a7e6c52f"


def validate(d,source,gate,order):
    tape=source/"export/velocity.bin"
    require(sha(tape)==TAPE_SHA,"unreviewed inputs")
    previous=canonical(gate,1)[0]
    original=read(source/"ref/verify1.out",previous)
    for mode in order:
        for n in (1,2,4,8):
            stable(original,read(d/mode/f"verify{n}.out",previous))
    return tape,previous,original


def measure(d,source,gate,order,pairs):
    tape,_,_=validate(d,source,gate,order)
    with (d/"measure.log").open("x") as log:
        for r in range(pairs*2):
            for n in ((1,8) if r%2==0 else (8,1)):
                for mode in (order if r%2==0 else list(reversed(order))):
                    start=time.monotonic()
                    dt=datetime.now(timezone.utc).isoformat()
                    folder=d/mode
                    with (folder/f"m{r+1}-{n}.out").open("x") as dest:
                        subprocess.run([folder/"run",tape,str(n)],stdout=dest,check=True)
                    print(dt,mode,n,r+1,round(time.monotonic()-start,5),file=log,flush=True)


def sample(data):
    result={}
    for label,first,last in (("all",1,360),("crowded",36,65)):
        rows=data[4*(first-1):4*last]
        seed=sum(r["seed_ns"] for r in rows)
        velocity=sum(r["solver_ns"] for r in rows)
        result[label]=dict(seed_ns=seed,velocity_ns=velocity,both_ns=seed+velocity)
    return result


def scaled(data,baseline):
    result={}
    for group,count in (("crowded",30),("all",360)):
        compare=[s[group]["both_ns"]/r[group]["both_ns"] for s,r in zip(data,baseline,strict=True)]
        result[group]=dict(median_ms_per_tick={k[:-3]:round(statistics.median(s[group][k] for s in data)/1e6/count,6)
                                               for k in ("seed_ns","velocity_ns","both_ns")},
                           wins=sum(x<1 for x in compare),
                           median_pair_ratio=round(statistics.median(compare),6),
                           range_ratio=[round(min(compare),6),round(max(compare),6)])
    return result


def summary(d,source,gate,order,pairs):
    tape,previous,original=validate(d,source,gate,order)
    result={}
    for mode in order:
        folder=d/mode
        item={"binary_sha256":sha(folder/"run")}
        for n in (1,8):
            samples=[]
            for r in range(pairs*2):
                data=read(folder/f"m{r+1}-{n}.out",previous)
                stable(original,data)
                samples.append(sample(data))
            ref=result[order[0]][n]["samples"] if result else samples
            item[n]=dict(summary=scaled(samples,ref),samples=samples)
        result[mode]=item
    print(json.dumps(dict(tape_sha256=sha(tape),pairs=pairs,order=order,variants=result,
          scope="Detached seed and velocity replay, including setup and dispatch, excluding tape, comparison and unrelated work."),
          indent=2, allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=["measure","summary"])
    p.add_argument("d",type=Path)
    p.add_argument("source",type=Path)
    p.add_argument("matrix",type=Path)
    p.add_argument("order",nargs="+")
    p.add_argument("--pairs",type=int,default=4)
    args=p.parse_args()
    (measure if args.action=="measure" else summary)(args.d,args.source,args.matrix,args.order,args.pairs)
