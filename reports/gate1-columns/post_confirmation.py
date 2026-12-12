#!/usr/bin/env python3
"""Confirm the selected history across two timing windows before adoption."""
from pathlib import Path
from statistics import median
import argparse
import json
from verify import require


def compare(first,second):
    a,b=[json.loads(path.read_text()) for path in (first,second)]
    require(a["trace_sha256"]==b["trace_sha256"] and a["tape_sha256"]==b["tape_sha256"]
            and a["repeat"]==b["repeat"]==6,"different inputs")
    for mode in ("flat","hybrid"):
        require(a["results"][mode]["binary_sha256"]==b["results"][mode]["binary_sha256"],"different build")
    for n in ("1","2","4","8"):
        ratios=[]
        for t in [a,b]:
            def data(k):
                return t["results"][k][n]["crowded"]["paired_rollup_ns"]
            ratios.extend(x/y for x,y in zip(data("flat"),data("hybrid"),strict=True))
        require(len(ratios)==12,"missing pairs")
        print(n,round(median(ratios),6),sum(x<1 for x in ratios),round(min(ratios),6),round(max(ratios),6))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("old",type=Path)
    p.add_argument("new",type=Path)
    args=p.parse_args()
    compare(args.old,args.new)
