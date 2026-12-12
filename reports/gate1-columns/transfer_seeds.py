#!/usr/bin/env python3
"""Preregistered secondary-seed physical challenge, not the official gate."""
import argparse
from pathlib import Path
import csv
import json
import subprocess
import sys
import math
import hashlib
import shutil
from pair_capture import ROOT,require
from pair_report import sha

def seed(i):
    return int.from_bytes(hashlib.sha256(("Voxics/PRP-02/R6F/"+str(i)).encode("ascii")).digest()[:4],"big")

SEEDS=[seed(i) for i in range(8)]
MODES=("stock","horizon")
EXT=(".json",".manifest.json",".log",".csv","-peak-sat.json","-peak-floor.json")
SOURCE=("include/voxics/world.hpp","src/world.cpp","src/collision.cpp","apps/gate1_bench.cpp")

def label(i,mode,n):
    return f"prp02-r6f-{i}-{mode}-{n}"

def execute(d,i,mode,n):
    prefix=label(i,mode,n)
    out=d/prefix
    manifest=d/(prefix+".manifest.json")
    if manifest.exists():
        print(prefix,"existing manifest, not overwritten",flush=True)
        return
    for ext in EXT:
        require(not (d/(prefix+ext)).exists() and not (ROOT/"reports"/(prefix+ext)).exists(),
                "partial files exist already")
    command=[sys.executable,"scripts/run_gate.py","--label",prefix,"--threads",str(n),"--seed",str(SEEDS[i])]
    if mode=="horizon":command+=["--research-load-horizon"]
    with (d/(prefix+".stdout")).open("x") as f:
        ret=subprocess.run(command,cwd=ROOT,stdout=f,stderr=subprocess.STDOUT).returncode
    require(ret in (0,1,2),"runner infrastructure failure")
    for ext in (".json",".log",".csv","-peak-sat.json","-peak-floor.json",".manifest.json"):
        source=ROOT/"reports"/(prefix+ext)
        if source.is_file():shutil.move(source,d/(prefix+ext))
    item=json.loads(manifest.read_text())
    require(item["exit_code"]==ret and item["binary_sha256"]==sha(ROOT/"build/gate1_bench"),"binary")
    print(prefix,ret,item["end_utc"],item["wall_s"],flush=True)

def run(d,repeat):
    d.mkdir(parents=True,exist_ok=True)
    cases=range(len(SEEDS))
    if repeat:
        cases=(select(d),)
    n=4 if repeat else 8
    for i in cases:
        for mode in MODES if i%2==0 else reversed(MODES):
            execute(d,i,mode,n)

def get(d,i,mode,n):
    prefix=label(i,mode,n)
    path=lambda ext:d/(prefix+ext)
    meta=json.loads(path(".manifest.json").read_text())
    cmd=meta["command"]
    require(meta["label"]==prefix and meta["substeps"]==4 and meta["threads_including_caller"]==n
            and meta["fixture"]=="infinite-plane-v2" and cmd[cmd.index("--count")+1]=="216"
            and cmd[cmd.index("--frames")+1]=="360" and cmd[cmd.index("--seed")+1]==str(SEEDS[i])
            and ("--research-load-horizon" in cmd)==(mode=="horizon"),"run metadata")
    rec=dict(start_utc=meta["start_utc"],wall_s=round(meta["wall_s"],3),exit=meta["exit_code"],
             guard=False,physical=False,manifest=sha(path(".manifest.json")))
    if not path(".json").is_file():
        require(meta["exit_code"]==2,"missing result")
        rec["failure"]=path(".log").read_text().strip()[-300:]
        return rec,[]
    a=json.loads(path(".json").read_text())
    require(a["threads"]==n and a["substeps"]==4 and a["fixture"]=="infinite-plane-v2"
           and a["seed"]==SEEDS[i] and a["sleep_enabled"] and bool(a.get("research_load_horizon",False))==(mode=="horizon"),
           "run settings")
    with path(".csv").open() as f:
        rows=list(csv.DictReader(f))
    require(len(rows)==a["completed_ticks"] and all(int(r["tick"])==j for j,r in enumerate(rows,1)),
            "missing or disordered ticks")
    rec.update(completed=len(rows),complete=a["complete"],csv=sha(path(".csv")),summary=sha(path(".json")))
    hashes=[int(a["initial_state_hash"])]+[int(r["state_hash"]) for r in rows]
    rec["trajectory"]=hashlib.sha256(b"".join(v.to_bytes(8,"little") for v in hashes)).hexdigest()
    if not a["complete"]:
        rec["failure"]=a.get("fault","partial run")
        return rec,hashes
    require(len(rows)==360 and a["bodies"]==216 and a["velocity_iterations"]==4
           and a["position_iterations"]==2 and a["position_correction_cap_m"]==.005
           and a["position_surface_motion_cap_m"]==.005 and a["position_relaxation"]==.25
           and a["penetration_slop_m"]==.0015 and a["contact_margin_voxels"]==.05
           and a["max_motion_voxels_per_substep"]==2 and a["friction"]==.7 and a["restitution"]==0
           and abs(a["fixed_dt_s"]-1/60)<1e-12,"physical controls")
    def peak(field,key):
        largest=max(float(r[field]) for r in rows)
        require(math.isclose(largest,a[key],abs_tol=1e-10,rel_tol=1e-10),"monitor "+key)
        return largest
    sat=peak("oracle_max_overlap_m","max_independent_voxel_overlap_m")
    floor=peak("floor_intrusion_m","max_floor_penetration_m")
    solver=peak("max_penetration_m","max_contact_penetration_m")
    actual=peak("max_actual_motion_ratio","max_actual_motion_ratio")
    sleepers=[int(r["sleeping"]) for r in rows]
    first=next((i for i,v in enumerate(sleepers,1) if v==216),0)
    sleep=bool(first and first<=300 and min(sleepers[first-1:])==216)
    require(a["sleeping_at_300"]==sleepers[299] and a["final_sleeping"]==sleepers[-1]
           and a["sleeping_pass"]==sleep,"sleep monitor")
    penetration=max(sat,floor,solver)<=.025
    require(penetration==a["penetration_pass"],"penetration monitor")
    geometry=all(int(r["geometry_refreshes"])==4 and
        all(int(r[k])==0 for k in ("analytic_refresh_queries","candidate_refresh_passes",
                                   "position_sdf_queries","final_sdf_queries")) for r in rows)
    motion=all(int(r["position_correction_caps_ok"])==1 for r in rows) and actual<=2+1e-12
    hits=sum(int(r["warm_hits"]) for r in rows)
    total=sum(int(r["total_contact_rows"]) for r in rows)
    guard=(a["all_state_finite"] and not a["floor_tunneling_detected"] and a["architecture_pass"]
           and a["containment_pass"] and a["position_correction_caps_pass"] and geometry and motion
           and a["max_dynamic_impulse_pairs"]>0 and a["reset_exact"] and a["replay_bit_identical"]
           and a["replay_compared_ticks"]==360)
    rec.update(guard=guard,physical=bool(guard and sleep and penetration),
               sat_mm=round(1000*sat,8),peak_tick=a["max_independent_voxel_overlap_tick"],
               peak_pair=[a["max_independent_voxel_overlap_body_a"],a["max_independent_voxel_overlap_body_b"]],
               floor_mm=round(1000*floor,8),solver_mm=round(1000*solver,8),motion_voxels=round(actual,8),
               sleep=sleep,first_sleep_tick=first,sleep300=sleepers[299],sleep360=sleepers[-1],
               penetration=penetration,rows=total,warm=hits,overruns=a["total_discovery_envelope_exceedances"])
    if mode=="horizon":
        blocks=a["research_contact_blocks"]
        rec["jobs"]={k:blocks[k] for k in ("impact_trials","impact_accepts","load_trials",
                                "load_accepts","exhausted","capacity","invalid")}
    return rec,hashes

