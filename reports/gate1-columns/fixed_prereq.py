#!/usr/bin/env python3
"""R9 prerequisites: same physics as R4B, including opt-ins on historical controls."""
from collections import Counter
import argparse
import csv
import json
from pathlib import Path
import subprocess
import sys

from control_corpus import ctest_pass
from horizon_checks import column, hash_file
from preflight_native import WORLD, HEADER
from row_capture import ROOT, HERE, require, replace
from rubble_probe import PROBE

PREVIOUS=ROOT/"reports/prp02/r4b-prereq.json"
BUILDS=("ordinary","fixed")
MODES=("stock","block")
SANITIZED=("floor_support_edits floor_support_impact floor_support_translations floor_support_overflow "
           "floor_support_slabs floor_support_native_debris rubble_repeat contact_blocks cycle4_wake "
           "cycle6_parallel fixed_history candidate_pool").split()


def rubble(folder,policy):
    source=ROOT/"tests/test_rubble_repeat.cpp"
    require(hash_file(source)=="d9106281d5e684f100266e3e8860002635ceae083ef6e5092e84b34c6c2e639e" and
            hash_file(ROOT/"src/world.cpp")==WORLD and hash_file(ROOT/"include/voxics/world.hpp")==HEADER,
            "wrong direct control sources")
    output=folder/("rubble-"+policy)
    output.mkdir()
    code=replace(source.read_text(),"    World w(cfg);","""    cfg.research_contact_blocks=PRP_BLOCKS;
    cfg.research_load_horizon=PRP_BLOCKS;
    check(World::fixedWorkEnabled()==bool(PRP_FIXED),"wrong build");
    World w(cfg);""")
    point="            result.old_poses.push_back(oldPoses());"
    (output/"case.cpp").write_text(replace(code,point,point+PROBE))
    libs=[folder/policy/("libvoxics"+k+".a") for k in
          ("_lab_support_graph", "_lab_live_split", "_lab_fragments", "_lab_connectivity", "")]
    fixed=int(policy=="fixed")
    for mode in MODES:
        cmd=["c++","-O3","-DNDEBUG","-ffp-contract=off","-std=c++20","-Iinclude","-Itests","-pthread",
             f"-DPRP_FIXED={fixed}",f"-DVOXICS_PRP02_FIXED_WORK={fixed}",
             f"-DPRP_BLOCKS={int(mode=='block')}",output/"case.cpp",*libs,"-o",output/mode]
        subprocess.run(cmd,cwd=ROOT,check=True)
        with (output/(mode+".trace")).open("x") as trace,(output/(mode+".out")).open("x") as out:
            subprocess.run([output/mode],stdout=out,stderr=trace,check=True)


def check_rubble(d,old):
    hashes={}
    displacements=None
    for policy in BUILDS:
        path=d/("rubble-"+policy)
        for mode in MODES:
            trace=path/(mode+".trace")
            require(hash_file(trace)==old[mode]["direct_sha256"],"changed repeat-hit trace")
            counts=Counter()
            for line in trace.read_text().splitlines():
                if line.startswith("H "):
                    tag,n,label,repeat,tick,word,impact,load=line.split()
                    counts[n,label,repeat]+=1
                    require(counts[n,label,repeat]==int(tick) and int(impact)==int(load)==0,"unexpected seed or tick")
            require(counts==Counter({(n,label,r):1000 for n in ("1","4") for label in ("00","10","11")
                                     for r in ("0","1")}),"missing reset or worker")
            out=path/(mode+".out")
            rows=list(csv.DictReader(out.read_text().splitlines()[:7]))
            require(rows[:2]==old[mode]["displacements"] and "PASS:" in out.read_text(),"changed impulses")
            if displacements is None:displacements=rows
            require(len(rows)==6 and rows==displacements,"changed rubble response")
            hashes[mode]=hash_file(trace)
    return dict(ticks_per_run=1000,runs_per_physics_and_build=12,hashes=hashes,layouts=displacements)


