#!/usr/bin/env python3
"""Measure frozen discovery batches separately from changing dynamics and the rest of a tick."""
import argparse
from datetime import datetime,timezone
from pathlib import Path
import statistics as st
import time
import subprocess
import json
import math

from pair_capture import FLAGS,ROOT,HERE,require
from pair_matrix import parse
from pair_report import PINS,sha

FIELDS="pass workers tick groups pairs sdf plane sum_sdf sum_plane wall cpu longest slots rows candidates field tiles projection".split()
SEQUENCE=[1,8,4,2,2,4,8,1]


def build(d,variants):
    d.mkdir(parents=True)
    text=(HERE/"pair_replay.cpp").read_text()
    (d/"batch.hpp").write_text(text[:text.index("struct Figures {")]+"}\n")
    subprocess.run([*FLAGS,"-I"+str(d),"-c",HERE/"dispatch_replay.cpp","-o",d/"dispatch.o"],check=True,cwd=ROOT)
    for mode in variants:
        path=mode.resolve()
        name="stock" if mode==Path("build") else mode.name
        dest=d/name
        dest.mkdir()
        objects=[path/(s+".o") for s in ("collision","manifold")]
        rest=["build/"+s+".o" for s in ("brickmap","plane","world","narrowphase_executor")]
        subprocess.run(["c++","-pthread",d/"dispatch.o",*objects,*rest,"-o",dest/"run"],check=True,cwd=ROOT)
        (dest/"objects.json").write_text(json.dumps({o.name:sha(o) for o in objects},indent=2)+"\n")


def run(d,tape,modes):
    require(sha(tape/"calls.bin")==PINS["calls"],"wrong tape")
    with (d/"runs.log").open("x") as log:
        for r,order in ((0,modes),(1,list(reversed(modes)))):
            for name in order:
                folder=d/name
                start=datetime.now(timezone.utc).isoformat()
                t=time.monotonic()
                with (folder/f"passes{r}.out").open("x") as f:
                    subprocess.run([folder/"run",tape,*map(str,SEQUENCE)],stdout=f,check=True)
                print(start,name,r,round(time.monotonic()-t,3),file=log,flush=True)


def parse_batch(path,source,unchanged):
    result=[[] for _ in SEQUENCE]
    prior=unchanged.copy()
    for i,line in enumerate(path.read_text().splitlines()):
        r=dict(zip(FIELDS,map(int,line.split()),strict=True))
        k,t=divmod(i,360)
        require((r["pass"],r["workers"],r["tick"])==(k+1,SEQUENCE[k],t+1),"sequence")
        s=source[t]
        require(0<=r["groups"]<=4 and r["pairs"]==r["sdf"]+r["plane"]
                and r["sdf"]==s["narrowphase_sdf_pair_calls"] and r["plane"]==s["narrowphase_plane_pair_calls"]
                and r["rows"]==s["retained"] and r["candidates"]==s["raw_sdf"]+s["raw_plane"]
                and 0<=r["longest"]<=r["wall"] and (r["wall"]>0)==(r["pairs"]>0),"batch invariant")
        w=tuple(r[q] for q in ("field","tiles","projection","groups","slots"))
        if t in prior:
            require(w==prior[t],"work changed across workers")
        else:
            prior[t]=w
        result[k].append(r)
    require(all(len(x)==360 for x in result),"missing ticks")
    unchanged.update(prior)
    return result


def stats(rows):
    x=sorted(r["wall"] for r in rows)
    def quant(q):
        return x[math.ceil(q*len(x))-1]
    total=sum(x)
    return dict(mean=round(st.mean(x)/1e6,6),median=round(st.median(x)/1e6,6),
                p95=round(quant(.95)/1e6,6),p99=round(quant(.99)/1e6,6),maximum=round(max(x)/1e6,6),
                misses=sum(v>=4500000 for v in x),mean_busy_cores=round(sum(r["cpu"] for r in rows)/total,4),
                mean_pair_lanes=round(sum(r["sum_sdf"]+r["sum_plane"] for r in rows)/total,4))


def report(d,tape,modes):
    require(sha(tape/"calls.bin")==PINS["calls"],"wrong tape")
    source=parse(tape.parent/"raw.out")
    results={}
    for name in modes:
        folder=d/name
        work={}
        runs=[]
        for k in range(2):
            sets=parse_batch(folder/f"passes{k}.out",source,work)
            runs.extend(zip(SEQUENCE,sets,strict=True))
        by_thread={}
        for workers in (1,2,4,8):
            profiles=[rows for n,rows in runs if n==workers]
            record={}
            for label,first,last in [("all",1,360),("active_window",1,140),("crowded",36,65)]:
                v=[stats(q[first-1:last]) for q in profiles]
                record[label]=dict(medians={k:round(st.median(s[k] for s in v),6) for k in v[0]},
                                   observed_mean=[x["mean"] for x in v],
                                   largest=max(x["maximum"] for x in v),
                                   most_misses=max(x["misses"] for x in v),
                                   worst_tick=max((r for q in profiles for r in q[first-1:last]),
                                                  key=lambda r:r["wall"])["tick"])
            by_thread[workers]=record
        dotted={k:sum(a[i] for a in work.values()) for i,k in enumerate(["field","tiles","projection","groups"])}
        dotted["peak_slots"]=max(a[4] for a in work.values())
        single=by_thread[1]["crowded"]["medians"]["mean"]
        multi=by_thread[8]["crowded"]["medians"]["mean"]
        results[name]=dict(objects=json.loads((folder/"objects.json").read_text()),binary=sha(folder/"run"),
                           output_sha256=[sha(folder/f"passes{k}.out") for k in range(2)],
                           work=dotted,crowded_speedup=round(single/multi,5),
                           crowded_serial_div_8_ms=round(single/8,6),profiles=by_thread)
    reference=results[modes[0]]["profiles"][8]
    for name,z in results.items():
        q=z["profiles"][8]
        z["paired_median_8w_mean_ratios_vs_first"]={}
        for label in q:
            a=q[label]["observed_mean"]
            b=reference[label]["observed_mean"]
            z["paired_median_8w_mean_ratios_vs_first"][label]=dict(
                    median=round(st.median(i/j for i,j in zip(a,b)),6),wins=sum(i<j for i,j in zip(a,b)))
    if "combo" in results:
        for name,z in results.items():
            q=z["profiles"][8]
            z["paired_median_8w_mean_ratios_vs_generic"]={}
            for label in q:
                a=q[label]["observed_mean"]
                b=results["combo"]["profiles"][8][label]["observed_mean"]
                z["paired_median_8w_mean_ratios_vs_generic"][label]=dict(
                        median=round(st.median(i/j for i,j in zip(a,b)),6),wins=sum(i<j for i,j in zip(a,b)))
    print(json.dumps(dict(scope="Detached timed batches including vector initialization and dispatch only. ms, nearest-rank tails.",
                          calls_sha256=PINS["calls"],sequence=SEQUENCE,order_then_reversed=modes,
                          variants=results),indent=2,allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=["build","measure","summary"])
    p.add_argument("d",type=Path)
    p.add_argument("variants",nargs="+")
    p.add_argument("--tape",type=Path,default=Path("build/r5/export"))
    a=p.parse_args()
    if a.action=="build":
        build(a.d.resolve(),list(map(Path,a.variants)))
    else:
        (run if a.action=="measure" else report)(a.d,a.tape,a.variants)
