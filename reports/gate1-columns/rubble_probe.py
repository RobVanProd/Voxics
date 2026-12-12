#!/usr/bin/env python3
"""Direct R4A repeat-impact reproduction plus a detached proposal census.

Link the original Release library. Change one config bit, add telemetry,
catch and preserve the original failure. Then repeat with a read-only tap on
the dispatcher. A shadow stock proposal never enters the engine's rows.
"""
import argparse
from collections import Counter
import csv
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
import subprocess

from control_corpus import HORIZON_PIN, PIN, ROOT
from verify import require

PROBE = r'''
            std::clog.precision(17);
            std::clog<<"H "<<workers<<' '<<hit[0]<<hit[1]<<' '<<repeat<<' '<<t+1<<' '<<w.stateHash()
              <<' '<<metrics.blocks.impact_accepts<<' '<<metrics.blocks.load_accepts<<'\n';
            if(workers==1 && !repeat && hit[0] && hit[1]) {
                for(const auto& b:w.bodies())if(!b.is_static) {
                    const auto x=b.position;const auto q=b.orientation;
                    const auto v=b.linear_velocity;const auto o=b.angular_velocity;
                    std::clog<<"B "<<t+1<<' '<<b.id<<' '<<b.sleeping<<' '<<b.sleep_timer
                      <<' '<<x.x<<' '<<x.y<<' '<<x.z<<' '<<q.w<<' '<<q.x<<' '<<q.y<<' '<<q.z
                      <<' '<<v.x<<' '<<v.y<<' '<<v.z<<' '<<o.x<<' '<<o.y<<' '<<o.z<<'\n';
                }
            }
'''

SHADOW = r'''
        if (!config_.research_contact_blocks) {
            auto copy=constraints;
            ContactBlockMetrics discarded{};
            contact_dispatch::initialize<UnionFind>(copy,bodies_,inverse_inertia,solved_impulses,
                                                      config_,h,narrowphase_executor_.get(),discarded);
        }
'''

TAP = r'''
        std::clog<<"J "<<job.turnover<<' '<<job.indices.size();
        for(auto j:job.indices) std::clog<<' '<<rows[j].key.a<<' '<<rows[j].key.b;
        std::clog<<'\n';
'''


def replace(text, needle, new):
    require(text.count(needle) == 1, "wrong observer anchor "+needle)
    return text.replace(needle, new)


def generate(folder, horizon=False):
    test = ROOT/"tests/test_rubble_repeat.cpp"
    dispatch = ROOT/"src/research/contact_dispatch.hpp"
    world = ROOT/"src/world.cpp"
    for path, expected in [
            (test, "d9106281d5e684f100266e3e8860002635ceae083ef6e5092e84b34c6c2e639e"),
            (dispatch, "cd54bf55263785414f9cab449599057b35426d4aefc521fdcd3f892c3fd60552" if horizon else
                       "8fd830606ba8898a35641ff67370063d110d155eeac52eb5018bff1b39569c9f"),
            (world, HORIZON_PIN if horizon else PIN)]:
        require(sha256(path.read_bytes()).hexdigest() == expected, "unexpected source "+str(path))
    case = replace(test.read_text(), "    World w(cfg);",
                   "    cfg.research_contact_blocks=PRP_BLOCKS;\n    World w(cfg);")
    if horizon:
        case = replace(case, "    World w(cfg);", "    cfg.research_load_horizon=PRP_BLOCKS;\n    World w(cfg);")
    anchor = "            result.old_poses.push_back(oldPoses());"
    case = replace(case, anchor, anchor+PROBE)
    case = replace(case, "int main(){", "int main()try{")
    case += ' catch(const std::exception& e){ std::cerr<<"FAIL "<<e.what()<<"\\n";return 1; }\n'
    (folder/"case.cpp").write_text(case)
    anchor = "        if(job.turnover)++stats.impact_accepts;else ++stats.load_accepts;"
    (folder/"dispatch.hpp").write_text(replace(dispatch.read_text(), anchor, anchor+TAP))
    src = replace(world.read_text(), '#include "research/contact_dispatch.hpp"',
                  '#include <iostream>\n#include "dispatch.hpp"')
    anchor = "        if(config_.research_contact_blocks)\n            contact_dispatch::initialize"
    (folder/"tap.cpp").write_text(replace(src, anchor, SHADOW+anchor))


