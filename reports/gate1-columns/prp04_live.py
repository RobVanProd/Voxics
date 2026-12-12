#!/usr/bin/env python3
"""Real PRP-04 runs; independent checks and state-by-state worker comparison.

Fresh native process and native full reset per row, no retry on physical failure.
Labels: mandatory, i0..i7 (PRP-02 transfer), h0..h7 (known), c0..c7 (fresh).
"""
import argparse
import csv
from hashlib import sha256
import json
from pathlib import Path
import resource
import subprocess
import sys

from fixed_runs import DEFAULT, EXT, ROOT, SEEDS, git, require, sha
from prp03_physics import assess

CASES = {"mandatory":DEFAULT, **{"i"+str(i):v for i,v in enumerate(SEEDS)}}
for i in range(8):
    CASES["h"+str(i)] = int.from_bytes(sha256(("Voxics/PRP-03/Physics/"+str(i)).encode("ascii")).digest()[:4],"big")
for i in range(8):
    CASES["c"+str(i)] = int.from_bytes(sha256(("Voxics/PRP-04/Collision/Coverage/"+str(i)).encode("ascii")).digest()[:4],"big")
require(len(set(CASES.values()))==25,"duplicate layout")
MODES = {"cov":"--research-collision-coverage","rub":"--research-linked-rubble", "ref":"--research-load-horizon", "stock":None}


def collect(out, key, n, mode, awake, fixed, *, run, tag=""):
    seed = CASES[key]
    require(len(tag)<=16 and all(c in "abcdefghijklmnopqrstuvwxyz0123456789" for c in tag),"invalid label")
    name = f"prp04{tag}-{mode}-{key}-{n}-" + ("awake" if awake else "sleep") + ("-f" if fixed else "-o")
    flags = (["--no-sleep"] if awake else []) + ([MODES[mode]] if MODES[mode] else [])
    binary = ROOT / ("build/fixed-work" if fixed else "build") / "gate1_bench"
    file = lambda ext:out / (name+ext)
    if run:
        require(not git(ROOT,"status","--porcelain"),"a frozen clean tree is required")
        require(not any((base / (name+ext)).exists() for base in (out,ROOT/"reports")
                        for ext in (*EXT,".cpu.json",".stdout",".receipt.json")), "existing evidence")
        source = git(ROOT,"rev-parse","HEAD")
        tree = git(ROOT,"rev-parse","HEAD^{tree}")
        build = sha(binary)
        out.mkdir(exist_ok=True,parents=True)
        cmd = [sys.executable,"scripts/run_gate.py","--label",name,"--threads",str(n),"--seed",str(seed),
               *flags,*(["--research-fixed-work"] if fixed else [])]
        begin = resource.getrusage(resource.RUSAGE_CHILDREN)
        with file(".stdout").open("x") as f:
            code = subprocess.run(cmd,cwd=ROOT,stdout=f,stderr=subprocess.STDOUT).returncode
        end = resource.getrusage(resource.RUSAGE_CHILDREN)
        for ext in EXT:
            src = ROOT/"reports"/(name+ext)
            if src.is_file():
                src.rename(file(ext))
        cost = dict(cpu_s=end.ru_utime+end.ru_stime-begin.ru_utime-begin.ru_stime,tree=tree,source=source,
                    status=code,binary=build,hashes={e:sha(file(e)) for e in EXT if file(e).is_file()})
        file(".cpu.json").write_text(json.dumps(cost,sort_keys=True)+"\n")
        require(not git(ROOT,"status","--porcelain") and git(ROOT,"rev-parse","HEAD")==source
                and sha(binary)==build, "changed source or executable")
    cost = json.loads(file(".cpu.json").read_text())
    require(set(cost["hashes"])==set(EXT) and all(sha(file(k))==v for k,v in cost["hashes"].items()),"incomplete evidence")
    m = json.loads(file(".manifest.json").read_text())
    a = json.loads(file(".json").read_text())
    with file(".csv").open() as f:
        rows=list(csv.DictReader(f))
    require(m["label"]==name and m["source_commit"]==cost["source"] and not m["worktree_status"]
            and m["execution_policy"]==("fixed" if fixed else "ordinary")
            and m["command"][3:]==["--count","216","--frames","360","--seed",str(seed),"--fixture",
                                   "infinite-plane-v2","--substeps","4","--threads",str(n),*flags]
            and cost["binary"]==m["binary_sha256"] and cost["status"]==m["exit_code"]
            and m["threads_including_caller"]==a["threads"]==n and a["seed"]==seed
            and all(m[x] for x in ("reported_policy_matches","engine_source_unchanged_during_run",
                                    "objects_unchanged_during_run","binary_unchanged_during_run")), "manifest")
    require(a["sleep_enabled"]==(not awake) and ("research_fixed_work" in a)==fixed
            and bool(a.get("research_load_horizon"))==(mode!="stock")
            and ("research_contact_blocks" in a)==(mode!="stock")
            and a.get("research_linked_rubble",{}).get("enabled",False)==(mode in ("rub","cov"))
            and bool(a.get("research_collision_coverage"))==(mode=="cov"), "flags")
    require(a["complete"] and not a["fault"] and a["completed_ticks"]==360 and a["reset_exact"] and
            a["replay_bit_identical"] and a["replay_compared_ticks"]==360 and a["all_state_finite"] and
            not a["floor_tunneling_detected"] and a["architecture_pass"] and a["position_correction_caps_pass"],
            "fault, guard or replay error")
    if awake:
        require(all(int(x["sleeping"])==0 for x in rows),"forced sleep")
    blocks = a.get("research_contact_blocks",{})
    linked = a.get("research_linked_rubble",{})
    if blocks:
        require(blocks["impact_trials"]+blocks["load_trials"] ==
                sum(blocks[k] for k in ("impact_accepts","load_accepts","capacity","exhausted","invalid","residual"))
                and not blocks["invalid"],"seed accounting or invalid seed")
    if linked:
        for k in ("alert_trials","alert_accepts","linked_trials","linked_accepts","linked_rows"):
            require(linked[k]==sum(int(r["prp03_"+k])for r in rows),k)
    cov=a.get("research_collision_coverage",{})
    first=None
    if cov:
        for k in ("searches","unsupported","segment_pairs","edge_rows","fronts"):
            require(cov[k]==sum(int(row["prp04_"+k])for row in rows),k)
        for row in rows:
            obs={key[6:]:int(x) for key,x in row.items() if key.startswith("prp04_")}
            require(obs["unsupported"]+obs["edge_rows"]<=obs["searches"] and
                    obs["edge_rows"]<=obs["segment_pairs"],"search budget")
            if obs["edge_rows"] or obs["fronts"]:
                require(obs["first_substep"] in range(4) and 1<=obs["first_a"]<obs["first_b"]<=216 and
                        obs["event_digest"],"event origin")
                if first is None:
                    first=[int(row["tick"]),obs["first_substep"],obs["first_a"],obs["first_b"]]
            else:
                require(not any(obs[q] for q in ("first_substep","first_a","first_b","event_digest")),"stale event")
    result = assess(a,m,rows)
    result.update(coverage={k:v for k,v in cov.items() if k!="scope"},first_event=first)
    result.update(cost=cost,worker=n,policy=m["execution_policy"],label=name,
                  all_wakes=sum(int(r["contact_wake_events"]) for r in rows),
                  linked={k:v for k,v in linked.items() if k!="scope"},
                  blocks={k:v for k,v in blocks.items() if k!="warm_note"})
    states = [a["initial_state_hash"]]+[r["state_hash"] for r in rows]
    if run:
        file(".receipt.json").write_text(json.dumps(result,sort_keys=True,allow_nan=False)+"\n")
    else:
        require(json.loads(json.dumps(result,allow_nan=False))==json.loads(file(".receipt.json").read_text()),"stale receipt")
    return result,states