def check_columns(d,old):
    groups={}
    for mode in MODES:
        members={}
        reference=None
        for policy in ("old",*BUILDS):
            label="prp02-r9-"+policy
            doc=column(d,label,mode)
            require(doc["state_hashes_sha256"]==old[mode]["state_hashes_sha256"],"column state drift")
            stem=d/"column"/(label+"-column-"+mode)
            manifest=json.loads(stem.with_suffix(".manifest.json").read_text())
            doc["bodies"]=hash_file(Path(str(stem)+"-bodies.csv"))
            with Path(str(stem)+"-ticks.csv").open() as f:
                rows=list(csv.DictReader(f))
            fields=[k for k in rows[0] if not k.endswith("_ms") and not k.startswith("fixed_") and k!="memory_bytes"]
            words=[tuple((k,r[k]) for k in fields) for r in rows]
            if reference is None:reference=words,doc["bodies"]
            require(reference==(words,doc["bodies"]),"column non-timing field or body changed")
            wrong=list(words)
            wrong[110]=wrong[110][:-1]
            require(reference!=(wrong,doc["bodies"]),"control mutation missed")
            if policy!="old":
                require(manifest["execution_policy"]==policy and manifest["reported_policy_matches"] and
                        manifest["objects_unchanged_during_run"] and manifest["source_sha256"]["src/world.cpp"]==WORLD,
                        "wrong column policy")
            if policy=="fixed":
                meta=json.loads(stem.with_suffix(".json").read_text())["research_fixed_work"]
                for field in ("fixed_history_peak_bytes","fixed_velocity_peak_bytes"):
                    doc[field]=max(int(r[field]) for r in rows)
                    require(meta[field]==doc[field] and all(int(r[field])<=int(r["memory_bytes"]) for r in rows)
                            and (doc[field]>0)==(field.startswith("fixed_history") or mode=="block"),
                            "capacity reporting")
            members[policy]=doc
        groups[mode]=members
    return groups


def check_reduced(d,old):
    for policy in BUILDS:
        result=json.loads(subprocess.check_output([sys.executable,HERE/"live_reduced.py",d/("reduced-"+policy),"--horizon"]))
        require(not result["failed"] and result["cases"].keys()==old.keys(),"control coverage")
        for name,data in result["cases"].items():
            for k in ("stock","candidate","first_accept","physical","totals","stock_trace"):
                require(data[k]==old[name][k],"changed reduced "+name+" "+k)
    return {k:v["physical"] for k,v in old.items()}


def checks(d):
    suites={}
    data=(d/"tests.exits").read_text().splitlines()
    require(len(data)==3 and all(line.split()[1]=="0" for line in data),"suite exits")
    build_log=(d/"make.log").read_text()
    require("PASS fixed_history" in build_log and build_log.count("valid 1 negatives 13")==4,"missing make tests")
    for policy in BUILDS:
        path=d/(policy+".log")
        cache=(d/policy/"CMakeCache.txt").read_text()
        require(("VOXICS_PRP02_FIXED_WORK:BOOL="+("ON" if policy=="fixed" else "OFF")) in cache,"wrong build")
        text=path.read_text()
        require(ctest_pass(text,55) and "Ran 10 tests" in text and text.rstrip().endswith("OK"),"bad suite")
        suites[policy]=hash_file(path)
    controls=json.loads(subprocess.check_output([sys.executable,HERE/"control_corpus.py",d/"control","--fixed","--horizon"]))
    require(controls["complete"] and controls["ctest55"] and controls["python10"] and not controls["failures"],
            "failed forced-R4B suite")
    suites["forced"]=hash_file(d/"control/correctness.log")
    exposures=controls["completed_steps"]
    require(all(exposures[k]["ticks"]>0 for k in ("cycle4_wake","floor_support_native_debris",
                "rubble_repeat","toy_building","toy_building_airborne","structural_debris")) and
            all(any(c[k]>0 for c in exposures.values()) for k in ("floor_flag","no_sleep")),"lost opt-in controls")
    san=(d/"san/check.log").read_text()
    require(ctest_pass(san,len(SANITIZED)) and all(" "+case+" " in san for case in SANITIZED)
            and not any(s in san for s in ("runtime error:","ERROR: AddressSanitizer")),"checked controls")
    suites["sanitized"]=hash_file(d/"san/check.log")
    replay={}
    for case in ("peak","stack","peer"):
        target=d/"reduced-fixed"/(case+"-4.trace")
        replay[case]=hash_file(target)
        for tool in ("asan","tsan"):
            prefix=d/(tool+"-"+case)
            require(prefix.with_suffix(".err").read_bytes()==b"" and
                    hash_file(prefix.with_suffix(".trace"))==replay[case],
                    "sanitizer diagnostic or drift "+tool+"/"+case)
    return dict(asan_ubsan_tsan_four_workers=replay,ctest_each=55,assessment_each=10,release=["ordinary","fixed","forced"],sanitized=SANITIZED,
                digests=suites,exposure_totals=dict(sum((Counter(x) for x in exposures.values()),Counter())))


def report(d):
    old=json.loads(PREVIOUS.read_text())
    print(json.dumps(dict(scope="R9 preconditions only. No full 216 run or timing claim.",
        world=WORLD,header=HEADER,reference=hash_file(PREVIOUS),suites=checks(d),
        columns=check_columns(d,old["columns"]),reduced=check_reduced(d,old["reduced"]),
        rubble=check_rubble(d,old["rubble"])),indent=2,sort_keys=True))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode",choices=["report",*BUILDS])
    p.add_argument("folder",type=Path)
    a=p.parse_args()
    if a.mode=="report":report(a.folder.resolve())
    else:rubble(a.folder.resolve(),a.mode)
