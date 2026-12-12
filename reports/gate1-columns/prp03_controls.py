#!/usr/bin/env python3
"""Check complete native outputs, including independent corner reconstruction.
Do not turn a physics or sleep-disabled check into a strict gate pass.
"""
import argparse
import csv
from hashlib import sha256
import json
import math
from pathlib import Path

import fixed_corner
from fixed_runs import EXT, ROOT, SEEDS, require, sha
from live_gate import digest, negative_controls, physical, physical_records
from prp03_live import CASES, collect

CASES9 = ["mandatory", *("i"+str(i) for i in range(len(SEEDS)))]
HOLDOUT = ["h"+str(i) for i in range(8)]
WORKERS = (1,2,4,8)
PUSH = {"mandatory":205, "i4":208, "i7":187, "i5":209}


def equals(common, key, new, err):
    require(common.setdefault(key,new)==new,err)


def sequence(values):
    return sha256(b"".join(int(x).to_bytes(8,"little") for x in values)).hexdigest()


def read(path):
    return json.loads(path.read_text())


def matrix(folder, cases, awake, mode="rub", workers=WORKERS):
    flags = {"mode":mode,"awake":awake,"workers":list(workers)}
    result = {"flags":flags, "oracle":fixed_corner.challenge(),"cases":{},"source":{}}
    cpu=passed=timing=0
    for key in cases:
        record = {"seed":CASES[key],"runs":{}}
        previous=previous_obs=None
        for n in workers:
            r,states=collect(folder,key,n,mode,awake,True,run=False)
            cost=r["cost"]
            label=r["label"]
            def path(ext):
                return folder/(label+ext)
            m=read(path(".manifest.json"))
            a=read(path(".json"))
            require(m["output_sha256"]=={"reports/"+label+e:cost["hashes"][e] for e in EXT[:-1]}
                    and m["end_utc"]>=m["start_utc"] and m["branch"] in ("research/prp03-physics","HEAD")
                    and math.isfinite(r["wall_s"]) and math.isfinite(cost["cpu_s"])
                    and min(r["wall_s"],cost["cpu_s"])>0,"independent provenance "+label)
            for k,v in dict(binary=cost["binary"],git=cost["source"],tree=cost["tree"],
                            objects=m["object_sha256"],flags=m["build_flags"],cpu=a["cpu"],
                            compiler=a["compiler"],observer=m["observer_sha256"],
                            inputs=digest(m["source_sha256"])).items():
                equals(result["source"],k,v,"mixed "+k)
            with path(".csv").open() as fd:
                rows=list(csv.DictReader(fd))
            require(len(states)==361 and sequence(states)==r["states"] and
                all(int(row["narrowphase_threads"])==n and
                    math.isclose(float(row["simulation_s"]),t/60,abs_tol=1.e-12) and
                    int(row["narrowphase_pair_calls"])==int(row["narrowphase_sdf_pair_calls"])+
                        int(row["narrowphase_plane_pair_calls"]) and
                    int(row["sdf_queries"])==int(row["scalar_field_probes"])+int(row["full_field_probes"])
                    for t,row in enumerate(rows,1)),"counts "+label)
            if key=="mandatory" and n==workers[0] and not awake and mode=="rub":
                negative_controls(rows)
                for i in (0,34,300,360):
                    changed=list(states)
                    changed[i]=str(int(states[i])^1)
                    require(sequence(changed)!=r["states"],"mutated history")
                result["mutants_rejected"]=True
            # The comparison itself is exact, not just digest comparison.
            obs=physical_records(rows)
            if previous is not None:
                require(previous==states and previous_obs==obs,"worker divergence "+label)
            previous,previous_obs=states,obs
            checks=physical(rows)
            if awake:
                require(not checks["sleep"] and not a["fixture_eligible"] and not a["pass"]
                        and all(int(row["active"])==216 for row in rows),"unintended sleep")
                checks.pop("sleep")
                checks["late_speed"]=all(x[0]<.05 for x in r["residual_301_360"].values())
            else:
                require(all(checks.values())==r["physical"],"gate vs reader")
            sat,floor=(read(path("-peak-"+name+".json")) for name in ("sat","floor"))
            corners=fixed_corner.pair(sat,floor)
            for snap,metric in ((sat,"sat"),(floor,"floor")):
                d,t=r["peaks"][metric]
                require(d==snap["depth_m"] and t==snap["tick"] and states[t]==snap["state_hash"],
                        "unbound peak "+label)
            for k,v in dict(checks=checks,states=r["states"],observations=digest(obs),
                            corners=corners,peaks=r["peaks"],sleep=r["sleeping"],wakes=r["all_wakes"],
                            tail=r["residual_301_360"],initial=r["initial"],
                            linked={k:v for k,v in r["linked"].items() if "heap" not in k}).items():
                equals(record,k,v,"worker mismatch "+k)
            record["runs"][str(n)]=dict(utc=r["utc"],cpu_s=cost["cpu_s"],wall_s=r["wall_s"],
                   exit=cost["status"],replay=r["replay"],reset_ms=r["reset_ms"],sha256=cost["hashes"],
                   timing_unisolated_ms=r["work"]["times_ms"],over=r["work"]["over_limit"])
            timing+=a["timing_pass"]
            cpu+=cost["cpu_s"]
        passed+=all(record["checks"].values())
        result["cases"][key]=record
    result.update(passed=passed,total=len(cases),timing_passes=timing,cpu_s=round(cpu,6))
    return result


