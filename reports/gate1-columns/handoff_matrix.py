#!/usr/bin/env python3
"""Check the actual handoff, full post-state and old query counters. Grade paired runs."""
import argparse
import json
import math
from pathlib import Path
import statistics as st

from handoff import MODES
from join_matrix import references,VERIFY,SEQUENCE,COUNTERS,METRICS,PASS,run,signatures,sha,require
from front_matrix import STAGES
from post_matrix import PHASES
from datetime import datetime,timezone
import time

LABELS=STAGES+list(PHASES)+["full"]


def signature(d):
    return signatures(d)|{"post_generated.hpp":sha(d/"post_generated.hpp")}


def decode(path,label,workers,refs):
    lines=path.read_text().splitlines()
    expected,memory=refs
    ref=expected["map" if label=="map" else "fast"]
    require(len(lines)==len(workers)*361,"length")
    result={n:[] for n in VERIFY}
    for j,n in enumerate(workers):
        data=[]
        for i,text in enumerate(lines[j*361:j*361+360]):
            row=list(map(int,text.split()))
            target=ref[i]+memory[n][i]
            clocks=row[len(target):]
            require(row[:len(target)]==target and len(clocks)==len(LABELS) and min(clocks)>=0 and
                    clocks[-1]>=sum(clocks[:-1]),f"{label}: tick {i+1} at {n} workers")
            data.append(clocks)
        status,*extra=lines[j*361+360].split()
        require(status=="PASS" and list(map(int,extra))==[n]+PASS,"incomplete fragment checks")
        result[n].append(data)
    return result


def check(a,refs):
    for mode in MODES:
        d=a.root/mode
        if a.action=="check":run(a,d,VERIFY,"checked.out","verify")
        decode(d/"checked.out",mode,VERIFY,refs)
        dest=d/"verified.json"
        if a.action in ("check","record"):
            with dest.open("x") as fp:json.dump(signature(d),fp,sort_keys=True,indent=2)
        require(signature(d)==json.loads(dest.read_text()),"changed executable or evidence")


def measure(a,refs):
    with (a.root/"timing.log").open("x") as fp:
        for j,order in enumerate((MODES,MODES[::-1])):
            for mode in order:
                d=a.root/mode
                start=time.monotonic()
                dt=datetime.now(timezone.utc).isoformat()
                run(a,d,SEQUENCE,f"time{j}.out","timed")
                decode(d/f"time{j}.out",mode,SEQUENCE,refs)
                print(dt,mode,j+1,round(time.monotonic()-start,6),file=fp,flush=True)


def rank(x,p):
    return sorted(x)[math.ceil(p*len(x))-1]


def window(data,low,high):
    samples=[d[low:high] for d in data]
    by=[[v[-1]/1e6 for v in sample] for sample in samples]
    stats={"mean":st.mean,"median":st.median,"p95":lambda x:rank(x,.95),"p99":lambda x:rank(x,.99),"max":max}
    stage={k:round(st.median(st.mean(row[i] for row in sample) for sample in samples)/1e6,7)
           for i,k in enumerate(LABELS[:-1])}
    return {k:round(st.median(f(x) for x in by),7) for k,f in stats.items()} | dict(
        samples=[round(st.mean(x),8) for x in by],largest_observed=max(map(max,by)),
        at_or_over_4p5=[sum(t>=4.5 for t in x) for x in by],
        query_alone=[sum(t[1]>=4500000 for t in x) for x in samples],
        all_but_query=[sum(t[-1]-t[1]>=4500000 for t in x) for x in samples],stages=stage)


def summary(a,refs):
    windows={"all":(0,360),"crowded":(35,65),"active":(0,140),"quiet":(140,360)}
    modes={}
    for mode in MODES:
        d=a.root/mode
        files=[d/f"time{j}.out" for j in range(2)]
        passes=[decode(f,mode,SEQUENCE,refs) for f in files]
        data={n:passes[0][n]+passes[1][n] for n in VERIFY}
        score={n:{k:window(data[n],*w) for k,w in windows.items()} for n in VERIFY}
        for n,results in score.items():
            for k,res in results.items():
                for control,baseline in modes.items():
                    r=[x/y for x,y in zip(res["samples"],baseline["timing"][n][k]["samples"],strict=True)]
                    res[control+"_ratio"]=dict(median=round(st.median(r),7),wins=sum(x<1 for x in r))
        modes[mode]=dict(signatures=signature(d),samples=[sha(f) for f in files],timing=score)
    grade=modes["work"]["timing"]
    won=all(grade[8][w]["map_ratio"]["median"]<=.75 and grade[8][w]["map_ratio"]["wins"]>=3
            for w in ("all","crowded")) and grade[1]["all"]["map_ratio"]["median"]<=1.
    print(json.dumps(dict(scope="Detached pose to post-correction. No post state enters a later substep.",
                          units="ms/tick, median of four per-pass statistics; nearest-rank tails",
                          retain=won,tapes=dict(post=sha(a.post),calls=sha(a.calls),map=sha(a.raw),fast=sha(a.lookup)),
                          live_csv={n:sha(a.live/f"prp02-r4b-block-{n}.csv") for n in VERIFY},
                          process_order=[MODES,MODES[::-1]],within_process=SEQUENCE,
                          checked_fields=COUNTERS+METRICS,
                          negative_probes=dict(transform=PASS[0],margin=PASS[0],hint=PASS[1],feature=PASS[2],
                                               endpoint=PASS[2],post_groups=6),results=modes),allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=["check","record","measure","summary"])
    p.add_argument("root",type=Path)
    p.add_argument("--post",type=Path,default=Path("build/r5p/export/post.bin"))
    p.add_argument("--calls",type=Path,default=Path("build/r5/export/calls.bin"))
    p.add_argument("--live",type=Path,default=Path("build/prp02-r4b"))
    p.add_argument("--raw",type=Path,default=Path("build/r5/raw.out"))
    p.add_argument("--lookup",type=Path,default=Path("build/r5l2/lookup/raw.out"))
    args=p.parse_args()
    ref=references(args)
    check(args,ref)
    if args.action=="measure":measure(args,ref)
    if args.action=="summary":summary(args,ref)
