#!/usr/bin/env python3
"""Replay only the after-discovery step fragment on independently loaded, fixed inputs."""
import argparse
from pathlib import Path
import subprocess

from row_capture import FLAGS,ROOT,HERE,OBJECTS,part,replace,stock,baseline
from row_fusion import hybrid_source

PRELUDE="""
void compute(Frame& f,unsigned substep,const std::unique_ptr<DeterministicPairExecutor>& narrowphase_executor_,
             Timings& stopwatch) {
    auto& bodies_=f.bodies;
    auto& constraints=f.rows;
    auto& inverse_inertia=f.inertia;
    auto& solved_impulses=f.cache;
    auto& dynamic_impulse_pairs=f.dynamic;
    const auto& queried_pairs=f.queried;
    const auto& radii=f.radii;
    const auto& discovery_travel=f.travel;
    auto& actual_motion=f.actual;
    auto& envelope_valid_tick=f.valid;
    auto& envelope_exceeded_substep=f.exceeded;
    auto& position_translation=f.trans;
    auto& position_rotation=f.rot;
    auto& position_virtual_translation=f.vt;
    auto& position_virtual_rotation=f.vr;
    auto& position_displacement=f.disp;
    auto& position_angle=f.angle;
    auto& position_island_scale=f.scale;
    auto& metrics=f.m;
    auto count=bodies_.size();
    const auto& config_=f.cfg;
    const double h=f.h,shared_half_margin=f.half;
    const auto projectPositionRow=[](const auto&... args) {return Access::project(args...);};
"""


def fusion():
    # The original seed tape is independently pinned during export. Here
    # we measure the complete step, with no extra per-row debug store.
    text=hybrid_source()
    text=replace(text,",std::vector<Reaction>& saved","")
    text=replace(text,"        for(std::size_t i=0;i<f.rows.size();++i)saved[i]=reaction(f.rows[i]);\n","")
    text=replace(text,"const auto report=[&](std::size_t i,const Row& r){saved[i]=reaction(r);};",
                 "const auto report=[](std::size_t,const Row&){};")
    a=text.index("    const auto h=f.h;")
    b=text.index("    std::vector<Motion> state",a)
    text=text[:a]+"    const auto h=f.h;\n    const auto& config_=f.cfg;\n"+text[b:]
    text=replace(text,"        if constexpr(reuse)fixed_sweeps::cached", "        fixed_sweeps::cached")
    text=replace(text,"        else solveVelocities(subset,endpoint,inertia);\n","")
    return text


def generate(mode):
    src=stock()
    code=baseline().split("void baseline(Frame& frame) {")[0]
    if mode=="hybrid":
        code+=fusion()
    code+=PRELUDE
    code+=part(src,"    const auto recordMotion=[&]","    const auto addStats=[&]").replace(
        "body.map.voxelSize()","f.size[body.id]")
    code+=part(src,"void World::validateFinite() const {","void World::validateDiscoveredPair(").replace(
        "void World::validateFinite() const {","    const auto validateFinite=[&] {")+";\n"
    code+=part(src,"    const auto updateAnchor=[&]","    std::vector<Mat3> inverse_inertia(count);")
    if mode=="base":
        code+=part(src,"    const auto solveVelocities=[&]","    const auto hydrate=[&]")
    run=part(src,"        const auto velocity_start=Clock::now();",
             "        if(substep+1==config_.substeps)final_rows=std::move(constraints);")
    run=replace(run,"        const auto velocity_start=Clock::now();","        stopwatch.start();")
    first=run.index("        if(config_.research_contact_blocks)")
    end=run.index("        std::map<ContactKey,CachedImpulse> next_impulses;")
    core=run[first:end] if mode=="base" else "        fusedSolve<true>(f,narrowphase_executor_.get(),metrics.blocks);\n"
    run=run[:first]+"        stopwatch.mark(0);\n"+core+"        stopwatch.mark(1);\n"+run[end:]
    run=replace(run,"a.map.revision()","f.revision[a.id]")
    run=replace(run,"b.map.revision()","f.revision[b.id]")
    target="        solved_impulses=std::move(next_impulses);"
    run=replace(run,target,target+"\n        stopwatch.mark(2);")
    run=replace(run,"metrics.solver_ms+=elapsed(velocity_start);","stopwatch.mark(3);")
    run=replace(run,"        const auto position_island_start=Clock::now();","")
    run=replace(run,"metrics.solver_ms+=elapsed(position_island_start);","stopwatch.mark(4);")
    run=replace(run,"            const auto position_start=Clock::now();","")
    run=replace(run,"            metrics.solver_ms+=elapsed(position_start);","")
    return code+run+"        stopwatch.mark(5);\n}\n"


def build(target,code):
    target.mkdir(parents=True)
    (target/"post_generated.hpp").write_text(code)
    subprocess.run([*FLAGS,"-Wall","-Wextra","-Wpedantic","-I"+str(target),HERE/"post_replay.cpp",
                    "build/world.o",*OBJECTS,"-o",target/"run"],cwd=ROOT,check=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode",choices=["base","hybrid"])
    p.add_argument("out",type=Path)
    a=p.parse_args()
    build(a.out.resolve(),generate(a.mode))
