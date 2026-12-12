#!/usr/bin/env python3
"""Frozen R9 queue. Fresh processes, one at a time; never hide a failed gate."""
import argparse
import csv
from hashlib import sha256
import json
from pathlib import Path
import resource
import subprocess as sp
import sys
from typing import NamedTuple

from live_gate import digest, require, ROOT
from preflight_native import WORLD, HEADER
from transfer_seeds import SEEDS

R7H="530ae797759b47872b5cb9b6b9953b3d67354b69"
EARLY="f578c352ff8abb42559fe89daa058f9651046581f615a6191e24f344093a8188"
APP="0ef22e246938e4811b0412278c0ba578e0197dafc7959ae035f742c276b9e43f"
OBSERVER={"scripts/run_gate.py":"a9735a2fba9d028dc648c0544f4dabf4786b4ea8a709e6caa9fd28a99571f9e1",
          "scripts/work_policy.py":"9c015351bd35e203bbfc4a03f372bff0f37cc6aa35b4f71ec17d0bb58fdc9392"}
DEFAULT=0x564F5849
EXT=(".csv",".json",".log","-peak-sat.json","-peak-floor.json",".manifest.json")
POLICY=dict(B="baseline",O="ordinary",F="fixed")
R4B=ROOT/"reports/prp02/r4b-matrix.json"
R6F=ROOT/"reports/prp02/r6f-transfer.json"


def sha(path):
    return sha256(path.read_bytes()).hexdigest()


def git(here,*args):
    return sp.check_output(["git",*args],cwd=here,text=True).strip()


class Case(NamedTuple):
    series:str
    build:str
    n:int
    index:int
    horizon:bool
    seed:int=DEFAULT

    @property
    def name(self):
        mode="h" if self.horizon else "s"
        return f"prp02-r9-{self.series}-{mode}-{self.n}-{self.index}-{self.build.lower()}"

    @property
    def flags(self):
        extra=["--no-sleep"] if self.series=="awake" else []
        if self.horizon:
            extra.append("--research-load-horizon")
        return extra


def runs(section):
    if section=="matrix":
        for i,order in enumerate(("BF","FB","FB","BF")):
            for b in order: yield Case("pair",b,8,i,True)
        for n,order in ((4,"FB"),(2,"BF"),(1,"FB")):
            for b in order: yield Case("pair",b,n,0,True)
        for n in (1,2,4,8):yield Case("ordinary","O",n,0,True)
        for n,order in ((8,"BOF"),(4,"FOB"),(2,"OFB"),(1,"BFO")):
            for b in order:yield Case("stock",b,n,0,False)
    elif section=="awake":
        for b in "BOF":yield Case("awake",b,4,0,True)
    elif section=="transfer":
        repeat=json.loads(R6F.read_text())["repeat_index"]
        for n,cases in ((8,range(len(SEEDS))),(4,[repeat])):
            for i in cases:
                for h in (bool(i%2),not bool(i%2)):
                    for b in ("OF" if (i+int(h))%2==0 else "FO"):
                        yield Case("transfer",b,n,i,h,SEEDS[i])
    else:
        raise ValueError(section)


def manifest_check(job,m,a):
    c=m["command"]
    require(m["label"]==job.name and not m["worktree_status"] and
            c[1]=="--output" and Path(c[2]).name==job.name and
            c[3:]==["--count","216","--frames","360","--seed",str(job.seed),"--fixture",
                    "infinite-plane-v2","--substeps","4","--threads",str(job.n),*job.flags] and
            m["threads_including_caller"]==a["threads"]==job.n and
            m["fixture"]==a["fixture"]=="infinite-plane-v2" and a["bodies"]==216 and
            m["substeps"]==a["substeps"]==4 and a["seed"]==job.seed and
            a["sleep_enabled"]==(job.series!="awake") and
            a.get("research_load_horizon",False)==job.horizon and
            ("research_contact_blocks" in a)==job.horizon and
            ("research_fixed_work" in a)==(job.build=="F"), "settings "+job.name)
    s=m["source_sha256"]
    if job.build=="B":
        require(m["source_commit"]==R7H and s["src/world.cpp"]==EARLY and
                "execution_policy" not in m, "baseline "+job.name)
    else:
        require(m["execution_policy"]==POLICY[job.build] and m["observer_sha256"]==OBSERVER and
                all(m[x] is True for x in ("reported_policy_matches","engine_source_unchanged_during_run",
                    "objects_unchanged_during_run","binary_unchanged_during_run")) and
                (Path(c[0]).parent.name=="fixed-work")== (job.build=="F") and
                s["src/world.cpp"]==WORLD and s["include/voxics/world.hpp"]==HEADER and
                s["apps/gate1_bench.cpp"]==APP, "R9 build "+job.name)
    require(a["complete"] and not a["fault"] and a["completed_ticks"]==360 and
            m["exit_code"]==int(not a["pass"]) and a["all_state_finite"] and
            not a["floor_tunneling_detected"] and a["reset_exact"] and
            a["replay_bit_identical"] and a["replay_compared_ticks"]==360 and
            a["architecture_pass"] and a["position_correction_caps_pass"],"invalid run "+job.name)


