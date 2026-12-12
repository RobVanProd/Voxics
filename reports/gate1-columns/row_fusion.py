#!/usr/bin/env python3
"""Fuse seed and velocity jobs on recorded inputs, checking seeded and post-solve reactions."""
import argparse
from pathlib import Path
import subprocess
from row_capture import FLAGS, ROOT, HERE, baseline, replace

IMPLEMENTATION=r"""
struct alignas(64) Motion {Vec3 v,w;};
template<bool reuse>
void fusedSolve(Frame& f,DeterministicPairExecutor* workers,ContactBlockMetrics& stats,std::vector<Reaction>& saved) {
    if(f.rows.empty())return;
    const auto h=f.h;
    const auto& config_=f.cfg;
VELOCITY_SOURCE
    std::vector<Motion> state(f.bodies.size());
    for(const auto& b:f.bodies)state[b.id]={b.linear_velocity,b.angular_velocity};
    std::vector<fixed_sweeps::Coefficients> memo;
    if constexpr(reuse)memo.resize(f.rows.size());
    const auto endpoint=[&](BodyId id) {return velocityEndpoint(f.bodies[id],state[id].v,state[id].w);};
    const auto inertia=[&](BodyId id)->const Mat3& {return f.inertia[id];};
    const auto solve=[&](auto& subset,std::size_t first) {
        if constexpr(reuse)fixed_sweeps::cached(subset,endpoint,inertia,tangents,h,config_,memo.data()+first);
        else solveVelocities(subset,endpoint,inertia);
    };
    const auto report=[&](std::size_t i,const Row& r){saved[i]=reaction(r);};
    contact_dispatch::fused<UnionFind>(f.rows,f.bodies,f.inertia,f.cache,config_,h,workers,stats,solve,report);
    for(auto& b:f.bodies)if(!b.is_static) {
        b.linear_velocity=state[b.id].v;
        b.angular_velocity=state[b.id].w;
    }
}
"""


def fused_source():
    code=baseline()
    i=code.index("    const auto solveVelocities=[&]")
    j=code.index("        solveVelocities(constraints,")
    return replace(IMPLEMENTATION,"VELOCITY_SOURCE",code[i:j])


def hybrid_source():
    return replace(fused_source(),"    const auto h=f.h;", """    if(!workers){
        contact_dispatch::initialize<UnionFind>(f.rows,f.bodies,f.inertia,f.cache,f.cfg,f.h,nullptr,stats);
        for(std::size_t i=0;i<f.rows.size();++i)saved[i]=reaction(f.rows[i]);
        std::vector<fixed_sweeps::Coefficients> work(f.rows.size());
        const auto endpoint=[&](BodyId k) {
            auto& b=f.bodies[k];
            return velocityEndpoint(b,b.linear_velocity,b.angular_velocity);
        };
        const auto inertia=[&](BodyId k)->const Mat3& {return f.inertia[k];};
        fixed_sweeps::cached(f.rows,endpoint,inertia,tangents,f.h,f.cfg,work.data());
        return;
    }
    const auto h=f.h;""")


def generate(out,mode):
    out.mkdir(parents=True)
    code=baseline()
    code=code[:code.index("void baseline(Frame& frame) {")]+(hybrid_source() if mode=="hybrid" else fused_source())
    src=(HERE/"row_replay.cpp").read_text()
    i=src.index("void solve(Frame& f,")
    j=src.index("long long ns(",i)
    src=src[:i]+src[j:]
    i=src.index("        const auto a=Clock::now();")
    j=src.index("        demand(metrics(stats)",i)
    src=src[:i]+"""        std::vector<Reaction> saved(f.rows.size());
        const auto a=Clock::now(),seed_end=a,b=a;
        fusedSolve<"""+("true" if mode!="direct" else "false")+""">(f,executor.get(),stats,saved);
        const auto c=Clock::now();
        demand(saved==f.seeded,"seed reaction mismatch");
        if(!challenged && !f.rows.empty()) {
            auto wrong=f.seeded;
            wrong[0][4]^=1;
            demand(saved!=wrong,"seed mutation missed");
        }
"""+src[j:]
    (out/"baseline.hpp").write_text(code)
    (out/"main.cpp").write_text('#include "fused_rows.hpp"\n'+src)
    subprocess.run([*FLAGS,"-Wall","-Wextra","-Wpedantic",out/"main.cpp",
                    "build/brickmap.o","build/narrowphase_executor.o","-o",out/"run"],cwd=ROOT,check=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode",choices=["memo","direct","hybrid"])
    p.add_argument("out",type=Path)
    args=p.parse_args()
    generate(args.out.resolve(),args.mode)