def run(folder, build, horizon=False):
    folder.mkdir(parents=True)
    generate(folder, horizon)
    flags = ["c++", "-O3", "-DNDEBUG", "-ffp-contract=off", "-std=c++20", "-Iinclude", "-Itests",
             "-Isrc", "-Isrc/research", "-pthread"]
    libs = [build/("libvoxics"+k+".a") for k in ("_lab_support_graph", "_lab_live_split", "_lab_fragments",
                                                "_lab_connectivity", "")]
    subprocess.run([*flags, "-c", folder/"tap.cpp", "-o", folder/"tap.o"], cwd=ROOT, check=True)
    for mode in ("stock", "block"):
        obj = folder/(mode+".o")
        subprocess.run([*flags, "-DPRP_BLOCKS="+str(int(mode == "block")), "-c", folder/"case.cpp", "-o", obj],
                       cwd=ROOT, check=True)
        for tap in (False, True):
            key = mode+("-tap" if tap else "")
            subprocess.run([*flags, obj, *([folder/"tap.o"] if tap else []), *libs, "-o", folder/key],
                           cwd=ROOT, check=True)
            with (folder/(key+".out")).open("w") as out, (folder/(key+".trace")).open("w") as err:
                r = subprocess.run([folder/key], stdout=out, stderr=err)
            require(r.returncode in (0, 1), "unexpected process termination")
            (folder/(key+".exit")).write_text(str(r.returncode))

def pile_census(folder, build, full, horizon=False):
    if build:
        subprocess.run(["c++", "-O3", "-DNDEBUG", "-std=c++20", "-ffp-contract=off", "-Iinclude", "-Itests",
                        "-pthread", ROOT/"reports/gate1-columns/observe.cpp", folder/"tap.o", build/"libvoxics.a",
                        "-o", folder/"pile"], cwd=ROOT, check=True)
        with (folder/"full.trace").open("w") as out, (folder/"full.jobs").open("w") as err:
            subprocess.run([folder/"pile", "full", "4",
                            "--research-load-horizon" if horizon else "--research-contact-blocks"], stdout=out,
                           stderr=err, check=True)
    raw = full.read_bytes()
    require((folder/"full.trace").read_bytes() == raw, "tap changed pile")
    text = (folder/"full.jobs").read_bytes()
    totals, short_roots = Counter(), Counter()
    records = iter(text.decode().splitlines())
    for line in raw.decode().splitlines():
        if not line.startswith("R,"):
            continue
        _, tick, _, impact, _, load, *_ = line.split(",")
        actual = Counter()
        for _ in range(int(impact)+int(load)):
            tag, turn, count, *pairs = next(records).split()
            require(tag == "J" and len(pairs) == 2*int(count), "pile job parse")
            actual[turn] += 1
            if int(turn):
                totals["impact"] += 1
                continue
            links = Counter(zip(pairs[::2], pairs[1::2]))
            require(all(c == 4 for c in links.values()) and "0" in pairs, "pile load topology")
            totals["load_"+str(len(links))] += 1
            if len(links)<=4:
                roots = [b for a, b in links if a == "0"]
                require(len(roots) == 1, "wrong floor roots")
                short_roots[roots[0]+":"+tick] += 1
        require(actual["1"] == int(impact) and actual["0"] == int(load), "wrong pile job count")
    require(next(records, None) is None, "unexpected pile job suffix")
    return dict(jobs_sha256=sha256(text).hexdigest(), trace_sha256=sha256(raw).hexdigest(),
                accepted=totals, short_by_root_and_tick=short_roots)


