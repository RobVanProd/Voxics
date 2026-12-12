#!/usr/bin/env python3
"""Serial AB...BA detached timing, with frozen raw-witness and per-tick work checks."""
import argparse
from collections import Counter
from datetime import datetime, timezone
import json
from pathlib import Path
import time
import subprocess

from pair_report import FIELDS, PINS, sha
from verify import require

def matrix(root, tape, order, repeat):
    require(all(sha(tape/(k+".bin"))==v for k,v in PINS.items()), "input tapes")
    with (root/"serial.log").open("x") as log:
        for n in range(repeat):
            modes = order if n%2==0 else list(reversed(order))
            for mode in modes:
                target = root/mode
                path = target/("measure"+str(n+1)+".out")
                require((target/"raw.out").is_file(), "measure after raw check")
                start = time.monotonic()
                date = datetime.now(timezone.utc).isoformat()
                with path.open("x") as out:
                    subprocess.run([target/"run",tape,"timed"],stdout=out,check=True)
                print(date,mode,n+1,round(time.monotonic()-start,3),flush=True,file=log)


def parse(path):
    result=[]
    for line in path.read_text().splitlines():
        tag,*data = line.split()
        values = dict(zip(FIELDS,map(int,data),strict=True))
        require(tag=="F" and values["tick"]==len(result)+1 and min(values.values())>=0,"invalid frame")
        require(values["sdf_queries"]==values["full_field_probes"]+values["scalar_field_probes"],"probe count")
        result.append(values)
    require(len(result)==360,"incomplete replay")
    return result


def summary(root, tape, order, repeat):
    require(all(sha(tape/(k+".bin"))==v for k,v in PINS.items()), "input tapes")
    ref = parse(tape.parent/"raw.out")
    result={}
    for mode in order:
        target=root/mode
        expected=parse(target/"raw.out")
        ignored = {"sdf_ns","plane_ns","sdf_queries","full_field_probes","scalar_field_probes",
                   "projection_probes","projection_face_tests","projection_pruned_planes",
                   "projection_pruned_rows","boundary_normal_queries"}
        for r,q in zip(ref,expected):
            require(all(r[k]==q[k] for k in r if k not in ignored), "non-work field changed")
        cost=Counter()
        for row in expected:
            cost.update({k:row[k] for k in ignored if k not in {"sdf_ns","plane_ns"}})
        samples=[]
        for n in range(repeat):
            path=target/("measure"+str(n+1)+".out")
            data=parse(path)
            for r,q in zip(data,expected):
                require(all(r[k]==q[k] for k in r if k not in {"sdf_ns","plane_ns"}), "unstable work")
            samples.append({k:sum(r[k] for r in data) for k in ("sdf_ns","plane_ns")})
        result[mode]=dict(samples=samples,actual_work=cost,raw_output_sha256=sha(target/"raw.out"),
                          binary_sha256=sha(target/"run"))
    for mode,item in result.items():
        item["sdf_fraction_vs_reference"]=[round(q["sdf_ns"]/r["sdf_ns"],6)
                                   for q,r in zip(item["samples"],result[order[0]]["samples"])]
    print(json.dumps(dict(order_then_reversed=order,repeat=repeat,results=result,
                     scope="One-worker detached calls only. Counters reflect executed probes. Timers exclude tape and setup."),
                     indent=2,sort_keys=True,allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=["measure","summary"])
    p.add_argument("root", type=Path)
    p.add_argument("tape", type=Path)
    p.add_argument("order", nargs="+")
    p.add_argument("--repeat",type=int,default=2)
    a=p.parse_args()
    (matrix if a.action=="measure" else summary)(a.root,a.tape,a.order,a.repeat)
