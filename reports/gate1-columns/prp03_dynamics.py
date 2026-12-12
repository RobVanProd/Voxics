#!/usr/bin/env python3
"""Re-read passive A tapes, bind them to the direct CLI, and compare against P1 work."""
from argparse import ArgumentParser
from hashlib import sha256
import json
from pathlib import Path

from fixed_runs import ROOT, require
from prp03_live import collect
from prp03_passive import alerts, linkage, state_hash


def streamed(path):
    h=sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda:f.read(1<<20),b""):
            h.update(chunk)
    return h.hexdigest()


def analyze(folder,outputs):
    prior=json.loads((ROOT/"reports/prp03/physics/p1.json").read_text())
    results={}
    for name in ("i1","i5","i4","i7","i4-awake","i7-awake"):
        key=name.removesuffix("-awake")
        raw,trace=folder/(name+".tape"),folder/(name+".trace")
        direct,hist=collect(outputs,key,4,"rub",name!=key,True,run=False)
        require(state_hash(trace)==direct["states"],"trace digest "+name)
        lines=[line.split(",") for line in trace.read_text().splitlines()]
        require([r[1] if r[0]=="I" else r[2] for r in lines if r[0] in ("I","H")]==hist,
                "direct CLI differs "+name)
        result=dict(states=direct["states"],tape=streamed(raw))
        results[name]=result
        if key in ("i1","i5"):
            stage=[r for r in lines if r[0]=="D"]
            targets={"i1":[113,149],"i5":[137,173]}
            require(len(stage)==2 and [r[1] for r in stage]==["0","1"] and
                    all(sorted(map(int,r[2:4]))==targets[key] for r in stage)
                    and float(stage[1][4])==direct["peaks"]["sat"][0],"peak binding "+key)
            result["peak_34_3_m"]=dict(pair=targets[key],integrated=float(stage[0][4]),
                                     corrected=float(stage[1][4]))
            result["impact"]=alerts(raw,key)
            require(result["impact"]["census"]["alerts"]==direct["linked"]["alert_accepts"],
                    "detector differs from admission "+key)
        else:
            response=linkage(raw,name)
            result["linked"]=response
            upstream=prior[name]["linked"]
            critical="208/214" if key=="i4" else "187/193"
            require(upstream["roots"]==response["roots"] and
                    upstream["first_positive"][critical]==response["first_positive"][critical],
                    "critical side link absent or changed "+name)
            result["old_tail"]=upstream["windows"]["301-360"]
    return results


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("outputs",type=Path)
    a=p.parse_args()
    print(json.dumps(analyze(a.folder,a.outputs),sort_keys=True,indent=2,allow_nan=False))