def parse(folder, mode):
    read = lambda key, suffix: (folder/(key+"."+suffix)).read_text()
    for suffix in ("out", "exit"):
        require(read(mode, suffix) == read(mode+"-tap", suffix), mode+" output drift")
    materials = read(mode, "trace")
    tapped = read(mode+"-tap", "trace")
    require("".join(line for line in tapped.splitlines(keepends=True) if not line.startswith("J ")) == materials,
            mode+" complete hashes, poses or failure differ")
    poses = {}
    jobs, totals, records, pending = {}, {}, Counter(), []
    periods = [(1, 220), (221, 248), (249, 620), (621, 654), (655, 1000)]
    distribution = {f"{a}:{b}": Counter() for a, b in periods}
    note = None
    for line in tapped.splitlines():
        tag, *fields = line.split()
        if tag == "J":
            impact, count, *pairs = map(int, fields)
            require(count*2 == len(pairs), "invalid shadow job")
            label = "impact" if impact else "load_"+str(count//4)
            if not impact:
                links = Counter(zip(pairs[::2], pairs[1::2]))
                require(count % 4 == 0 and all(v == 4 for v in links.values()) and 0 in pairs and
                        len(set(pairs)) == len(links)+1, "not a chain")
            pending.append(label)
        elif tag == "H":
            workers, layout, repeat, t, state, impacts, loads = fields
            counts = Counter(pending)
            pending.clear()
            if mode == "block":
                require(int(impacts) == counts["impact"] and int(loads) == counts.total()-int(impacts),
                        "accepted job tally")
            else:
                require(int(impacts) == int(loads) == 0, "shadow altered live stock")
            k = (workers, layout, repeat)
            records[k] += 1
            require(records[k] == int(t), "missing tick")
            if workers == "1" and repeat == "0":
                totals.setdefault(layout, Counter()).update(counts)
                if layout == "11" and counts:
                    jobs[int(t)] = dict(counts)
                    start, end = next((a, b) for a, b in periods if a <= int(t) <= b)
                    distribution[f"{start}:{end}"].update(counts)
        elif tag == "B":
            t, i, *pose = fields
            require((int(t), int(i)) not in poses, "duplicate pose")
            poses[int(t), int(i)] = pose
        elif tag == "FAIL":
            note = " ".join(fields)
        else:
            raise ValueError(tag)
    require(not pending and all(v == 1000 for v in records.values()) and (len(records) in (1, 12)),
            "incomplete run")
    outcome = int(read(mode, "exit"))
    require((note is None) == (outcome == 0), "exit mismatch")
    layout11 = list(csv.DictReader(StringIO(read(mode, "out"))))[:2]
    return poses, dict(direct_exit=outcome, failure=note, completed_1000_tick_runs=len(records),
                       direct_sha256=sha256(materials.encode()).hexdigest(),
                       tapped_sha256=sha256(tapped.encode()).hexdigest(),
                       first_job=min(jobs) if jobs else None, last_job=max(jobs) if jobs else None,
                       accepted_by_layout=totals, two_hit_by_phase=distribution, displacements=layout11)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("--run", type=Path, help="path to a Release research correctness build")
    p.add_argument("--full-trace", type=Path, help="Selected full-4.trace to compare to a tapped capture")
    p.add_argument("--horizon", action="store_true")
    args = p.parse_args()
    folder = args.directory.resolve()
    if args.run:
        run(folder, args.run.resolve(), args.horizon)
    a, stock = parse(folder, "stock")
    b, block = parse(folder, "block")
    require(a.keys() == b.keys() and len(a) > 3000, "incomplete pose comparison")
    first = min(((t, i) for t, i in a if a[t, i] != b[t, i]), default=None)
    if args.horizon:
        require(first is None and stock["completed_1000_tick_runs"] == block["completed_1000_tick_runs"] == 12
                and stock["direct_exit"] == block["direct_exit"] == 0 and block["first_job"] is None,
                "rubble did not recover stock poses and all controls")
    at_release = {t: sorted(i for k, i in a if k == t and a[t, i] != b[t, i]) for t in (220, 620)}
    pile = pile_census(folder, args.run.resolve() if args.run else None, args.full_trace, args.horizon) if args.full_trace else None
    print(json.dumps(dict(stock=stock, block=block, first_pose_difference=first, different_by_release=at_release,
                          pile=pile,
                          scope="Stock jobs are detached outputs, never committed. Block jobs are live. "
                                "All counts by layout use the initial 1-worker trial."),
                     sort_keys=True, indent=2))


if __name__ == "__main__":
    main()