def select(d):
    options=[get(d,i,"horizon",8)[0] for i in range(len(SEEDS))]
    usable=[i for i,r in enumerate(options) if r.get("complete")]
    require(usable,"no complete alternative to challenge")
    fail=[i for i in usable if options[i]["sat_mm"]>25]
    if fail:return max(fail,key=lambda i:options[i]["sat_mm"])
    return min(usable,key=lambda i:options[i]["sleep300"])

def check(d):
    runs={}
    finger=[]
    for n,indices in ((8,range(8)),(4,[select(d)])):
        current=runs[n]={}
        for i in indices:
            results=current[i]={}
            for mode in MODES:
                meta=json.loads((d/(label(i,mode,n)+".manifest.json")).read_text())
                finger.append((meta["binary_sha256"],meta["source_sha256"],meta["build_flags"]))
                rec,series=get(d,i,mode,n)
                results[mode]=rec
                if n==4:
                    prior,reference=get(d,i,mode,8)
                    require(len(series)==361 and series==reference,"hash history unequal")
                    for tick in range(361):
                        wrong=series.copy()
                        wrong[tick]^=1<<(tick%64)
                        require(wrong!=reference,"wrong bit survived")
                    for k in ("sat_mm","solver_mm","floor_mm","sleep","sleep300","sleep360","warm","rows",
                              "physical","jobs","trajectory"):
                        require(prior.get(k)==rec.get(k),"cross-count outcome "+k)
    require(all(v==finger[0] for v in finger),"build mismatch")
    stats={}
    for m in MODES:
        stats[m]={k:sum(bool(q[m].get(k)) for q in runs[8].values())
                  for k in ("complete","guard","penetration","sleep","physical")}
    paired={}
    for k,sign in (("sat_mm",-1),("sleep300",1)):
        deltas=[sign*(v["horizon"][k]-v["stock"][k]) for v in runs[8].values()
                if all(k in v[m] for m in MODES)]
        paired[k]=dict(better=sum(q>0 for q in deltas),same=deltas.count(0),worse=sum(q<0 for q in deltas))
    print(json.dumps(dict(scope="Secondary physical checks only; original R4B binary, no speed or qualification claim.",
        binary=finger[0][0],source={k:finger[0][1][k] for k in SOURCE},
        flags=finger[0][2],seeds=SEEDS,counts=stats,paired=paired,repeat_index=select(d),
        rejected_hash_mutations=722,runs=runs),indent=2,allow_nan=False))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=("run","repeat","check"))
    p.add_argument("folder",type=Path)
    a=p.parse_args()
    if a.action=="check":check(a.folder)
    else:run(a.folder,a.action=="repeat")