def execute(job,out,roots,ids,proof):
    here=roots[job.build]
    name=job.name
    binary=here/("build/fixed-work" if job.build=="F" else "build")/"gate1_bench"
    require(not git(here,"status","--porcelain") and git(here,"rev-parse","HEAD")==ids[job.build]
            and sha(binary)==proof[job.build], "pre-run tree or binary changed")
    def path(folder,ext):
        return folder/(name+ext)
    require(not any(path(base,e).exists() for e in (*EXT,".stdout",".cost.json")
                    for base in (out,here/"reports")), "would overwrite "+name)
    command=[sys.executable,"scripts/run_gate.py","--label",name,"--threads",str(job.n),
             "--seed",str(job.seed),*job.flags]
    if job.build=="F":command.append("--research-fixed-work")
    print(name,"start",flush=True)
    t0=resource.getrusage(resource.RUSAGE_CHILDREN)
    with path(out,".stdout").open("x") as log:
        code=sp.run(command,cwd=here,stdout=log,stderr=sp.STDOUT).returncode
    t1=resource.getrusage(resource.RUSAGE_CHILDREN)
    for ext in EXT:
        src=path(here/"reports",ext)
        if src.exists():src.rename(path(out,ext))
    require(code in (0,1),"invocation failed "+name)
    observed={e:sha(path(out,e)) for e in EXT}
    m=json.loads(path(out,".manifest.json").read_text())
    a=json.loads(path(out,".json").read_text())
    cost=dict(user_s=t1.ru_utime-t0.ru_utime,sys_s=t1.ru_stime-t0.ru_stime,
              git=ids[job.build],binary=proof[job.build],status=code,files=observed)
    path(out,".cost.json").write_text(json.dumps(cost,sort_keys=True)+"\n")
    require(code==m["exit_code"] and m["binary_sha256"]==sha(binary)==proof[job.build]
            and m["source_commit"]==ids[job.build] and not git(here,"status","--porcelain"),
            "post-run provenance "+name)
    manifest_check(job,m,a)
    if job.series in {"ordinary","pair","stock"}:
        oracle=json.loads(R4B.read_text())["modes"]["block" if job.horizon else "stock"]["physics"]
        with path(out,".csv").open() as stream:
            state=digest([r["state_hash"] for r in csv.DictReader(stream)])
        require(state==oracle["state_sequence_sha256"] and a["initial_state_hash"]==oracle["initial"],
                "state changed vs R4B "+name)
    print(name,m["end_utc"],"exit",code,"sleep",a["final_sleeping"],"SAT",a["max_independent_voxel_overlap_m"],
          "P99/max",a["physics_ms"]["p99"],a["physics_ms"]["max"],"seconds",round(m["wall_s"],2),flush=True)


def run(section,folder,baseline):
    require((ROOT/"src/world.cpp").is_file() and sha(ROOT/"src/world.cpp")==WORLD and
            sha(ROOT/"include/voxics/world.hpp")==HEADER and sha(ROOT/"apps/gate1_bench.cpp")==APP and
            all(sha(ROOT/k)==v for k,v in OBSERVER.items()),"wrong R9 revision")
    roots={"B":baseline,"O":ROOT,"F":ROOT}
    ids={b:git(d,"rev-parse","HEAD") for b,d in roots.items()}
    require(ids["B"]==R7H and sha(baseline/"src/world.cpp")==EARLY,"wrong R7H version")
    proof={b:sha(d/("build/fixed-work" if b=="F" else "build")/"gate1_bench") for b,d in roots.items()}
    require(len(set(proof.values()))==3,"identical executables")
    folder.mkdir()
    queue=list(runs(section))
    (folder/"queue.json").write_text(json.dumps(dict(section=section,order=[j.name for j in queue],
               source=ids,binaries=proof,driver_sha256=sha(Path(__file__))),indent=2,sort_keys=True)+"\n")
    for job in queue:execute(job,folder,roots,ids,proof)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("section",choices=["matrix","awake","transfer"])
    p.add_argument("directory",type=Path)
    p.add_argument("baseline",type=Path)
    args=p.parse_args()
    run(args.section,args.directory.resolve(),args.baseline.resolve())
