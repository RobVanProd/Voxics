#!/usr/bin/env python3
"""Native handoff, cold-starting at each frozen substep. Never advance World."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess as sp

from row_capture import HERE,ROOT,FLAGS,OBJECTS,part,replace
from front_variants import core,decoder
from join_front import harness
from post_variants import PRELUDE
from handoff import joined
from handoff_matrix import decode,VERIFY,run,references,LABELS,PASS
from pair_report import sha
from verify import require

WORLD="1c835dc48d8cb4ec35faaac9653a168f7ee1e551a1c463a640e3753ef9ca2782"
HEADER="447ad24514783ddd8b09c6e1183bbee7715da7515fb7d84113219f445841024b"
MODES=("map","fixed")


def discovery(src):
    key='        if constexpr(!fixed_work::enabled)std::sort(result.begin(),result.end(),by_key);'
    text=harness(src,"map",key)
    # Independent list observer: do not feed this list to the response.
    text=replace(text,"            tick_history.mark(pair);",
                      "            tick_history.mark(pair);\n            queried_pairs.insert(pair);")
    support=core(src)
    support=support[:support.index("CacheMatches matchContactCache(")]+support[support.index("template<class Previous>"):]
    validate=part(src,"void World::validateDiscoveredPair(","StepMetrics World::step()")
    return support+replace(validate,"void World::","void "),text


def response(src):
    code=(part(src,"struct VelocityEndpoint {","template<class Endpoint>\nVec3 relativeVelocity(")
         +part(src,"std::pair<Vec3, Vec3> tangents(","} // namespace"))
    body=replace(PRELUDE,"std::unique_ptr<DeterministicPairExecutor>","std::shared_ptr<DeterministicPairExecutor>")
    body=replace(body,"             Timings& stopwatch) {","             auto& tick_history) {")
    body=replace(body,"    const auto& queried_pairs=f.queried;\n","")
    body=replace(body,"    auto& solved_impulses=f.cache;","    const auto& solved_impulses=tick_history.solved();")
    code+=body+part(src,"    const auto recordMotion=[&]","    const auto addStats=[&]")
    code+=part(src,"void World::validateFinite() const {","void World::validateDiscoveredPair(").replace(
        "void World::validateFinite() const {","    const auto validateFinite=[&] {")+";\n"
    code+=part(src,"    const auto updateAnchor=[&]","    std::vector<Mat3> inverse_inertia(count);")
    code+=part(src,"    const auto solveVelocities=[&]","    const auto hydrate=[&]")
    return code+part(src,"        const auto velocity_start=Clock::now();",
             "        if(substep+1==config_.substeps)final_rows=std::move(constraints);")+"}\n"


def driver():
    code=joined()
    code=replace(code,'#include "fused_rows.hpp"',"""#include "research/fixed/selection.hpp"
#include "research/fixed/tick_history.hpp"
#include "research/fixed/velocity.hpp" """.rstrip())
    code=replace(code,"        const auto& solved_impulses=f.cache;","""        queried_pairs.clear();
        fixed_work::TickHistory<fixed_work::enabled,ContactKey,CachedImpulse,CachedContact,Link> tick_history(f.cache);
        const auto& solved_impulses=tick_history.solved();""")
    code=replace(code,"        compute(f,substep,narrowphase_executor_,queried_pairs,post);","""        for(const auto& p:queried_pairs)demand(tick_history.queried(p),"missing scheduled pair");
        compute(f,substep,narrowphase_executor_,tick_history);
        // The independent format is a map. Require canonical full-key order
        // before encoding so this conversion cannot obscure a reordering.
        f.cache.clear();
        for(const auto& [k,v]:tick_history.solved()) {
            demand(f.cache.empty() || f.cache.rbegin()->first<k,"reordered output");
            f.cache.emplace_hint(f.cache.end(),k,v);
        }""")
    code=replace(code,'        demand(!f.cfg.research_floor_support,"wrong tape mode");', """        demand(!f.cfg.research_floor_support,"wrong tape mode");
        demand(World::fixedWorkEnabled()==fixed_work::enabled,"mixed World build");""")
    return code


def build(a):
    stage=a.stage.resolve()
    d=(a.root/a.action).resolve()
    w=stage/"src/world.cpp"
    require(sha(w)==WORLD and sha(stage/"include/voxics/world.hpp")==HEADER,"changed assembly")
    src=w.read_text()
    d.mkdir(parents=True)
    support,front=discovery(src)
    (d/"front_core.hpp").write_text(support)
    (d/"front_work.hpp").write_text(front)
    (d/"decoder.hpp").write_text(decoder(False))
    (d/"post_generated.hpp").write_text(response(src))
    (d/"joined.cpp").write_text(driver())
    flags=[FLAGS[0],"-I"+str(stage/"include"),*FLAGS[1:],"-I"+str(d),
           "-DVOXICS_PRP02_FIXED_WORK="+str(int(a.action=="fixed"))]
    objs=[]
    for name in ["world",*(Path(z).stem for z in OBJECTS)]:
        path=w if name=="world" else ROOT/f"src/{name}.cpp"
        obj=d/f"{name}.o"
        sp.run([*flags,"-c",path,"-o",obj],cwd=ROOT,check=True)
        objs.append(obj)
    sp.run([*flags,d/"joined.cpp",*objs,"-o",d/"run"],cwd=ROOT,check=True)
    run(a,d,VERIFY,"checked.out","verify")


def report(a):
    refs=references(a)
    results={}
    for mode in MODES:
        d=a.root/mode
        path=d/"checked.out"
        decode(path,mode,VERIFY,refs)
        lines=path.read_text().splitlines()
        semantic="\n".join(line if line.startswith("PASS ") else
                   " ".join(line.split()[:-len(LABELS)]) for line in lines)+"\n"
        n=sum(int(s.split()[2]) for s in lines[:360])
        require(n==231400,"wrong row coverage")
        results[mode]=dict(binary=sha(d/"run"),replay=sha256(semantic.encode()).hexdigest(),
                          generated={f:sha(d/f) for f in ("decoder.hpp","front_core.hpp","front_work.hpp",
                                     "post_generated.hpp","joined.cpp")})
    print(json.dumps(dict(scope="One substep at a time; no World step, no wake, floor-support opt-in off.",
                   world=WORLD,header=HEADER,post=sha(a.post),calls=sha(a.calls),workers=VERIFY,
                   substeps=1440,rows=n,pairs=PASS[0],with_history=PASS[1],with_contacts=PASS[2],
                   rejected_output_groups=6,paths=results),indent=2))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=[*MODES,"report"])
    p.add_argument("root",type=Path)
    p.add_argument("--stage",type=Path,default=ROOT)
    p.add_argument("--post",type=Path,default=Path("build/r5p/export/post.bin"))
    p.add_argument("--calls",type=Path,default=Path("build/r5/export/calls.bin"))
    p.add_argument("--live",type=Path,default=Path("build/prp02-r4b"))
    p.add_argument("--raw",type=Path,default=Path("build/r5/raw.out"))
    p.add_argument("--lookup",type=Path,default=Path("build/r5l2/lookup/raw.out"))
    arg=p.parse_args()
    if arg.action=="report":report(arg)
    else:build(arg)
