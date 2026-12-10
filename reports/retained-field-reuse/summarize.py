"""Audit exact frozen native receipts and measured prior-brick reuse."""
import csv
import math
import statistics as st
import sys
from collections import defaultdict

sizes=4,12,24
identity=("pre_hash","cut_hash","step_hash","retained_map_hash","detached_map_hash",
          "retained_field_bricks","detached_field_bricks")
def read(path, policies, native):
    data=defaultdict(dict)
    with open(path) as fd:
        for row in csv.DictReader(fd):
            n=int(row["side"]); p=row["policy"]; i=int(row["round"])
            assert n in sizes and p in policies and i not in data[n,p],row
            fingerprint=tuple(row[k] for k in identity)
            assert native.setdefault(n,fingerprint)==fingerprint,("native outcome drift",row)
            data[n,p][i]={k:int(v) for k,v in row.items() if k!="policy"}
    return data

def median(rows,key):
    return st.median(v[key] for v in rows.values())/1e6

def p95(rows,key):
    v=sorted(x[key] for x in rows.values())
    return v[math.ceil(.95*len(v))-1]/1e6

def main():
    if len(sys.argv) not in (3,4):
        raise SystemExit("usage: summarize.py PAIRED.csv PAIRED-WORK.csv [PRECODE-BASELINE.csv]")
    native={}
    time=read(sys.argv[1],("legacy","reuse"),native)
    probe=read(sys.argv[2],("legacy","reuse"),native)
    pre=read(sys.argv[3],("legacy","guard"),native) if len(sys.argv)==4 else None
    print("side,retained_cells,pairs,whole_prior_median_ms,whole_reuse_median_ms,whole_prior_p95_ms,whole_reuse_p95_ms,"
          "median_paired_cut_reduction_pct,retained_prior_median_ms,retained_reuse_median_ms,"
          "retained_bricks,prior_copied_bricks,reuse_copied_bricks,reuse_rebuilt_bricks,"
          "retained_prior_evals,retained_reuse_evals,retained_eval_reduction_pct,detached_evals_both")
    for n in sizes:
        a,b=time[n,"legacy"],time[n,"reuse"]; c,d=probe[n,"legacy"],probe[n,"reuse"]
        assert len(a)>=12 and set(a)==set(b)==set(c)==set(d)
        if pre is not None:
            assert len(pre[n,"legacy"])>=12 and len(pre[n,"guard"])>=12
        trial=[]
        for i in a:
            x,y=c[i],d[i]
            bx,by=x["copied_bricks"],y["copied_bricks"]
            nx,ny=x["rebuilt_bricks"],y["rebuilt_bricks"]
            prior,reused=x["retained_evals"],y["retained_evals"]
            child=x["detached_evals"]
            assert bx==0 and child==y["detached_evals"] and child>0 and prior>=reused>0
            assert bx+nx==by+ny==x["retained_field_bricks"]==y["retained_field_bricks"]
            trial.append((nx,bx,by,ny,prior,reused,child))
        assert all(x==trial[0] for x in trial),"work count drift between reps"
        bricks,bc,rc,rr,prior,reused,child=trial[0]
        paired=st.median(100*(a[i]["cut_ns"]-b[i]["cut_ns"])/a[i]["cut_ns"] for i in a)
        work=100*(prior-reused)/prior
        if n==24:
            assert paired>=15.0 and work>=25.0 and rc>0,"frozen large-case acceptance missed"
        else:
            assert rc==0 and work==0.0,"frozen small/full-influence controls unexpectedly copied nodes"
        start=(n,n**3,len(a))
        times=(median(a,"cut_ns"),median(b,"cut_ns"),p95(a,"cut_ns"),p95(b,"cut_ns"),paired,
               median(c,"retained_ns"),median(d,"retained_ns"))
        finish=(bricks,bc,rc,rr,prior,reused,f"{work:.6f}",child)
        print(",".join(map(str,start))+","+",".join(f"{x:.6f}" for x in times)+","+",".join(map(str,finish)))

if __name__=="__main__":
    main()
