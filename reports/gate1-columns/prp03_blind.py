#!/usr/bin/env python3
"""Post hoc observation only. Never feed a sealed layout back into the solver."""
from argparse import ArgumentParser
from pathlib import Path
import csv
import json
import os
import subprocess

import numpy as np
from fixed_runs import require
from prp03_dynamics import streamed
from prp03_live import collect, CASES
from prp03_passive import QUANTUM, MARGIN, dot, frames, relative

FAILED=("h2","h3","h6","h7")


def capture(d,k):
    trace=d/(k+".trace")
    env={a:b for a,b in os.environ.items() if not a.startswith("P3_")}
    tape=d/(k+".tape")
    require(not tape.exists(),"refuse to overwrite a blind capture")
    env.update(P3_OUT=str(tape),P3_SEED=str(CASES[k]))
    with trace.open("xb") as f:
        subprocess.run([d/"capture","full","4","--research-load-horizon"],env=env,stdout=f,check=True)


def measure(d,folder,k):
    direct,hist=collect(folder,k,8,"rub",False,True,run=False)
    prior,_=collect(folder,k,4,"ref",False,True,run=False)
    require(not direct["physical"] and not prior["physical"] and
            direct["peaks"]["sat"]==prior["peaks"]["sat"],"unexpected blind result")
    trace=d/(k+".trace")
    lines=[line.split(",") for line in trace.read_text().splitlines()]
    require([r[1] if r[0]=="I" else r[2] for r in lines if r[0] in ("I","H")]==hist,"trajectory changed")
    a,b=sorted(direct["peaks"]["pair"])
    depth,tick=direct["peaks"]["sat"]
    result=dict(seed=CASES[k],states=direct["states"],tape=streamed(d/(k+".tape")),peak_tick=tick,
                peak_pair=[a,b],peak_m=depth)
    with (folder/(direct["label"]+".csv")).open() as f:
        ordinary=list(csv.DictReader(f))
    result["peak_window"]={r["tick"]:dict(sat_m=float(r["oracle_max_overlap_m"]),
                anchor_m=float(r["max_penetration_m"]),pair=sorted(int(r["oracle_body_"+e]) for e in "ab"),
                alerts=int(r["prp03_alert_accepts"])) for r in ordinary[tick-3:tick+2]}
    measures=[]
    for t,s,z,r,p in frames(d/(k+".tape")):
        if t==300 and s==3:
            y0=z["yq"].copy()
        if t==360 and s==3:
            y1=z["yq"].copy()
        if t==direct["residual_301_360"]["max_linear_m_s"][1] and s==3:
            speeds=np.linalg.norm(z["vs"],axis=1)
            moving=int(speeds.argmax())
            vmax=float(speeds[moving])
            peak_v=z["vs"][moving].tolist()
        if not tick-2<=t<=tick:
            continue
        pair=p[(p["a"]==a)&(p["b"]==b)]
        rows=r[(r["a"]==a)&(r["b"]==b)]
        sample=dict(t=t,substep=s,kept=len(rows))
        if len(rows):
            require(len(pair)==1 and pair["kept"][0]==len(rows),"pair census")
            v=relative(z["v"],z["w"],rows,a,b)
            vn=dot(v,rows["n"])
            w=int(np.sum((vn>0)&(rows["warm"]>0)))
            c=int(np.sum((vn<0)&(rows["warm"]==0)))
            survey=pair[0]
            sample.update(raw=int(survey["n"]),old_Ns=float(survey["old"]),normal_Ns=float(rows["solved"].sum()),
                          opening_warm=w,closing_cold=c,retained_gap_range_m=[float(survey[e]) for e in ("gaplo","gaphi")],
                          predicted_raw_m=float(survey["raw1"]),predicted_kept_m=float(survey["kept1"]),
                          turnover_warning=bool(w and c and survey["gaphi"]<=0 and survey["raw1"]>QUANTUM
                                                       and survey["kept1"]+MARGIN<=QUANTUM))
        measures.append(sample)
    result["patch"]=measures
    if vmax>0:
        require(np.isclose(vmax,direct["residual_301_360"]["max_linear_m_s"][0],rtol=1e-12,atol=1e-12),
                "speed consistency")
        result["fastest_tail"]=dict(tick=direct["residual_301_360"]["max_linear_m_s"][1],body=moving,
                          speed_m_s=vmax,v_m_s=peak_v,dy_300_to_360_m=float(y1[moving]-y0[moving]))
    return result


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("tapes",type=Path)
    p.add_argument("direct",type=Path)
    p.add_argument("--capture",choices=FAILED)
    a=p.parse_args()
    if a.capture:
        capture(a.tapes.resolve(),a.capture)
    else:
        print(json.dumps({k:measure(a.tapes,a.direct,k) for k in FAILED},
                         indent=2,sort_keys=True,allow_nan=False))
