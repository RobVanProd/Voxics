"""Audit native slab observation, exact prior replay and the isolated negative ranking trial."""
import csv
import json
import math
import statistics as st
import sys
from collections import Counter, defaultdict
from pathlib import Path

CASES = ("both", "mixed", "compact", "origin", "offset", "shifted", "flat")
FRAME_NAMES = ("x","y","z","qw","qx","qy","qz","vx","vy","vz","wx","wy","wz",
               "sleeping","timer","corner_floor","linear_K","angular_K","potential","total")
GATES = ("linear","angular","correction_linear","correction_angular","penetration",
         "discovery_penetration","discovery_envelope","unsupported","sleep_disabled")

def csv_data(folder, name):
    with (folder / name).open() as stream:
        return list(csv.DictReader(stream))

def by_id(rows):
    data = defaultdict(list)
    for r in rows:
        data[int(r["id"])].append(r)
    return data

def audit_cli(folder, tape):
    by_tick = defaultdict(dict)
    for row in csv_data(folder, "frames.csv"):
        by_tick[int(row["tick"])][int(row["id"])] = row
    with tape.open() as inp:
        frames = [value for value in map(json.loads, inp) if value["event"]=="frame"]
    assert {v["tick"] for v in frames} == set(by_tick)
    for v in frames:
        for prop in v["moving"]:
            r = by_tick[v["tick"]][prop["id"]]
            assert v["state_hash"] == r["hash"]
            assert prop["sleeping"] == bool(int(r["sleeping"]))
            assert prop["com"] == [float(r[c]) for c in "xyz"]
            assert prop["orientation"] == [float(r[c]) for c in ("qw","qx","qy","qz")]
    return len(frames)

def same_prop(a,b,rebase):
    assert len(a)==len(b)
    for x,y in zip(a,b):
        assert int(x["tick"])==20+int(y["tick"])
        for k in FRAME_NAMES:
            assert x[k]==y[k],(rebase,k,x["tick"],x[k],y[k])

def contact_features(rows,body):
    return {
        (int(r["tick"]),int(r["sub"]),int(r["feature"])):r for r in rows
        if int(r["b"])==body and r["phase"]=="solved"
    }

def first_difference(left,right):
    l=contact_features(left,1);r=contact_features(right,1)
    diff=set(l)^set(r)
    keys=sorted(k for k in set(l)&set(r)
                if [l[k][c] for c in ("separation","normal_impulse")]!=[r[k][c] for c in ("separation","normal_impulse")])
    return {"feature":list(min(diff)) if diff else None, "numeric":list(keys[0]) if keys else None}

