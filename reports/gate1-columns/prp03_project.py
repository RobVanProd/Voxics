#!/usr/bin/env python3
"""Verify, summarize and retain the counterexamples, not only the wins."""
import argparse
from collections import Counter
import csv
from hashlib import sha256
import json
import math
from pathlib import Path
from statistics import median


def check(test,why):
    if not test:
        raise ValueError(why)


def stats(rows):
    out={"count":len(rows),"status":dict(Counter(r["status"] for r in rows)),
         "scratch":max(int(x["scratch"]) for x in rows),"first":[int(rows[0][i]) for i in ("t","s")]}
    for variant in ("old","new"):
        def col(name):
            return [float(row[variant+"_"+name]) for row in rows]
        check(all(math.isfinite(v) for k in ("balance","cone","work","normal","speed","spin","side","slip")
                  for v in col(k)) and max(col("balance"))<1e-8 and max(col("cone"))<1e-8, "bad result")
        out[variant]=dict(positive_work=sum(w>1e-10 for w in col("work")),
                          max_balance=max(col("balance")),max_cone=max(col("cone")),
                          max_slip_work=max(col("slip")),max_speed=max(col("speed")),
                          max_spin=max(col("spin")),max_violation=max(col("normal")),
                          median_violation=median(col("normal")),linked_normal_sum=sum(col("side")),
                          linear_above=sum(v>.05 for v in col("speed")),
                          spin_above=sum(v>.05 for v in col("spin")))
    return out


def report(path):
    with path.open() as f:
        rows=list(csv.DictReader(f))
    impact=[r for r in rows if r["mode"]!="linked"]
    check(Counter(r["mode"] for r in impact)=={"alert":4,"control":3}, "unexpected impact scope")
    check(all(r["status"]=="0" for r in impact), "impact solve")
    linked=[r for r in rows if r["mode"]=="linked"]
    check(len(linked)==6074 and all(r["status"] in ("0","3") for r in linked), "linked scope")
    for case in linked:
        if case["status"]=="3":
            check(all(v==case["new_"+k[4:]] for k,v in case.items() if k.startswith("old_")), "fallback")
    out={"csv":sha256(path.read_bytes()).hexdigest(),"impact":impact,"all":stats(linked),"linked":{}}
    for label in sorted(set(r["label"] for r in linked)):
        live=[r for r in linked if label==r["label"]]
        out["linked"][label]=stats(live)
        if label in ("i4","i7"):
            key="187" if label=="i7" else "208"
            subset=[r for r in live if key in r["ids"].split(".")]
            for lo,hi in ((1,119),(120,239),(240,360)):
                out["linked"][label+"-"+key+"-"+str(lo)]=stats([r for r in subset if lo<=int(r["t"])<=hi])
    print(json.dumps(out,sort_keys=True,indent=2,allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("csv",type=Path)
    report(p.parse_args().csv)
