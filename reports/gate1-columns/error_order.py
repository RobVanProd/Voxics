#!/usr/bin/env python3
"""Select a malformed mass diagnostic by canonical contact row, not component owner."""
import argparse
import json
import os
import subprocess
from pathlib import Path

from ownership import MODES
from pair_capture import FLAGS, ROOT, HERE, require, replace
from row_capture import baseline
from row_fusion import hybrid_source
from pair_report import sha

EXTRA = ["-O1","-g1","-fno-omit-frame-pointer","-fsanitize=thread","-fno-sanitize-recover=all","-no-pie"]


def ordered_sweeps(text):
    text=replace(text, "struct Coefficients {", """struct Failure {
    std::size_t row{};
    const char* reason{};
};

struct Coefficients {""")
    text=replace(text, "Coefficients* buffer) {", """Coefficients* buffer,Failure* failure=nullptr) {
    const auto guard=[&](std::size_t row,const char* reason) {
        if(!failure)throw std::runtime_error(reason);
        *failure={row,reason};
        return false;
    };""")
    for message in ("NONPOSITIVE_CONTACT_EFFECTIVE_MASS","SINGULAR_FRICTION_EFFECTIVE_MASS"):
        text=replace(text,'throw std::runtime_error("'+message+'")','return guard(i-1,"'+message+'")')
    return replace(text, """    };
    if(cfg.velocity_iterations) {
        sweep.template operator()<true>();""","""        return true;
    };
    if(cfg.velocity_iterations && sweep.template operator()<true>()) {""")


def ordered_components(text):
    text=replace(text,"    bool eligible{};","    bool eligible{};\n    fixed_sweeps::Failure failure{};")
    text=replace(text,"solve(local,owner.first);","solve(local,owner.first,&owner.failure);")
    return replace(text,"    for(const auto& owner:jobs) {","""    // Each owner preserves global order within its own span. The first
    // failed mass diagnostic in serial order is the least global index.
    fixed_sweeps::Failure first{};
    for(const auto& owner:jobs)if(owner.failure.reason) {
        const auto index=owner.job.indices[owner.failure.row];
        if(!first.reason || index<first.row)first={index,owner.failure.reason};
    }
    if(first.reason)throw std::runtime_error(first.reason);
    for(const auto& owner:jobs) {""")


def ordered_hybrid(text):
    text=replace(text,"auto& subset,std::size_t first) {","auto& subset,std::size_t first,fixed_sweeps::Failure* failure) {")
    return replace(text,"memo.data()+first);","memo.data()+first,failure);")


def prepare(d,corrected):
    d.mkdir(parents=True)
    serial=replace(baseline(),"void baseline(Frame& frame)","void baseline(Plan& frame)")
    hybrid=replace(hybrid_source(),"void fusedSolve(Frame& f","void fusedSolve(Scratch& f")
    sweeps=(HERE/"velocity_work.hpp").read_text()
    fused=(HERE/"fused_rows.hpp").read_text()
    (d/"serial.hpp").write_text(serial)
    (d/"fusion.hpp").write_text(ordered_hybrid(hybrid) if corrected else hybrid)
    (d/"velocity_work.hpp").write_text(ordered_sweeps(sweeps) if corrected else sweeps)
    (d/"fused_rows.hpp").write_text(ordered_components(fused) if corrected else fused)
    valid=(HERE/"ownership.cpp").read_text()
    (d/"valid.cpp").write_text(valid)
    (d/"guards.cpp").write_text(valid.split("int main()try {")[0]+(HERE/"error_order.cpp").read_text())


def run(d,prefix,label,flags):
    exe=d/(prefix+"-"+label)
    subprocess.run([*FLAGS,*flags,"-I"+str(d),d/(prefix+".cpp"),ROOT/"src/narrowphase_executor.cpp",
                    ROOT/"src/brickmap.cpp","-Wall","-Wextra","-Wpedantic","-o",exe],check=True,cwd=ROOT)
    out=subprocess.check_output([exe],text=True,env=dict(os.environ,TSAN_OPTIONS="halt_on_error=1"))
    print(exe.name,out.strip(),flush=True)
    exe.with_suffix(".out").write_text(out)


def build(root):
    prepare(root/"stock",False)
    prepare(root/"guard",True)
    run(root/"stock","guards","release",[])
    for name,flags in MODES.items():
        for prefix in ("guards","valid"):
            run(root/"guard",prefix,name,flags)


def threads(root):
    for prefix in ("guards","valid"):
        run(root/"guard",prefix,"threads",EXTRA)


def report(root):
    d=root/"guard"
    for prefix in ("guards","valid"):
        require(len({(d/(prefix+"-"+mode+".out")).read_text() for mode in [*MODES,"threads"]})==1,
                "sanitizer discrepancy")
    cases={}
    for mode in ("stock","guard"):
        lines=(root/mode/"guards-release.out").read_text().strip().splitlines()
        require(len(lines)==5,"missing input")
        for j,line in enumerate(lines[:4]):
            expected="SINGULAR_FRICTION_EFFECTIVE_MASS"
            got="NONPOSITIVE_CONTACT_EFFECTIVE_MASS" if mode=="stock" and j else expected
            require(line.split()==["first",str(1<<j),expected,got],"first example changed")
        a=lines[-1].split()
        require(" ".join(a[:9])=="plans 1024 late 904 singular 556 rows 21042 mismatches" and
                a[13:]==["reuses","34","34","34","34"],"bad corpus")
        failures=list(map(int,a[9:13]))
        require(failures==([0,261,261,261] if mode=="stock" else [0]*4),"wrong failure order")
        cases[mode]=failures
    words=(d/"valid-release.out").read_text().strip().split()
    valid={k:int(v) for k,v in zip(words[::2],words[1::2],strict=True)}
    require(valid==dict(plans=512,rows=62210,load=1556,impact=273,seeded=28868,capacity=68,mixed=256,
                        corruptions=2048,guard_probes=16),"lost a valid control")
    print(json.dumps(dict(scope="Detached solver; malformed effective masses only.",workers=[1,2,4,8],
        malformed_plans=1024,bad_after_first_row=904,first_singular=556,rows=21042,
        executor_reuse_checks_per_worker_count=34,mismatches=cases,ownership=valid,
        sources={p.name:sha(p) for p in sorted(d.glob("*.hpp"))},
        binaries={p.name:sha(p) for p in sorted(d.glob("*-*")) if p.suffix==""}),indent=2))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=["build","threads","report"])
    p.add_argument("root",type=Path)
    a=p.parse_args()
    globals()[a.action](a.root.resolve())