def body_result(case,k,frames,sleep,rows,substeps):
    begin=160 if case=="compact" else 400 if case in ("both","mixed") else 380
    late=[x for x in frames if int(x["tick"])>=begin]
    late_g=[x for x in sleep if int(x["tick"])>=begin]
    assert len(late)==len(late_g)
    contacts=[a for a in rows if a["phase"]=="final" and a["kept"]=="1" and int(a["b"])==k]
    late_c=[a for a in contacts if int(a["tick"])>=begin]
    nrm={tuple(float(r[c]) for c in ("nx","ny","nz")) for r in contacts}
    normal=[(v[0],v[1],v[2]) for v in sorted(nrm)]
    assert normal==[(0.,-1.,0.)] and all(float(r["restitution_target"])==0 for r in contacts)
    energies=[float(r["total"]) for r in late]
    if energies:
        delta=[b-a for a,b in zip(energies,energies[1:])]
    else:
        delta=[]
    speed=[float(x["speed"]) for x in late_g]
    angular=[float(x["angular"]) for x in late_g]
    masks=Counter(int(x["mask"]) for x in late_g)
    first_sleep=next((int(x["tick"]) for x in frames if x["sleeping"]=="1"),None)
    K=[float(x["linear_K"])+float(x["angular_K"]) for x in late]
    motion={c:[float(r[c]) for r in late] for c in ("x","y","z")}
    fixed_for_30=False
    if first_sleep is not None:
        remaining=[r for r in frames if int(r["tick"])>=first_sleep]
        if len(remaining)>=30:
            fixed_for_30=all(r["sleeping"]=="1" and
                             all(r[a]==remaining[0][a] for a in ("x","y","z","qw","qx","qy","qz"))
                             for r in remaining)
    stats=defaultdict(dict)
    for r in substeps:
        if int(r["id"])==k and int(r["tick"])>=begin:
            stats[int(r["tick"]),int(r["sub"])][r["phase"]]=r
    changes=[]
    # The tested floating toy payload has known mass 3.0. Isolated narrow
    # bodies and the native slabs have exactly the same packed 12 voxels.
    if case!="compact":
        h=1/240
        for key,v in stats.items():
            a,b=v["before"],v["solved"]
            k_old=float(a["linear_K"])+float(a["angular_K"])
            k_new=float(b["linear_K"])+float(b["angular_K"])
            gravity_delta=1.5*((float(a["vy"])-h)**2-float(a["vy"])**2) if a["sleeping"]=="0" else 0.
            changes.append((key,k_new-k_old-gravity_delta))
    return {
        "first_sleep":first_sleep, "persistent_sleep":fixed_for_30,
        "first_retained_contact":int(contacts[0]["tick"]), "final_tick":int(frames[-1]["tick"]),
        "late_ticks":len(late), "gate_masks":dict(sorted(masks.items())),
        "blocked_gate_ticks":{name:sum(count for mask,count in masks.items() if mask&(1<<i))
                              for i,name in enumerate(GATES)},
        "late_static_supported_ticks":sum(x["supported"]=="1" for x in late_g),
        "max_prior_quiet_timer_s":max(float(x["timer_prior"]) for x in late_g),
        "max_speed":max(speed), "max_angular_speed":max(angular),
        "min_exact_floor_clearance":min(float(x["corner_floor"]) for x in frames),
        "minimum_other_aabb_separation":min(float(x["min_body_aabb_gap"]) for x in frames),
        "late_span":{k:max(v)-min(v) for k,v in motion.items()},
        "late_net":{k:v[-1]-v[0] for k,v in motion.items()},
        "late_spread_energy":[min(energies),max(energies)],
        "late_start_end_energy":[energies[0],energies[-1]],
        "late_positive_energy_ticks":sum(x>1.e-10 for x in delta),
        "late_kinetic_range":[min(K),max(K)],
        "normal":normal,
        "late_positive_impulse_rows":sum(float(x["normal_impulse"])>0 for x in late_c),
        "late_positive_impulse_median":(st.median([float(x["normal_impulse"]) for x in late_c
                                                  if float(x["normal_impulse"])>0])
                                         if any(float(x["normal_impulse"])>0 for x in late_c) else 0),
        "late_solver_excess_kinetic_substeps":sum(x[1]>1.e-10 for x in changes),
    }

def main(path):
    root=Path(path)
    audit={}
    for case,tape in (("both","both"),("mixed","mixed"),("compact","settled")):
        f=root/f"{tape}-reuse-t4.jsonl"
        if f.exists():
            audit[case]={"unchanged_prior_frames":audit_cli(root/case,f)}
        else:
            audit[case]={}
        for prefix in ("","rank-"):
            for name in ("frames.csv","sleep.csv","substeps.csv","contacts.csv"):
                assert (root/f"{prefix}{case}"/name).read_bytes()==(root/f"{prefix}{case}-serial"/name).read_bytes(),(case,prefix,name)
            audit[case]["stock_worker_parity" if not prefix else "rank_worker_parity"]=True
    result={"archived":audit}
    for prefix,key in (("","stock"),("rank-","ranking-only")):
        summary={}
        fs={}
        for case in CASES:
            folder=root/f"{prefix}{case}"
            f=by_id(csv_data(folder,"frames.csv"));g=by_id(csv_data(folder,"sleep.csv"))
            rows=csv_data(folder,"contacts.csv");subs=csv_data(folder,"substeps.csv")
            fs[case]=f
            summary[case]={str(i):body_result(case,i,frames,g[i],rows,subs) for i,frames in f.items()}
        same_prop(fs["both"][4],fs["origin"][1],"origin")
        same_prop(fs["both"][5],fs["offset"][1],"offset")
        summary["single_body_matches_original"]=True
        summary["origin_vs_offset_first_native_row_difference"]=first_difference(
            csv_data(root/f"{prefix}origin","contacts.csv"),csv_data(root/f"{prefix}offset","contacts.csv"))
        result[key]=summary
    print(json.dumps(result,indent=2,allow_nan=False))

if __name__=="__main__":
    main(sys.argv[1])
