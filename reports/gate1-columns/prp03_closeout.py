#!/usr/bin/env python3
"""Join Physics A's disjoint native receipts. No timing or transfer veto is hidden.
Run against the checked-in reports/prp03/physics with --archive, or the
output directory of prp03_qualify.sh for a new experiment.
"""
from argparse import ArgumentParser
from hashlib import sha256
import json
import math
from pathlib import Path


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def join(folder, archive=False):
    def read(stem):
        if archive and stem=="awake":
            stem="awake-all"
        path=folder/(("a-" if archive else "")+stem+".json")
        return json.loads(path.read_text())
    def grade(record):
        return sorted(k for k,passed in record["checks"].items() if not passed)

    source=None
    runs=[]
    summary={}
    originals=["mandatory",*("i"+str(i) for i in range(8))]
    held=["h"+str(i) for i in range(8)]
    groups={"nine": ("rub",originals), "awake": ("rub",originals),
            "transfer": ("rub",held), "prior-all": ("ref",held),
            "disabled": ("ref",originals)}
    receipts={name:read(name) for name in groups}
    for name,(mode,keys) in groups.items():
        r=receipts[name]
        if source is None:
            source=r["source"]
        require(source==r["source"],"mixed source/binary/flags: "+name)
        counts=[4] if name=="disabled" else [1,2,4,8]
        require(r["flags"]==dict(mode=mode,workers=counts,awake=name=="awake")
                and set(keys)==r["cases"].keys() and len(keys)==r["total"],"matrix: "+name)
        group=[]
        failed={}
        for key in keys:
            case=r["cases"][key]
            side=case["runs"]
            require(side.keys()==set(map(str,counts)),"worker receipts: "+key)
            for field,metric in (("sat","sat"),("anchor","solver"),("floor","floor")):
                value,tick=case["peaks"][metric]
                require(1<=tick<=360 and math.isfinite(value) and value>=0 and
                        case["checks"][field]==(value<=.025),"peak classification: "+key)
            if name=="awake":
                require(case["sleep"]==[-1,0,0] and case["checks"]["late_speed"]==
                        all(x[0]<.05 for x in case["tail"].values()),"forced sleep or speed: "+key)
            else:
                first,t300,t360=case["sleep"]
                if case["checks"]["sleep"]:
                    require(0<first<=300 and t300==t360==216,"settling: "+key)
            group.extend(side.values())
            if grade(case):
                failed[key]=grade(case)
            if key in held:
                seed=sha256(("Voxics/PRP-03/Physics/"+key[1:]).encode("ascii")).digest()
                require(case["seed"]==int.from_bytes(seed[:4],"big"),"held-out seed")
            else:
                require(case["seed"]==receipts["nine"]["cases"][key]["seed"],"known seed")
        require(all(v["replay"]==360 and len(v["sha256"])==6 and
                    math.isfinite(v["cpu_s"]) and v["cpu_s"]>0 for v in group),"replay/cost")
        cpu=math.fsum(v["cpu_s"] for v in group)
        require(abs(cpu-r["cpu_s"])<1.e-5 and r["passed"]==len(keys)-len(failed),"accounting")
        timings=sum(v["timing_unisolated_ms"]["max"]<4.5 for v in group)
        require(r["timing_passes"]==timings,"clock classification")
        summary[name]=dict(layouts=len(keys),passed=r["passed"],failed=failed,
                           processes=len(group),cpu_s=round(cpu,6),timing_passes=timings)
        runs.extend(group)
    require(receipts["disabled"]["all_trajectories_match_p0"],"opt-out changed")
    p0file=(folder if archive else Path(__file__).resolve().parents[1]/"prp03"/"physics")/"p0.json"
    p0=json.loads(p0file.read_text())["runs"]
    for k,case in receipts["disabled"]["cases"].items():
        require((case["states"],case["initial"],case["seed"])==
                (p0[k]["states"],p0[k]["initial"],p0[k]["seed"]),"P0 mismatch: "+k)
    challenge=read("challenge")
    require(challenge.keys()==summary["transfer"]["failed"].keys(),"missing blind trace")
    coverage=read("coverage-read")
    pairs={}
    for key in held:
        old,new=(receipts[name]["cases"][key] for name in ("prior-all","transfer"))
        pairs[key]=dict(failures_before=grade(old),failures_after=grade(new),
                        same_occupied_max_and_tick=old["peaks"]["sat"]==new["peaks"]["sat"],
                        solver_max_m=[c["peaks"]["solver"][0] for c in (old,new)],
                        first_all_asleep=[c["sleep"][0] for c in (old,new)])
        if key in challenge:
            c=challenge[key]
            require(c["states"]==new["states"] and [c["peak_m"],c["peak_tick"]]==new["peaks"]["sat"],
                    "passive trace: "+key)
    for mode,name in (("ref","prior-all"),("rub","transfer")):
        require(coverage[mode]["states"]==receipts[name]["cases"]["h6"]["states"],"h6 trace")
    no_sleep=receipts["awake"]["cases"].values()
    tail={k:max(c["tail"][k][0] for c in no_sleep) for k in ("max_linear_m_s","max_angular_rad_s")}
    return dict(matrices=summary,processes=len(runs),replay_ticks=sum(v["replay"] for v in runs),
                timing_passes=sum(m["timing_passes"] for m in summary.values()),
                nonzero_exits=sum(v["exit"]!=0 for v in runs),
                first_start_utc=min(v["utc"] for v in runs),last_start_utc=max(v["utc"] for v in runs),
                cpu_s=round(math.fsum(v["cpu_s"] for v in runs),6),
                no_sleep_tail=tail,held_out=pairs,
                same_h6_pair_diagnostics=coverage["ref"]["rows"]==coverage["rub"]["rows"],
                tree=source["tree"],binary=source["binary"])


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("--archive",action="store_true")
    a=p.parse_args()
    print(json.dumps(join(a.folder,a.archive),allow_nan=False,sort_keys=True,indent=2))
