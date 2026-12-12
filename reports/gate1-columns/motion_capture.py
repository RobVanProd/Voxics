#!/usr/bin/env python3
"""Export motion snapshots only; the SAT audit reads them in a separate executable."""
from pathlib import Path
from hashlib import sha256
import argparse
import subprocess

from control_corpus import HORIZON_PIN, PIN
from verify import require

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent

START = r'''
        // A separate process will build its own occupancy frames from these numbers.
        const auto sample_motion = [&](unsigned phase) {
            std::clog.precision(17);
            std::clog<<"F "<<tick_+1<<' '<<substep<<' '<<phase<<'\n';
            for (const auto& body:bodies_) if (!body.is_static) {
                const auto p=body.position;const auto q=body.orientation;
                const auto i=body.id;
                std::clog<<i<<' '<<p.x<<' '<<p.y<<' '<<p.z<<' '<<q.w<<' '<<q.x<<' '<<q.y<<' '<<q.z
                    <<' '<<actual_motion[i]<<' '<<discovery_travel[i]+shared_half_margin
                    <<' '<<envelope_exceeded_substep[i]<<'\n';
            }
            if (!phase) {
                std::clog<<queried_pairs.size()<<' '<<constraints.size()<<'\n';
                for (const auto& pair:queried_pairs)std::clog<<pair.a<<' '<<pair.b<<'\n';
                for (const auto& row:constraints)std::clog<<row.key.a<<' '<<row.key.b<<'\n';
            }
        };
        sample_motion(0);'''


def copy(horizon=False):
    world = ROOT/"src/world.cpp"
    require(sha256(world.read_bytes()).hexdigest() == (HORIZON_PIN if horizon else PIN), "unreviewed World")
    text = world.read_text()
    for line, hook in (("auto constraints=discover(substep);", START),
                       ("metrics.solver_ms+=elapsed(velocity_start);", "\n        sample_motion(1);"),
                       ("metrics.solver_ms+=elapsed(position_start);", "\n            sample_motion(2+iteration);")):
        require(text.count(line) == 1, "capture anchor "+line)
        text = text.replace(line, line+hook)
    return "#include <iostream>\n"+text


def run(folder, horizon=False):
    folder.mkdir(parents=True)
    world = folder/"motion.cpp"
    world.write_text(copy(horizon))
    choice = "--research-load-horizon" if horizon else "--research-contact-blocks"
    source = (HERE/"observe.cpp").read_text()
    needle = '{"full",0,0,6,360}'
    require(source.count(needle) == 1, "wrong full observer")
    observer = folder/"first40.cpp"
    observer.write_text(source.replace(needle, '{"full",0,0,6,40}'))
    flags = ["c++", "-O3", "-DNDEBUG", "-std=c++20", "-ffp-contract=off", "-pthread",
             "-Iinclude", "-Itests", "-Isrc", "-I"+str(HERE)]
    objects = ["build/"+name+".o" for name in ("brickmap", "collision", "manifold", "plane", "narrowphase_executor")]
    subprocess.run([*flags, observer, world, *objects, "-o", folder/"capture"], cwd=ROOT, check=True)
    for mode in ("stock", "block"):
        with (folder/(mode+".trace")).open("w") as h, (folder/(mode+".motion")).open("w") as poses:
            subprocess.run([folder/"capture", "full", "4", *([choice] if mode == "block" else [])],
                           stdout=h, stderr=poses, check=True)
    subprocess.run([*flags, HERE/"motion_sat.cpp", *objects, "build/world.o", "-o", folder/"audit"],
                   cwd=ROOT, check=True)
    for mode in ("stock", "block"):
        with (folder/(mode+".motion")).open("r") as poses, (folder/(mode+".sweep")).open("w") as out:
            subprocess.run([folder/"audit"], stdin=poses, stdout=out, check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--horizon", action="store_true")
    args = parser.parse_args()
    run(args.output.resolve(), args.horizon)
