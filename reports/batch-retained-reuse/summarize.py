"""Audit paired exact native batches and actual per-slot source reuse."""
import csv
import math
import statistics as st
import sys
from collections import defaultdict

cases=("both","mixed")
ident=("pre_hash","end_hash","source1","source2","child4","child5","stock_substeps")
def read(path,modes,expected):
    rows=defaultdict(dict)
    with open(path) as src:
        for row in csv.DictReader(src):
            k=row["fixture"],row["policy"]; n=int(row["round"])
            assert k[0] in cases and k[1] in modes and n not in rows[k],row
            fingerprint=tuple(row[x] for x in ident)
            assert expected.setdefault(k[0],fingerprint)==fingerprint,("native change",row)
            rows[k][n]={k:int(v) for k,v in row.items() if k not in ("fixture","policy")}
    return rows

def timing(rows):
    values=sorted(x["batch_ns"] for x in rows.values())
    return st.median(values)/1e6,values[math.ceil(.95*len(values))-1]/1e6

def main():
    if len(sys.argv) not in (3,4):
        raise SystemExit("usage: summarize.py PAIRED.csv PAIRED-WORK.csv [PRECODE-BASELINE.csv]")
    expected={}
    raw=read(sys.argv[1],("legacy","reuse"),expected)
    work=read(sys.argv[2],("legacy","reuse"),expected)
    baseline=read(sys.argv[3],("legacy",),expected) if len(sys.argv)==4 else None
    print("fixture,pairs,prior_median_ms,reuse_median_ms,prior_sample_p95_ms,reuse_sample_p95_ms,"
          "median_paired_reduction_pct,r1_old_evals,r1_reuse_evals,r1_copied,r2_old_evals,r2_reuse_evals,"
          "r2_copied,c4_evals_both,c5_evals_both")
    for case in cases:
        a,b=raw[case,"legacy"],raw[case,"reuse"]; c,d=work[case,"legacy"],work[case,"reuse"]
        assert len(a)>=12 and set(a)==set(b)==set(c)==set(d)
        if baseline is not None:assert len(baseline[case,"legacy"])>=12
        counts=[]
        for i,x in c.items():
            y=d[i]
            assert 2<=x["workers"]<=4 and 2<=y["workers"]<=4 and x["stock_substeps"]==y["stock_substeps"]==4
            for part in ("r1","r2","c4","c5"):
                assert x[part+"_old"]==x[part+"_copy"]==0 and x[part+"_calls"]>0 and y[part+"_calls"]>0
            assert y["r1_old"]==y["r2_old"]==1
            for child in ("c4","c5"):
                assert y[child+"_old"]==y[child+"_copy"]==0 and x[child+"_calls"]==y[child+"_calls"]
            assert y["r1_copy"]>0 and x["r1_calls"]>y["r1_calls"]
            if case=="both":
                assert y["r2_copy"]>0 and x["r2_calls"]>y["r2_calls"]
            else:
                assert y["r2_copy"]==0 and x["r2_calls"]==y["r2_calls"]
            counts.append((x["r1_calls"],y["r1_calls"],y["r1_copy"],x["r2_calls"],y["r2_calls"],y["r2_copy"],
                           x["c4_calls"],x["c5_calls"]))
        assert all(x==counts[0] for x in counts)
        ap,at=timing(a);bp,bt=timing(b)
        paired=st.median(100*(a[i]["batch_ns"]-b[i]["batch_ns"])/a[i]["batch_ns"] for i in a)
        print(f"{case},{len(a)},{ap:.6f},{bp:.6f},{at:.6f},{bt:.6f},{paired:.6f},"+",".join(map(str,counts[0])))

if __name__=="__main__":
    main()