def wakes(folder):
    root=folder/"probes"
    result={"cases":{},"workers":list(WORKERS),"post_tick":360,"delta_v_m_s":[.2,0.,0.]}
    for key,body in PUSH.items():
        case={"body":body,"seed":CASES[key]}
        previous=None
        for n in WORKERS:
            r,history=collect(folder,key,n,"rub",False,True,run=False)
            prefix=root/(key+"-"+str(n))
            seq=prefix.with_suffix(".seq").read_text().splitlines()
            fields=prefix.with_suffix(".log").read_text().split()
            require(len(seq)==482 and seq[:361]==history and seq[361]!=seq[360] and
                    len(fields)==9 and all(math.isfinite(float(x)) for x in fields),"continuation "+key)
            if previous is not None:
                require(previous==(seq,fields),"perturbation parity "+key)
            previous=seq,fields
            woke,dx,rest,contacts,links,sat,anchor,floor,motion=map(float,fields)
            response=dict(woke=int(woke),max_shift_m=dx,first_stable_tick=int(rest),
                          impulse_pairs=int(contacts),linked_seeds=int(links),motion=motion,sat=sat,
                          floor=floor,anchor=anchor,states=sequence(seq),prefix=r["states"])
            require(1<woke<216 and dx>0. and contacts>0 and 361<rest<=480 and motion<=1. and
                    max(sat,anchor,floor)<=.025,"post-perturbation result "+key)
            equals(case,"result",response,"response mismatch")
        result["cases"][key]=case
    return result


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("phase",choices=("nine","awake","transfer","prior","prior-all","disabled","wake"))
    a=p.parse_args()
    folder=a.folder.resolve()
    if a.phase=="wake":
        output=wakes(folder)
    elif a.phase=="disabled":
        output=matrix(folder,CASES9,False,mode="ref",workers=(4,))
        baseline=read(ROOT/"reports/prp03/physics/p0.json")["runs"]
        for k,run in output["cases"].items():
            require(run["states"]==baseline[k]["states"],"disabled trajectory changed "+k)
        output["all_trajectories_match_p0"]=True
    elif a.phase in ("prior","prior-all"):
        output=matrix(folder,HOLDOUT,False,mode="ref",workers=(4,) if a.phase=="prior" else WORKERS)
    else:
        cases=HOLDOUT if a.phase=="transfer" else CASES9
        output=matrix(folder,cases,a.phase=="awake")
    print(json.dumps(output,sort_keys=True,indent=2,allow_nan=False))
