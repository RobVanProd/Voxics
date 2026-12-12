#!/usr/bin/env python3
"""Exercise the unchanged paired-hit assertions; compare all dynamic states to stock."""
from argparse import ArgumentParser
from collections import defaultdict
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from fixed_runs import ROOT, require, sha

TEST = ROOT / "tests/test_rubble_repeat.cpp"
PIN = "d9106281d5e684f100266e3e8860002635ceae083ef6e5092e84b34c6c2e639e"
TRIALS = ("11", "00", "10")

TAP = r"""
            std::clog << "H " << workers << ' ' << hit[0] << hit[1] << ' ' << repeat << ' '
                      << t+1 << ' ' << initial << ' ' << w.stateHash() << ' '
                      << metrics.blocks.alert_accepts << ' ' << metrics.blocks.linked_accepts << '\n';
            if(workers==1 && !repeat) for(const auto& b:w.bodies()) if(!b.is_static) {
                const auto x=b.position,v=b.linear_velocity,o=b.angular_velocity;
                const auto q=b.orientation;
                std::clog << std::hexfloat << "B " << hit[0] << hit[1] << ' ' << t+1 << ' '
                          << b.id << ' ' << b.sleeping << ' ' << b.sleep_timer << ' '
                          << x.x << ' ' << x.y << ' ' << x.z << ' '
                          << q.w << ' ' << q.x << ' ' << q.y << ' ' << q.z << ' '
                          << v.x << ' ' << v.y << ' ' << v.z << ' ' << o.x << ' ' << o.y << ' ' << o.z << '\n';
            }
"""
EXTRA = r"""
    for(unsigned n:{2u,8u}) {
        check(hit==run(n,{true,true})&&miss==run(n,{false,false})&&second_miss==run(n,{true,false}),
              "2/8 worker replay diverged");
    }
"""


def build(folder, lib):
    require(sha(TEST)==PIN, "fixture changed")
    text = TEST.read_text()
    for anchor, replacement in [
            ("    World w(cfg);", """    const bool active=std::getenv("P4_C")!=nullptr;
    cfg.research_contact_blocks=cfg.research_load_horizon=cfg.research_linked_rubble=cfg.research_collision_coverage=active;
    World w(cfg);"""),
            ("            result.old_poses.push_back(oldPoses());", None),
            ("    check(std::equal(hit.old_poses.begin(),hit.old_poses.begin()+boundaries[1]", None)]:
        require(text.count(anchor)==1, "observer anchor")
        text = text.replace(anchor, replacement or (anchor+TAP if "push_back" in anchor else EXTRA+anchor))
    require("run(n,{false,false})" in text and "metrics.blocks.linked_accepts" in text, "observer missing")
    cpp=folder/"observe.cpp"
    cpp.write_text("#include <cstdlib>\n"+text)
    libs=[lib/("libvoxics"+s+".a") for s in ("_lab_support_graph", "_lab_live_split", "_lab_fragments",
                                               "_lab_connectivity", "")]
    flags=["c++","-std=c++20","-ffp-contract=off","-O3","-DNDEBUG","-DVOXICS_PRP02_FIXED_WORK=1",
           "-Iinclude","-Itests","-pthread"]
    subprocess.run([*flags,cpp,*libs,"-o",folder/"observe"],cwd=ROOT,check=True)
    return {f.name:sha(f) for f in [cpp,*libs,folder/"observe"]}


def run(folder, active):
    import os
    env=os.environ.copy()
    env.pop("P4_C",None)
    if active:
        env["P4_C"]="1"
    p=folder/("C" if active else "stock")
    with p.with_suffix(".csv").open("xb") as out, p.with_suffix(".obs").open("xb") as obs:
        subprocess.run([folder/"observe"],stdout=out,stderr=obs,env=env,check=True)
    states=defaultdict(list)
    body=[]
    for line in p.with_suffix(".obs").read_bytes().splitlines(keepends=True):
        if line.startswith(b"B "):
            body.append(line)
            continue
        tag,n,variant,replay,t,first,current,alert,linked=line.decode().split()
        require(tag=="H" and int(alert)==int(linked)==0, "unexpected PRP-03 acceptance in small group")
        k=(variant,int(n),int(replay))
        if not states[k]:
            states[k].append(int(first))
        require(states[k][0]==int(first) and len(states[k])==int(t),"tick continuity")
        states[k].append(int(current))
    result={}
    require(len(states)==24 and len(body)>9000, "coverage")
    for key in TRIALS:
        first=states[key,1,0]
        require(len(first)==1001 and all(states[key,n,r]==first for n in (1,2,4,8) for r in (0,1)),
                "initial, tick or replay mismatch")
        result[key]=sha256(b"".join(x.to_bytes(8,"little") for x in first)).hexdigest()
    return p.with_suffix(".csv").read_bytes(),body,result


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("out",type=Path)
    p.add_argument("lib",type=Path,help="Unmodified VOXICS_PRP02_FIXED_WORK=ON research CI build")
    args=p.parse_args()
    d=args.out.resolve()
    d.mkdir(parents=True)
    identity=build(d,args.lib.resolve())
    control,control_body,control_states=run(d,False)
    trial,trial_body,trial_states=run(d,True)
    require(control==trial and control_body==trial_body and control_states!=trial_states,
            "different trajectory, or opt-in not exercised")
    require(trial.rstrip().endswith(b"workers and reset"), "unaltered test did not pass")
    print(json.dumps(dict(test=PIN,build=identity,workers=[1,2,4,8],ticks_per_arm=1000,repeats=2,
          stock=control_states,coverage=trial_states,dynamic_rows=len(trial_body),
          body_sha256=sha256(b"".join(trial_body)).hexdigest(),csv=trial.decode().splitlines()[:-1]),
          indent=2,sort_keys=True))
