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
from prp04_live import CASES, collect

CASES9 = ["mandatory", *("i"+str(i) for i in range(len(SEEDS)))]
FRESH = ["c"+str(i)for i in range(8)]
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
                    and m["end_utc"]>=m["start_utc"] and (m["branch"] in ("research/prp04-collision-coverage","HEAD")
                        or (m["branch"]=="" and cost["source"]=="946c0d0dfa4c9ea697b3a0a99e5f078d5a8d0a46"
                            and cost["tree"]=="fd7a4dd5bcb868ea61b8d104d6483a6998429b08"
                            and cost["binary"]=="a46b9bde6ff50300335c79116f44ea270bdf794a5e41ce4858af10af282706d7"))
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
            if key=="mandatory" and n==workers[0] and not awake and r["physical"]:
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
                            tail=r["residual_301_360"],initial=r["initial"],coverage=r["coverage"],first_event=r["first_event"],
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
            r,history=collect(folder,key,n,"cov",False,True,run=False)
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
    p.add_argument("phase",choices=("nine","transfer","fresh","wake"))
    p.add_argument("--mode",choices=("cov","rub"),default="cov")
    p.add_argument("--workers",type=int,nargs="+",choices=WORKERS,default=WORKERS)
    p.add_argument("--awake",action="store_true")
    a=p.parse_args()
    folder=a.folder.resolve()
    if a.phase=="wake":
        output=wakes(folder)
    else:
        cases={"nine":CASES9,"transfer":HOLDOUT,"fresh":FRESH}[a.phase]
        output=matrix(folder,cases,a.awake,a.mode,a.workers)
    print(json.dumps(output,sort_keys=True,separators=(",",":"),allow_nan=False))
