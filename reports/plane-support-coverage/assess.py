"""Frozen assessment for the experimental infinite-plane support selector."""
import csv
import json
import math
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"scripts"))
from assess_cycle6 import assess

d = Path(sys.argv[1])
fixtures = ("both","mixed","compact","origin","offset","shifted","flat")
quantities = "x y z qw qx qy qz vx vy vz wx wy wz".split()

def load_case(mode, case, source):
    with (d/source/"frames.csv").open(newline="") as f:
        rows=list(csv.DictReader(f))
    with (d/source/"sleep.csv").open(newline="") as f:
        flags={(int(r["tick"]),int(r["id"])):r for r in csv.DictReader(f)}
    assert rows and flags, (mode,case)
    by_id = {}
    for row in rows:
        by_id.setdefault(int(row["id"]),[]).append(row)
    everything = {}
    all_sleep_ticks = None
    for body, track in by_id.items():
        assert all(math.isfinite(float(r[k])) for r in track for k in quantities+["corner_floor","total"])
        first_sleep = next((int(r["tick"]) for r in track if r["sleeping"]=="1"),None)
        late= [r for r in track if int(r["tick"])>=400]
        if mode=="on":
            assert all(flags[(int(r["tick"]),body)]["supported"]=="1" and
                       all(float(r[k])==0 for k in quantities[-6:])
                       for r in track if r["sleeping"]=="1"), (mode,case,body)
        everything[str(body)] = {
            "first_sleep_tick": first_sleep,
            "max_floor_intrusion": max(0.,-min(float(r["corner_floor"]) for r in track)),
            "min_other_body_aabb_gap": min(float(r["min_body_aabb_gap"]) for r in track),
            "max_late_tick_energy_increase": max([0.]+[float(b["total"])-float(a["total"]) for a,b in zip(late,late[1:])]),
            "end": int(track[-1]["tick"]),
        }
        body_ticks={int(r["tick"]) for r in track if r["sleeping"]=="1"}
        all_sleep_ticks = body_ticks if all_sleep_ticks is None else all_sleep_ticks & body_ticks
    frames={(int(r["tick"]),int(r["id"])):r for r in rows}
    simultaneous = 0
    for tick in range(int(rows[-1]["tick"]),0,-1):
        if tick not in all_sleep_ticks: break
        simultaneous += 1
    if simultaneous:
        latest=int(rows[-1]["tick"])
        for body in by_id:
            final=frames[(latest,body)]
            assert all(frames[(tick,body)][k]==final[k]
                       for tick in range(latest-simultaneous+1,latest+1) for k in quantities[:7]), (mode,case,body)
    return {"bodies":everything,"joint_stable_frames_at_end":simultaneous}, rows

def event_features(path, tick):
    with (d/path/"contacts.csv").open(newline="") as f:
        return sorted(int(r["feature"]) & ((1<<63)-1) for r in csv.DictReader(f)
                      if int(r["tick"])==tick and r["sub"]=="0" and r["phase"]=="warm")

def exercise():
    result={"fixtures":{},"translated":{},"gate":{}}
    paths={}
    for case in fixtures:
        names={"stock":f"stock-{case}","off":f"off-{case}-t4","on1":f"on-{case}-t1","on":f"on-{case}-t4"}
        for a,b in [("off","stock"),("on1","on")]:
            for name in ("contacts","frames","sleep","substeps"):
                assert (d/names[a]/(name+".csv")).read_bytes()==(d/names[b]/(name+".csv")).read_bytes(),(case,name,a,b)
        stock,_=load_case("stock",case,names["stock"])
        on,paths[case]=load_case("on",case,names["on"])
        result["fixtures"][case]={"stock":stock, "on":on}
    origin=paths["origin"]
    for name in ("offset","shifted"):
        result["translated"][name]={k:max(abs(float(a[k])-(float(b[k])-(5 if k=="x" else 0)))
                                           for a,b in zip(origin,paths[name])) for k in quantities}
    result["first_discovery_focus"]={case:{mode: event_features(f"{mode}-{case}"+("-t4" if mode=="on" else ""),154)
                                           for mode in ("stock","on")} for case in ("origin","offset")}
    for n,ref in [("stock-t4",None),("off-t4","stock-t4"),("on-t4","on-t1"),("on-t1",None)]:
        a=assess(d/("gate-"+n),d/("gate-"+ref+".csv") if ref else None)
        result["gate"][n]={ k:a[k] for k in
           ("provisional_correctness_pass","timing_max_lt_4_5_ms","historical_strict_gate_pass","checks",
            "completed_ticks","max_sat_m_full_precision","max_floor_m_full_precision","sleeping_at_5s","sleeping_at_6s",
            "reference_comparison") }
        if a["reference_comparison"]:
            del result["gate"][n]["reference_comparison"]["file"]
            del result["gate"][n]["reference_comparison"]["sha256"]
    o = result["gate"]["on-t4"]
    b = result["gate"]["stock-t4"]
    times = {"origin":580,"offset":580,"shifted":580,"flat":192,"compact":134,"both":571,"mixed":571}
    result["criteria"] = {
        "original_toy_deadlines_and_joint_sleep": all(
            f["on"]["joint_stable_frames_at_end"] >= 30 and all(
                a["first_sleep_tick"] is not None and a["first_sleep_tick"]<=times[c]
                for a in f["on"]["bodies"].values())
            for c,f in result["fixtures"].items()),
        "same_sleep_tick_in_translated_controls": all(
            result["fixtures"][c]["on"]["bodies"]["1"]["first_sleep_tick"]==
            result["fixtures"]["origin"]["on"]["bodies"]["1"]["first_sleep_tick"] for c in ("offset","shifted")),
        "translated_pose_and_velocity_within_bound": max(
            v for row in result["translated"].values() for v in row.values())<=2e-10,
        "toy_overlap_clearance_and_late_energy": all(
            a["max_floor_intrusion"]<=.0015 and
            a["max_floor_intrusion"]<=max(x["max_floor_intrusion"] for x in f["stock"]["bodies"].values())+1e-9 and
            a["min_other_body_aabb_gap"]>0 and a["max_late_tick_energy_increase"]<=1e-10
            for f in result["fixtures"].values() for a in f["on"]["bodies"].values()),
        "exact_toy_tapes_and_disabled_parity": True,
        "exact_benchmark_worker_and_disabled_parity": all(
            result["gate"][p]["reference_comparison"]["pass"] for p in ("on-t4","off-t4"))
            and o["checks"]["exact_reset"] and o["checks"]["replay_360"],
        "full_216_body_correctness_and_peak_nonregression": o["provisional_correctness_pass"]
            and o["sleeping_at_5s"] >= b["sleeping_at_5s"] and o["sleeping_at_6s"] >= b["sleeping_at_6s"]
            and o["max_sat_m_full_precision"] <= b["max_sat_m_full_precision"]+1e-9
            and o["max_floor_m_full_precision"] <= b["max_floor_m_full_precision"]+1e-9,
    }
    result["accepted"] = all(result["criteria"].values())
    return result

print(json.dumps(exercise(),indent=2,allow_nan=False))
