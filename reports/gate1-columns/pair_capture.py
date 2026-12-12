#!/usr/bin/env python3
"""Export R4B pair calls for detached replay, or time phase boundaries on an unmodified response."""
import argparse
from hashlib import sha256
import os
from pathlib import Path
import subprocess

from control_corpus import HORIZON_PIN, ROOT
from verify import require

HERE = Path(__file__).resolve().parent
FLAGS = ["c++", "-O3", "-DNDEBUG", "-ffp-contract=off", "-std=c++20", "-pthread", "-Iinclude", "-Itests",
         "-Isrc", "-I"+str(HERE)]
OBJECTS = ["build/"+k+".o" for k in ("brickmap", "collision", "manifold", "plane", "narrowphase_executor")]
PHASES = ("setup", "broad", "queries", "hydrate", "rowsort", "velocity_setup", "seed", "velocity", "cache",
          "integrate", "groups", "position", "finite", "finish")


def replace(text, old, new):
    require(text.count(old) == 1, "source anchor "+old)
    return text.replace(old, new)


def export(text):
    insert = "            NarrowphaseStats& stats=output.stats;"
    text = replace(text, insert, insert+"\n            std::vector<Contact> raw;")
    text = replace(text, "collide(view_a,view_b,discovery_margin,stats,margin,nullptr,history_view)",
                   "collide(view_a,view_b,discovery_margin,stats,margin,&raw,history_view)")
    anchor = "            validateDiscoveredPair(pair,manifold,stats);"
    return '#include "pair_tape.hpp"\n'+replace(text, anchor, anchor+r"""
            if(config_.narrowphase_threads!=1 || !config_.research_load_horizon || config_.research_floor_support)
                throw std::runtime_error("invalid tape configuration");
            static prp_tape::Tape tape(std::getenv("VPRP_OUTPUT"));
            tape.append(tick_+1,substep,a.id,b.id,view_a.transform,view_b.transform,
                        discovery_margin,margin,history,stats,manifold,raw);""")


def timer(text):
    anchor = "    const auto tick_start=Clock::now();"
    text = replace(text, anchor, anchor+r"""
    auto previous_time=tick_start;
    std::array<double,14> splits{};
    const auto prp=[&](unsigned k) {
        const auto t=Clock::now();
        splits.at(k)+=std::chrono::duration<double,std::milli>(t-previous_time).count();
        previous_time=t;
    };""")
    for name, line in (
        ("setup", "const auto broad_start=Clock::now();"),
        ("broad", "const auto narrow_start=Clock::now();"),
        ("queries", "const std::size_t possible_concurrent="),
        ("hydrate", "std::sort(result.begin(),result.end(),[](const Constraint&"),
        ("rowsort", "const auto velocity_start=Clock::now();"),
        ("velocity_setup", "if(config_.research_contact_blocks)\n            contact_dispatch::initialize"),
        ("seed", "solveVelocities(constraints,"),
        ("velocity", "std::map<ContactKey,CachedImpulse> next_impulses;"),
        ("cache", "solved_impulses=std::move(next_impulses);"),
        ("integrate", "const auto position_island_start=Clock::now();"),
        ("groups", "metrics.solver_ms+=elapsed(position_island_start);"),
        ("position", "metrics.solver_ms+=elapsed(position_start);"),
        ("finite", "if(substep+1==config_.substeps)final_rows="),
        ("finish", "metrics.tick_ms=elapsed(tick_start);")):
        text = replace(text, line, "prp("+str(PHASES.index(name))+");\n        "+line)
    return "#include <iostream>\n"+replace(text, "    return metrics;", r"""    std::clog.precision(17);
    std::clog<<tick_<<' '<<metrics.tick_ms;
    for(double s:splits)std::clog<<' '<<s;
    std::clog<<'\n';
    return metrics;""")


def compile_target(directory, mode):
    path = ROOT/"src/world.cpp"
    require(sha256(path.read_bytes()).hexdigest() == HORIZON_PIN, "unreviewed World")
    directory.mkdir(parents=True)
    source = directory/"world.cpp"
    source.write_text((export if mode == "export" else timer)(path.read_text()))
    observer = directory/"observe.cpp"
    original = (HERE/"observe.cpp").read_text()
    allow = 'std::string_view(argv[2])=="4"'
    observer.write_text(replace(original, allow, allow+' || std::string_view(argv[2])=="8"'))
    subprocess.run([*FLAGS, observer, source, *OBJECTS, "-o", directory/"observe"], cwd=ROOT, check=True)


def run(directory, workers, mode):
    env = dict(os.environ, VPRP_OUTPUT=str(directory))
    require(mode == "timer" or workers == 1, "single-thread export only")
    with (directory/(str(workers)+".trace")).open("x") as trace, (directory/(str(workers)+".times")).open("x") as times:
        subprocess.run([directory/"observe", "full", str(workers), "--research-load-horizon"],
                       stdout=trace, stderr=times, env=env, check=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode", choices=("export", "timer"))
    p.add_argument("directory", type=Path)
    p.add_argument("--build-only", action="store_true")
    p.add_argument("--execute-only", action="store_true")
    args = p.parse_args()
    directory = args.directory.resolve()
    if not args.execute_only:
        compile_target(directory, args.mode)
    if not args.build_only:
        for n in ([1] if args.mode == "export" else [8, 1]):
            run(directory, n, args.mode)