def main(a):
    out=a.folder.resolve()
    records={}
    for key in a.cases:
        reference=None
        for n in a.workers:
            result,states=collect(out,key,n,a.mode,a.awake,not a.ordinary,run=not a.read,tag=a.tag)
            if reference is None:
                reference=states
            require(reference==states,"worker state history "+key)
            records[result["label"]]=result
            log=sys.stderr if a.read else sys.stdout
            print(result["label"],"exit",result["real_gate_exit"],"physical",result["physical"],
                  "sleep",result["sleeping"],"SAT",result["peaks"]["sat"],"residual",
                  result["residual_301_360"]["max_linear_m_s"],"linked",result["linked"].get("linked_accepts"),
                  "alert",result["linked"].get("alert_accepts"),"start",result["utc"],file=log,flush=True)
    if a.read:
        require(len({r["cost"]["tree"] for r in records.values()})==1,"mixed source")
        require(len({r["cost"]["binary"] for r in records.values()})==1,"mixed executable")
        print(json.dumps(records,sort_keys=True,indent=2,allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("cases",nargs="+",choices=CASES)
    p.add_argument("--workers",type=int,nargs="+",choices=[1,2,4,8],default=[8])
    p.add_argument("--mode",choices=MODES,default="cov")
    p.add_argument("--tag",default="")
    p.add_argument("--read",action="store_true")
    p.add_argument("--ordinary",action="store_true")
    p.add_argument("--awake",action="store_true")
    main(p.parse_args())
