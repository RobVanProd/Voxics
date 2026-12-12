#!/usr/bin/env python3
"""Check and profile serial components outside the recorded geometry kernel."""
import argparse
from datetime import datetime,timezone
import csv
import json
import math
from pathlib import Path
import struct
import subprocess
import statistics as st
import time
from verify import require
from pair_report import PINS,sha
from post_matrix import PIN

COUNTERS="""tick narrowphase_pair_calls total_contact_rows discarded_sleeping_contact_rows
warm_hits warm_exact_hits warm_geometric_hits warm_dynamic_hits warm_optimized_hits warm_positive_impulse_hits
warm_cold_no_pair warm_cold_revision warm_cold_separated warm_cold_kind warm_cold_normal warm_cold_anchor
warm_cold_conflict warm_normal_impulse_sum warm_max_anchor_displacement_m""".split()
STAGES=["broad","query_staging","wake","hydrate","sort"]
FAULTS={"transform":"unmatched query input","margin":"unmatched query input","hint":"unmatched query input",
        "row":"hydrated state mismatch"}

def pin(post,calls,source):
    require(sha(post)==PIN and sha(calls)==PINS["calls"],"wrong tape")
    with source.open() as f:ref=list(csv.DictReader(f))
    require(len(ref)==360 and all(int(r["tick"])==i+1 and int(r["contact_wake_events"])==0
                                 for i,r in enumerate(ref)),"needs a no-wake trace")
    return [[int(r[k]) for k in COUNTERS[:-2]] +
            [struct.unpack("<Q",struct.pack("<d",float(r[k])))[0] for k in COUNTERS[-2:]] for r in ref]


def read(path,ref):
    data=[]
    for i,line in enumerate(path.read_text().splitlines()):
        row=list(map(int,line.split()))
        require(row[:-5]==ref[i] and min(row[-5:])>=0,"R4B counters or timings at tick "+str(i+1))
        data.append(row[-5:])
    require(len(data)==360,"length")
    return data


def signature(folder):
    return {p:sha(folder/p) for p in ("run","front_core.hpp","front_work.hpp","decoder.hpp")}


def check(root,post,calls,ref,order):
    for mode in order:
        folder=root/mode
        run=[folder/"run",post,calls,"verify"]
        with (folder/"checked.out").open("x") as output:
            subprocess.run(run,stdout=output,check=True)
        read(folder/"checked.out",ref)
        rejected={}
        for mutation,error in FAULTS.items():
            v=subprocess.run([*run,mutation],stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,text=True)
            require(v.returncode==1 and v.stderr.strip()==error,"mutation "+mutation)
            rejected[mutation]=error
        data=dict(rejected=rejected,signatures=signature(folder))
        (folder/"verified.json").write_text(json.dumps(data,sort_keys=True,indent=2)+"\n")
        print(mode,len(ref),"ticks;",len(rejected),"negative cases passed",flush=True)


def verify(root,ref,order):
    for mode in order:
        folder=root/mode
        read(folder/"checked.out",ref)
        prior=json.loads((folder/"verified.json").read_text())
        require(prior==dict(rejected=FAULTS,signatures=signature(folder)),"unverified build")


def timing(root,post,calls,ref,order,repeat):
    verify(root,ref,order)
    with (root/"front.log").open("x") as log:
        for r in range(repeat):
            for mode in (order if r%2==0 else list(reversed(order))):
                folder=root/mode
                start=time.monotonic()
                dt=datetime.now(timezone.utc).isoformat()
                with (folder/f"measure{r}.out").open("x") as output:
                    subprocess.run([folder/"run",post,calls,"timed"],stdout=output,check=True)
                read(folder/f"measure{r}.out",ref)
                print(dt,mode,r+1,round(time.monotonic()-start,5),file=log,flush=True)


def stats(rows):
    x=sorted(sum(r)/1e6 for r in rows)
    return dict(mean=round(st.mean(x),8),median=round(st.median(x),8),maximum=round(x[-1],8),
                p95=round(x[math.ceil(len(x)*.95)-1],8),p99=round(x[math.ceil(len(x)*.99)-1],8),
                phases={k:round(st.mean(v)/1e6,8) for k,v in zip(STAGES,zip(*rows,strict=True),strict=True)})


def summary(root,ref,order,repeat,csv_path):
    verify(root,ref,order)
    windows={"all":(0,360),"crowded":(35,65)}
    result={}
    for mode in order:
        folder=root/mode
        data=[read(folder/f"measure{r}.out",ref) for r in range(repeat)]
        score={}
        for label,(first,last) in windows.items():
            s=[stats(d[first:last]) for d in data]
            record={k:round(st.median(r[k] for r in s),7) for k in s[0] if k!="phases"}
            record["mean_samples"]=[r["mean"] for r in s]
            record["largest_observation"]=max(r["maximum"] for r in s)
            record["mean_stage_medians"]={k:round(st.median(r["phases"][k] for r in s),7) for k in STAGES}
            score[label]=record
        result[mode]=dict(signatures=signature(folder),checked_sha256=sha(folder/"checked.out"),
                        sample_sha256=[sha(folder/f"measure{r}.out") for r in range(repeat)],windows=score)
    for mode,v in result.items():
        for label,w in v["windows"].items():
            w["paired"]={}
            for control in ("map","ordered"):
                ratios=[x/y for x,y in zip(w["mean_samples"],result[control]["windows"][label]["mean_samples"],strict=True)]
                w["paired"][control]=dict(median=round(st.median(ratios),7),wins=sum(x<1 for x in ratios))
    print(json.dumps(dict(scope="Serial front with original geometry responses injected; no query, solver or World stepping.",
                          units="milliseconds per tick, process medians; nearest-rank tails",
                          post_sha256=PIN,calls_sha256=PINS["calls"],csv_sha256=sha(csv_path),
                          counter_fields=COUNTERS,negative_tests=FAULTS,order_then_reversed=order,repeat=repeat,
                          calls=sum(r[1] for r in ref),hydrated=sum(r[2] for r in ref),
                          discarded=sum(r[3] for r in ref),warm_hits=sum(r[4] for r in ref),
                          variants=result),indent=2,allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode",choices=["check","measure","summary"])
    p.add_argument("root",type=Path)
    p.add_argument("order",nargs="+")
    p.add_argument("--repeat",type=int,default=6)
    p.add_argument("--post",type=Path,default=Path("build/r5p/export/post.bin"))
    p.add_argument("--calls",type=Path,default=Path("build/r5/export/calls.bin"))
    p.add_argument("--csv",type=Path,default=Path("build/prp02-r4b/prp02-r4b-block-1.csv"))
    a=p.parse_args()
    ref=pin(a.post,a.calls,a.csv)
    if a.mode=="check":check(a.root,a.post,a.calls,ref,a.order)
    if a.mode=="measure":timing(a.root,a.post,a.calls,ref,a.order,a.repeat)
    if a.mode=="summary":summary(a.root,ref,a.order,a.repeat,a.csv)
