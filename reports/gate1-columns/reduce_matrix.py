#!/usr/bin/env python3
"""Fresh-process timings of reduction alone over all R5A SDF calls."""
import argparse
import json
from datetime import datetime,timezone
import statistics
from pathlib import Path
import subprocess
import time

from pair_report import PINS,sha
from pair_matrix import parse
from verify import require

FIELDS="tick pairs hints raw unique retained ns workspace max_raw large".split()

def read(path):
    rows=[]
    for line in path.read_text().splitlines():
        r=dict(zip(FIELDS,map(int,line.split()),strict=True))
        require(min(r.values())>=0 and r["tick"]==len(rows)+1 and r["pairs"]>=r["hints"]
                and r["raw"]>=r["unique"]>=r["retained"],"frame counts")
        rows.append(r)
    require(len(rows)==360 and sum(r["pairs"] for r in rows)==52337 and
            sum(r["raw"] for r in rows)==6157251,"wrong tape size")
    return rows


def compare(ref,trial):
    for a,b in zip(ref,trial,strict=True):
        require(all(a[k]==b[k] for k in FIELDS if k not in ("ns","workspace")),"work mismatch")


def prepare(d,tape,modes):
    require(all(sha(tape/(k+".bin"))==v for k,v in PINS.items()),"wrong tape")
    ref=read(d/modes[0]/"verify.out")
    for trial,recorded in zip(ref,parse(tape.parent/"raw.out"),strict=True):
        require(trial["pairs"]==recorded["narrowphase_sdf_pair_calls"] and trial["raw"]==recorded["raw_sdf"],
                "R5A replay mismatch")
    for name in modes:
        compare(ref,read(d/name/"verify.out"))
        require(sha(d/name/"challenge.bin")=="f1697289cca35fabc109d66d1dda78e95b124d1dc1c1f7fe909f20e08495b6c3",
                "transfer case differs")
    return ref


def measure(d,tape,modes,repeats):
    prepare(d,tape,modes)
    with (d/"serial.log").open("x") as log:
        for n in range(2*repeats):
            for name in (modes if n%2==0 else reversed(modes)):
                start=time.monotonic()
                dt=datetime.now(timezone.utc).isoformat()
                with (d/name/f"m{n+1}.out").open("x") as out:
                    subprocess.run([d/name/"reduce",tape],stdout=out,check=True)
                print(dt,name,n+1,round(time.monotonic()-start,4),file=log,flush=True)


def summary(d,tape,modes,repeats):
    ref=prepare(d,tape,modes)
    out={}
    for name in modes:
        samples=[]
        for n in range(2*repeats):
            trial=read(d/name/f"m{n+1}.out")
            compare(ref,trial)
            samples.append(dict(all=sum(v["ns"] for v in trial),crowded=sum(v["ns"] for v in trial[35:65]),
                                workspace=max(v["workspace"] for v in trial)))
        controls=out[modes[0]]["samples"] if out else samples
        record={}
        for field in ["all","crowded"]:
            ratios=[a[field]/b[field] for a,b in zip(samples,controls,strict=True)]
            record[field]=dict(median_s=round(statistics.median(s[field] for s in samples)/1e9,7),
                               paired_ratio=round(statistics.median(ratios),6),wins=sum(q<1 for q in ratios),
                               range_ratio=[round(v,6) for v in (min(ratios),max(ratios))])
        out[name]=dict(binary_sha256=sha(d/name/"reduce"),samples=samples,summary=record)
    counts={k:sum(q[k] for q in ref) for k in ("pairs","hints","raw","unique","retained","large")}
    counts["max_raw"]=max(q["max_raw"] for q in ref)
    print(json.dumps(dict(scope="Isolated SDF manifold only. Times in ns unless otherwise stated. No floor or World.",
                          order=modes,repeats=repeats,counts=counts,results=out),indent=2,allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=["measure","summary"])
    p.add_argument("root",type=Path)
    p.add_argument("modes",nargs="+")
    p.add_argument("--tape",type=Path,default=Path("build/r5/export"))
    p.add_argument("--repeats",type=int,default=4)
    a=p.parse_args()
    (measure if a.action=="measure" else summary)(a.root,a.tape,a.modes,a.repeats)
