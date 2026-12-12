#!/usr/bin/env python3
"""Check the three archived R9 peak pairs offline; optional second check with Voxics C++."""
import argparse
from contextlib import suppress
from hashlib import sha256
import json
import re
from pathlib import Path
import subprocess
import sys

from fixed_corner import challenge, pair
from verify import require

ROOT=Path(__file__).resolve().parents[2]
SNAP=ROOT/"reports/prp02/r9-peaks"
CASES=("original","i1","i5")
OBJECTS=("brickmap","collision","manifold","plane","world","narrowphase_executor")


def cpp(name,sat,floor,folder):
    code=folder/(name+".cpp")
    subprocess.run([sys.executable,"scripts/export_peak_repro.py","--sat",sat,"--floor",floor,
                    "--output",code],check=True,cwd=ROOT,stdout=subprocess.DEVNULL)
    cases={}
    for fixed in (False,True):
        policy="fixed" if fixed else "ordinary"
        out=folder/(name+"-"+policy)
        obj=ROOT/("build/fixed-work" if fixed else "build")
        flags=["-DVOXICS_PRP02_FIXED_WORK=1"] if fixed else []
        subprocess.run(["c++","-std=c++20","-O3","-DNDEBUG","-ffp-contract=off","-Iinclude","-Itests",
                        *flags,code,*(obj/(f+".o") for f in OBJECTS),"-pthread","-o",out],cwd=ROOT,check=True)
        raw=subprocess.check_output([out])
        (folder/(out.name+".txt")).write_bytes(raw)
        text=raw.decode("ascii")
        require("world_steps=0" in text and text.count("geometry_pass=true")==2 and
                "reproduction_pass=true gate_qualification=not_evaluated" in text,"C++ geometry")
        cases[policy]=raw
    # The generator calls collide() at the same base margin in both builds.
    # Counted field probes are an intended policy difference. Remove only that
    # one integer in the SAT header and require all other printed bytes equal.
    pattern=rb"(?m)^(case=sat tick=[^\n]* sdf_queries=)([0-9]+)(?= )"
    signatures={}
    normalized=[]
    for policy,raw in cases.items():
        matches=re.findall(pattern,raw)
        require(len(matches)==1,"SAT query count")
        signatures[policy]=dict(sha256=sha256(raw).hexdigest(),sdf_queries=int(matches[0][1]))
        normalized.append(re.sub(pattern,rb"\g<1>#",raw))
    require(normalized[0]==normalized[1],"geometric or contact report differed")
    signatures["normalized_sha256"]=sha256(normalized[0]).hexdigest()
    return signatures


def load(path):
    return json.loads(path.read_text())


def analyze(folder,snap,results):
    if folder:folder.mkdir()
    mx=load(ROOT/"reports/prp02/r9-matrix.json")
    out={}
    for name in CASES:
        sat,floor=(snap/(name+"-"+k+".json") for k in ("sat","floor"))
        receipts=(mx["peaks"]["block"] if name=="original" else
                  results["transfer"]["cases"][name[1:]+"-horizon"]["snapshots"])
        require({k:sha256(p.read_bytes()).hexdigest() for k,p in (("sat",sat),("floor",floor))}==receipts,
                "snapshot checksum "+name)
        a,b=load(sat),load(floor)
        evidence=pair(a,b)
        expected=(results["original"]["horizon"] if name=="original" else
                  results["transfer"]["corners"][name[1:]+"-horizon"])
        require(evidence==expected and (a["depth_m"]<=.025)==(name!="i1"),"corner result "+name)
        # Check evidence fields independently of the file digest.
        for wrong in ((dict(a,depth_m=a["depth_m"]+.00005),b),
                      (a,dict(b,depth_m=b["depth_m"]+.00005))):
            with suppress(SystemExit):
                pair(*wrong)
                raise AssertionError("wrong static depth accepted")
        out[name]=dict(**evidence,mutations_rejected=2)
        if folder:
            out[name]["cpp"]=cpp(name,sat,floor,folder)
    return dict(scope="Saved static peaks only. No claim about other bodies, intervening times or historical discovery.",
                cases=out,controls=challenge())


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cpp",type=Path,help="new output folder; requires existing ordinary and fixed Make builds")
    a=p.parse_args()
    result=analyze(a.cpp.resolve() if a.cpp else None,SNAP,load(ROOT/"reports/prp02/r9-controls.json"))
    print(json.dumps(result,sort_keys=True,indent=2,allow_nan=False))
