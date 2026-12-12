#!/usr/bin/env python3
"""Native component velocities vs frozen R4B solver, dispatch and contact tapes."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess as sp

from ownership import MODES
from error_order import EXTRA
from row_capture import FLAGS,ROOT,HERE,require,replace,part,HORIZON_PIN
from pair_report import sha

DISPATCH="cd54bf55263785414f9cab449599057b35426d4aefc521fdcd3f892c3fd60552"
TAPE="0d7a44b96a7f86444ce733d2d5a09261dc80b8d72aaff719e7315d52a7e6c52f"
VALID="plans 512 rows 62210 load 1556 impact 273 seeded 28868 capacity 68 mixed 256 corruptions 2048 guard_probes 16"
ERROR="plans 1024 late 904 singular 556 rows 21042 mismatches 0 0 0 0 reuses 34 34 34 34"


def old_source(base):
    world=base/"src/world.cpp"
    dispatch=base/"src/research/contact_dispatch.hpp"
    require(sha(world)==HORIZON_PIN and sha(dispatch)==DISPATCH,"need the original R4B source pair")
    src=world.read_text()
    serial=(part(src,"struct UnionFind {","void hashWord(")
           +part(src,"struct VelocityEndpoint {","} // namespace")
           +"""void baseline(auto& frame) {
    auto& bodies_=frame.bodies;
    auto& constraints=frame.rows;
    const auto& inverse_inertia=frame.inertia;
    const auto& config_=frame.cfg;
    const auto h=frame.h;
"""
           +part(src,"    const auto solveVelocities=[&]","    const auto hydrate=[&]")
           +part(src,"        solveVelocities(constraints,[&](BodyId id)", "        std::map<ContactKey,CachedImpulse> next_impulses;")
           +"}\n")
    return serial,dispatch.read_text().replace("voxics::contact_dispatch","voxics::reference_dispatch")


CALL=r"""
void native(auto& f, const auto& cache, DeterministicPairExecutor* executor,
            ContactBlockMetrics& stats,std::vector<Reaction>& saved) {
    const auto before=[&](std::size_t i,const Row& r){saved.at(i)=reaction(r);};
    const auto bytes=fixed_work::solve<UnionFind>(f.rows,f.bodies,f.inertia,cache,f.cfg,f.h,
                                                 executor,stats,velocityEndpoint,tangents,before);
    const auto floor=f.rows.size()*sizeof(fixed_work::Coefficients)
              +(executor&&!f.rows.empty()?f.bodies.size()*sizeof(fixed_work::Motion):0);
    demand(bytes>=floor && (!f.rows.empty() || !bytes),"wrong velocity workspace");
}
"""

TRACE=r"""
void run(const char* path,unsigned workers) {
    std::ifstream in(path,std::ios::binary);
    in.exceptions(std::ios::badbit|std::ios::failbit);
    ContactBlockMetrics flat{},map{};
    std::unique_ptr<DeterministicPairExecutor> executor;
    if(workers>1)executor=std::make_unique<DeterministicPairExecutor>(workers);
    std::size_t rows=0,mutations=0;
    for(unsigned i=0;i<1440;++i) {
        Frame f(in,i);
        f.cfg.narrowphase_threads=workers;
        if(!f.sub){flat={};map={};}
        {
            const auto cache=fixed_work::OrderedSlots<Key,CacheValue>(f.cache);
            std::vector<Reaction> saved(f.rows.size());
            if constexpr(native_path) {
                native(f,cache,executor.get(),flat,saved);
                demand(metrics(flat)==f.counters,"changed fused work");
            } else {
                contact_dispatch::initialize<UnionFind>(f.rows,f.bodies,f.inertia,f.cache,
                                                        f.cfg,f.h,executor.get(),map);
                for(std::size_t j=0;j<f.rows.size();++j)saved[j]=reaction(f.rows[j]);
                demand(metrics(map)==f.counters,"changed ordinary dispatch");
                baseline(f);
            }
            demand(saved==f.seeded,"changed seed");
            demand(sameRows(f.rows,f.solved) && sameVels(f,f.expected),"changed final post state");
            if(!f.rows.empty()) {
                saved[0][4]^=1;
                auto wrong=f.solved;
                wrong.back()[0]^=1;
                auto velocity=f.expected;
                velocity.back()[4]^=1;
                demand(saved!=f.seeded && !sameRows(f.rows,wrong) && !sameVels(f,velocity),"missed corruption");
                mutations+=3;
            }
        }
        rows+=f.rows.size();
    }
    demand(rows==231400 && mutations && in.peek()==std::char_traits<char>::eof(),"tape coverage");
    std::cout<<"PASS "<<native_path<<' '<<workers<<" 1440 "<<rows<<' '<<mutations<<'\n';
}
} // namespace
int main(int argc,char** argv)try {
    demand(argc==2,"expected velocity path");
    for(unsigned n:{1u,2u,4u,8u}){run<false>(argv[1],n);run<true>(argv[1],n);}
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
"""


def prepare(d,base):
    d.mkdir(parents=True)
    serial,prior=old_source(base)
    (d/"reference_dispatch.hpp").write_text(prior)
    (d/"serial.hpp").write_text(serial)
    (d/"fusion.hpp").write_text(CALL)
    includes='#include "research/fixed/velocity.hpp"\n#include "research/fixed/tick_history.hpp"\n'
    valid=(HERE/"ownership.cpp").read_text()
    valid=replace(valid,'#include "fused_rows.hpp"\n#include "ordered_history.hpp"',
                      includes+'#include "reference_dispatch.hpp"')
    valid=replace(valid,"fixed_sweeps::OrderedHistory<Key,CacheValue>","fixed_work::OrderedSlots<Key,CacheValue>")
    valid=replace(valid,"fusedSolve<true>(current,workers,counts,r.seed);",
                      "native(current,current.cache,workers,counts,r.seed);")
    valid=replace(valid,"contact_dispatch::initialize<UnionFind>","reference_dispatch::initialize<UnionFind>")
    (d/"valid.cpp").write_text(valid)
    (d/"guards.cpp").write_text(valid.split("int main()try {")[0]+(HERE/"error_order.cpp").read_text())
    head=(HERE/"row_replay.cpp").read_text().split("struct Footprint {")[0]
    head=replace(head,'#include "baseline.hpp"','#include "serial.hpp"\n#include "fusion.hpp"')
    (d/"trace.cpp").write_text(includes+head+"template<bool native_path>\n"+TRACE)


def build(d,mode,tape):
    require(sha(tape)==TAPE,"need R4B velocity tape")
    flags=EXTRA if mode=="threads" else MODES[mode]
    for stem in ("valid","guards","trace"):
        exe=d/(stem+"-"+mode)
        sp.run([*FLAGS,*flags,"-Isrc/research",d/(stem+".cpp"),ROOT/"src/brickmap.cpp",
                ROOT/"src/narrowphase_executor.cpp","-o",exe],cwd=ROOT,check=True)
        args=[exe,tape] if stem=="trace" else [exe]
        out=sp.check_output(args,text=True,env=dict(os.environ,TSAN_OPTIONS="halt_on_error=1"))
        print(mode,stem,out.strip().splitlines()[-1],flush=True)
        exe.with_suffix(".out").write_text(out)


def report(d):
    hashs={}
    for name in ("valid","guards","trace"):
        rows=[(d/f"{name}-{k}.out").read_bytes() for k in (*MODES,"threads")]
        require(len(set(rows))==1,"sanitizer disagreement")
        hashs[name]=sha256(rows[0]).hexdigest()
        lines=rows[0].decode().splitlines()
        if name=="valid":require(lines==[VALID],"lost ownership controls")
        elif name=="guards":
            require(len(lines)==5 and lines[-1]==ERROR,"incorrect guard counts")
            for i,x in enumerate(lines[:4]):
                require(x.split()==["first",str(1<<i)]+["SINGULAR_FRICTION_EFFECTIVE_MASS"]*2,"bad error order")
        else:
            require(len(lines)==8,"lost replay")
            counts=set()
            for j,x in enumerate(lines):
                label,kind,n,frames,total,bad=x.split()
                require(label=="PASS" and list(map(int,[kind,n,frames,total]))==[j%2,1<<(j//2),1440,231400],
                        "incomplete replay")
                counts.add(int(bad))
            require(len(counts)==1 and min(counts)>0,"fault coverage")
    print(json.dumps(dict(scope="Native response preflight. No World tick or pose feedback.",
       controls=dict(world=HORIZON_PIN,dispatch=DISPATCH,tape=TAPE),
       workers=[1,2,4,8],paths=["ordinary","fixed"],substeps=1440,rows=231400,
       mutations_per_path_and_worker=min(counts),ownership=VALID,guards=ERROR,
       stdout_sha256=hashs,binaries={p.name:sha(p) for p in sorted(d.glob("*-*")) if p.suffix==""}),indent=2))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=["prepare",*MODES,"threads","report"])
    p.add_argument("root",type=Path)
    p.add_argument("--previous",type=Path,default=Path("build/r8/previous"))
    p.add_argument("--tape",type=Path,default=Path("build/r5p/export/velocity.bin"))
    a=p.parse_args()
    if a.action=="prepare":prepare(a.root,a.previous)
    elif a.action=="report":report(a.root)
    else:build(a.root.resolve(),a.action,a.tape.resolve())
