"""Compare mask-incidence C++ witnesses with independent occupied-cell Python."""
from pathlib import Path
import argparse
import csv
import json
import subprocess
import numpy as np
from prp03_live import CASES
from prp04_shapes import Scene,read,require
from prp04_edges import shapes
from fixed_runs import sha

def check(folder,case,rows):
    d={tuple(event['idx']):event for event in rows['observations']}
    unique=set()
    totals=np.zeros(5,dtype=np.int64)
    high=[]
    residual=0.
    negative=0
    out=folder/(case+".checked")
    with out.open() as f:
        for r in csv.reader(f):
            idx=tuple(map(int,r[:4]))
            require(idx not in unique,"duplicate")
            unique.add(idx)
            counts=np.asarray(r[4:9],dtype=np.int64)
            totals+=counts
            event=d.get(idx,dict(closing=0))
            require(counts[4]==event["closing"],"interior edge cardinality")
            if counts[4]:
                p=event["crossing"]
                q=[p["gap_m"],p["vn_m_s"],p["clearance_m"],p["entry_s"],*p["a"],*p["b"],*p["n"]]
                delta=np.max(np.abs(np.asarray(r[9:22],dtype=float)-q))
                residual=max(residual,float(delta))
                require(delta<1.e-10,"witness discrepancy")
                if -float(r[10])/240-float(r[9])>.025:high.append(idx)
                negative+=int(r[22])
    require(high==list(map(tuple,rows["eligible"])) and len(unique)==rows["trace"]["counts"][4],"event identity")
    return dict(examined=len(unique),counts=totals.tolist(),max_abs=residual,negative_sets=negative,
                certified=high,receipt=sha(out))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("baseline_capture",type=Path)
    p.add_argument("binary",type=Path)
    p.add_argument("input",type=Path)
    p.add_argument("--reuse",action="store_true")
    a=p.parse_args()
    data=json.loads(a.input.read_bytes())
    require(CASES.keys()==data.keys(),"case panel")
    matched=[]
    for k in ('h6','h2','h3','i5','i1','h7'):
        scene=Scene(read(a.baseline_capture/(k+'.csv')))
        for i,(h,c) in scene.raw.items():
            size,xyz=shapes(CASES[k])[i]
            require(size==h and sorted(c.tolist())==sorted(xyz.tolist()),"independent occupancy")
            matched.append([k,i])
    subprocess.run([a.binary],check=True)
    for k in CASES:
        if not a.reuse:
            with (a.folder/(k+".csv")).open('rb') as source, (a.folder/(k+".checked")).open('xb') as out:
                subprocess.run([a.binary,str(CASES[k])],stdin=source,stdout=out,check=True)
    report={k:check(a.folder,k,v)for k,v in data.items()}
    print(json.dumps(dict(binary=sha(a.binary),input=sha(a.input),synthetic_cross_sections=15,
                          checked_occupancy=matched,cases=report),sort_keys=True,indent=2))
