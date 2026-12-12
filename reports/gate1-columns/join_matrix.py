#!/usr/bin/env python3
"""Cross-check the joined, detached discovery replay before comparing worker counts."""
import argparse
import csv
from datetime import datetime,timezone
import json
from pathlib import Path
import statistics as st
import subprocess
import time
from front_matrix import pin,stats,signature,COUNTERS,STAGES
from pair_matrix import parse
from pair_report import sha,FIELDS
from verify import require

MODES=("map","ordered","view")
VERIFY=(1,2,4,8)
SEQUENCE=(1,8,4,2,2,4,8,1)
BYTES=("staged_manifold_peak_bytes","narrowphase_task_slot_peak_bytes","narrowphase_history_workspace_bound_bytes")
PASS=[63861,57537,61505]
METRICS=FIELDS[1:3]+["raw_contacts"]+FIELDS[6:-2]


def references(a):
    base=pin(a.post,a.calls,a.live/"prp02-r4b-block-1.csv")
    memory={}
    for n in VERIFY:
        path=a.live/f"prp02-r4b-block-{n}.csv"
        with path.open() as f:memory[n]=[[int(r[k]) for k in BYTES] for r in csv.DictReader(f)]
        require(len(memory[n])==360,"memory rows")
    result={}
    for label,path in [("map",a.raw),("fast",a.lookup)]:
        expected=[]
        for i,row in enumerate(parse(path)):
            row["raw_contacts"]=row["raw_sdf"]+row["raw_plane"]
            require(row["retained"]==base[i][2]+base[i][3],"unreconciled row count")
            expected.append(base[i]+[row[k] for k in METRICS])
        result[label]=expected
    return result,memory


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
            require(row[:-5]==target and min(row[-5:])>=0,f"{label}: tick {i+1} at {n} workers")
            data.append(row[-5:])
        status,*extra=lines[j*361+360].split()
        require(status=="PASS" and list(map(int,extra))==[n]+PASS,"incomplete discovery checks")
        result[n].append(data)
    return result


def signatures(folder):
    return signature(folder)|{"joined.cpp":sha(folder/"joined.cpp"),"checked.out":sha(folder/"checked.out")}


def run(a,folder,workers,target,mode):
    with (folder/target).open("x") as out:
        subprocess.run([folder/"run",a.post,a.calls,mode,*map(str,workers)],stdout=out,check=True)


def check(a,refs):
    for mode in MODES:
        d=a.root/mode
        if a.action=="check":run(a,d,VERIFY,"checked.out","verify")
        decode(d/"checked.out",mode,VERIFY,refs)
        dest=d/"verified.json"
        if a.action in ("check","record"):
            with dest.open("x") as fp:json.dump(signatures(d),fp,sort_keys=True,indent=2)
        require(signatures(d)==json.loads(dest.read_text()),"changed executable or evidence")


def timing(a,refs):
    with (a.root/"timing.log").open("x") as fp:
        for j,order in enumerate((MODES,MODES[::-1])):
            for mode in order:
                d=a.root/mode
                start=time.monotonic()
                dt=datetime.now(timezone.utc).isoformat()
                run(a,d,SEQUENCE,f"time{j}.out","timed")
                decode(d/f"time{j}.out",mode,SEQUENCE,refs)
                print(dt,mode,j+1,round(time.monotonic()-start,6),file=fp,flush=True)


def window(data,low,high):
    s=[stats(x[low:high]) for x in data]
    return {k:round(st.median(x[k] for x in s),7) for k in s[0] if k!="phases"} | dict(
                samples=[x["mean"] for x in s],largest_observed=max(x["maximum"] for x in s),
                count_over_or_at_4p5=[sum(sum(row)>=4500000 for row in d[low:high]) for d in data],
                stage_means={k:round(st.median(x["phases"][k] for x in s),7) for k in STAGES})


def summary(a,refs):
    windows={"all":(0,360),"crowded":(35,65)}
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
        modes[mode]=dict(signatures=signatures(d),sample_sha256=[sha(f) for f in files],timing=score)
    print(json.dumps(dict(scope="Detached discovery, fixed R4B input tapes. No response or World stepping.",
                          units="ms/tick, median of four per-pass statistics; nearest-rank tails",
                          tapes=dict(post=sha(a.post),calls=sha(a.calls),map=sha(a.raw),fast=sha(a.lookup)),
                          live_csv={n:sha(a.live/f"prp02-r4b-block-{n}.csv") for n in VERIFY},
                          process_order=[MODES,MODES[::-1]],within_process=SEQUENCE,
                          task_slots={n:dict(zip(BYTES,map(max,zip(*v,strict=True)),strict=True)) for n,v in refs[1].items()},
                          checked_fields=COUNTERS+METRICS,
                          negative_probes=dict(transform=PASS[0],margin=PASS[0],hint=PASS[1],feature=PASS[2],endpoint=PASS[2]),
                          results=modes),indent=2,allow_nan=False))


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
    if args.action=="measure":timing(args,ref)
    if args.action=="summary":summary(args,ref)
