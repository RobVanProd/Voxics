#!/usr/bin/env python3
"""Exercise R4A, R4B or PRP-04 C01 on the unmodified research test corpus in an isolated build.

A test-only constructor adapter selects the opt-in on legacy World users.
No in-tree source, input, oracle, test assertion or acceptance limit is changed.
The explicit paired-mode test continues to control its own selection.
"""
from collections import Counter
from hashlib import sha256
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

from verify import require

ROOT = Path(__file__).resolve().parents[2]
LINKED_PIN = "088415c5a8670546c4c35f783ab74dd288bf868f9da8365ac3514d13318f6fb1"
HORIZON_PIN = "f578c352ff8abb42559fe89daa058f9651046581f615a6191e24f344093a8188"
PIN = "fc58c8a3841114f3f57ef2ec0d4b728115a74836d91fb303b4ffe47d9219bb1e"
FIELDS = "ticks floor_flag no_sleep impact_trials impact_accepts load_trials load_accepts seeded_rows".split()

CMAKE = r"""
# Instrumented copy ONLY. contact_blocks and coverage deliberately check enabled vs disabled modes.
# They still run with their original configuration assertions.
get_property(suite DIRECTORY PROPERTY TESTS)
foreach(case IN LISTS suite)
    if(NOT case STREQUAL "contact_blocks" AND NOT case STREQUAL "coverage")
        set_property(TEST ${case} APPEND PROPERTY ENVIRONMENT
                     "PRP02_CONTROL=${CMAKE_BINARY_DIR}/counts/${case}.dat")
    endif()
endforeach()
"""

CPP = r"""
#include <cstdio>
#include <cstdlib>
#include <mutex>

namespace {
struct Completed {
    std::mutex lock;
    std::uint64_t ticks{}, floor{}, no_sleep{}, it{}, ia{}, lt{}, la{}, seeded{};
    void add(const voxics::WorldConfig& cfg, const voxics::StepMetrics& row) {
        if (!cfg.research_contact_blocks) std::abort();
        std::lock_guard guard(lock);
        ++ticks; floor+=cfg.research_floor_support; no_sleep+=!cfg.sleep_enabled;
        it+=row.blocks.impact_trials; ia+=row.blocks.impact_accepts;
        lt+=row.blocks.load_trials; la+=row.blocks.load_accepts;
        seeded+=row.blocks.seeded_rows;
    }
    ~Completed(){
        // A CLI test may run multiple processes. Append one complete record per process.
        auto* out=std::fopen(std::getenv("PRP02_CONTROL"), "a");
        if (!out) std::abort();
        for (auto n:{ticks,floor,no_sleep,it,ia,lt,la,seeded})
            std::fprintf(out,"%llu ",static_cast<unsigned long long>(n));
        std::fputc(10,out);
        if (std::fclose(out)) std::abort();
    }
};
void record_completed_step(const voxics::WorldConfig& cfg, const voxics::StepMetrics& row) {
    if (!std::getenv("PRP02_CONTROL")) return;
    static Completed collector;
    collector.add(cfg,row);
}
} // anonymous
"""


def prepare(folder, horizon=False, fixed=False, linked=False):
    folder.mkdir(parents=True)
    src = folder/"copy"
    targets = ("CMakeLists.txt", "include", "src", "apps", "examples", "tests",
               "scripts", "reports/cycle5-column-check.cpp", "reports/repro_floor.cpp",
               "reports/repro_missing_contact.cpp", "reports/cycle3-final-failure-fixture.hpp",
               "reports/cycle5-attempt3-gate1.json", "reports/cycle5-attempt3-gate1.csv")
    subprocess.run(["git", "diff", "--exit-code", "HEAD", "--", *targets], cwd=ROOT, check=True)
    files = subprocess.check_output(["git", "ls-files", "-z", "--", *targets], cwd=ROOT).split(b"\0")
    for name in filter(None, files):
        path = Path(os.fsdecode(name))
        require(not path.is_absolute() and ".." not in path.parts and not (ROOT/path).is_symlink(), "unsafe path")
        dest = src/path
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes((ROOT/path).read_bytes())
    world = src/"src/world.cpp"
    expected = HORIZON_PIN if horizon else PIN
    if fixed:
        from preflight_native import WORLD
        require(horizon, "fixed control requires R4B physics")
        expected = LINKED_PIN if linked else WORLD
    require(sha256(world.read_bytes()).hexdigest() == expected, "wrong World source")
    cpp = world.read_text()
    substitutions = {
        "namespace voxics {": CPP+"\nnamespace voxics {",
        "World::World(WorldConfig config) : config_(config) {":
            'World::World(WorldConfig config) : config_(config) {\n'
            '    if(std::getenv("PRP02_CONTROL")) config_.research_contact_blocks=true;',
        "    metrics.tick_ms=elapsed(tick_start);":
            "    metrics.tick_ms=elapsed(tick_start);\n    record_completed_step(config_,metrics);",
    }
    if horizon:
        substitutions["World::World(WorldConfig config) : config_(config) {"] += (
            '\n    if(std::getenv("PRP02_CONTROL")) config_.research_load_horizon=true;')
        substitutions['if (!cfg.research_contact_blocks) std::abort();'] = (
            'if (!cfg.research_contact_blocks || !cfg.research_load_horizon) std::abort();')
    if fixed:
        substitutions["if (!cfg.research_contact_blocks) std::abort();"] = (
            "if (!cfg.research_contact_blocks || !cfg.research_load_horizon || "
            "!voxics::World::fixedWorkEnabled()) std::abort();")
    if linked:
        require(fixed and horizon, "PRP-04 C01 corpus requires fixed and horizon")
        substitutions["World::World(WorldConfig config) : config_(config) {"] += (
            '\n    if(std::getenv("PRP02_CONTROL")) config_.research_linked_rubble=true;\n    if(std::getenv("PRP02_CONTROL")) config_.research_collision_coverage=true;')
        substitutions["if (!cfg.research_contact_blocks) std::abort();"] = (
            "if (!cfg.research_contact_blocks || !cfg.research_load_horizon || "
            "!cfg.research_linked_rubble || !cfg.research_collision_coverage || !voxics::World::fixedWorkEnabled()) std::abort();")
    for a, b in substitutions.items():
        require(cpp.count(a) == 1, "instrumentation anchor "+a)
        cpp = cpp.replace(a, b)
    world.write_text(cpp)
    with (src/"CMakeLists.txt").open("a") as out:
        out.write(CMAKE)
    (folder/"test/counts").mkdir(parents=True)
    env = os.environ.copy()
    env.pop("PRP02_CONTROL", None)
    env["VOXICS_PRP02_FIXED_WORK"] = "ON" if fixed else "OFF"
    with (folder/"correctness.log").open("w") as log:
        result = subprocess.run(["bash", "scripts/run_research_correctness.sh", str(folder/"test")],
                                cwd=src, stdout=log, stderr=subprocess.STDOUT, env=env)
    print(f"test script exit: {result.returncode}", file=sys.stderr, flush=True)
    (folder/"exit.txt").write_text(str(result.returncode))


def ctest_pass(text, number=54):
    # CTest 4.5.1 omits the comma clause for a completely green run.
    return any(line.strip() in {f"100% tests passed out of {number}", f"100% tests passed, 0 tests failed out of {number}"}
               for line in text.splitlines())


def report(folder, horizon=False, fixed=False, linked=False):
    records = {}
    for path in sorted((folder/"test/counts").glob("*.dat")):
        count = Counter()
        for row in path.read_text().splitlines():
            count.update(dict(zip(FIELDS, map(int, row.split()), strict=True)))
        records[path.stem] = dict(count)
    text = (folder/"correctness.log").read_text()
    wrapper = (folder/"copy/src/world.cpp").read_text()
    require(('if(std::getenv("PRP02_CONTROL")) config_.research_load_horizon=true;' in wrapper) == horizon,
            "wrong control mode")
    number = 55 if fixed else 54
    if linked:
        require(fixed and horizon and
                'if(std::getenv("PRP02_CONTROL")) config_.research_linked_rubble=true;' in wrapper and
                'if(std::getenv("PRP02_CONTROL")) config_.research_collision_coverage=true;' in wrapper and
                "!cfg.research_collision_coverage ||" in wrapper and
                "!cfg.research_linked_rubble ||" in wrapper, "wrong linked adapter")
        number = 57
    expected = HORIZON_PIN if horizon else PIN
    if fixed:
        from preflight_native import WORLD
        require(horizon and "!voxics::World::fixedWorkEnabled()) std::abort();" in wrapper,
                "wrong corpus execution policy")
        expected = LINKED_PIN if linked else WORLD
    failures = [s.strip().split(" - ",1)[-1] for s in text.splitlines()
                if "(Failed)" in s or "(Subprocess aborted)" in s]
    print(json.dumps(dict(complete=int((folder/"exit.txt").read_text()) == 0,
                          world_sha256_before=expected,
                          world_sha256_instrumented=sha256((folder/"copy/src/world.cpp").read_bytes()).hexdigest(),
                          **{f"ctest{number}": ctest_pass(text, number)},
                          python10="Ran 10 tests" in text and text.rstrip().endswith("OK"),
                          failures=failures, completed_steps=records),
                     sort_keys=True, indent=2))
    require(len(records) >= 20, "insufficient coverage; inspect correctness.log")
    if (folder/"exit.txt").read_text() != "0":
        print("Control corpus failed; inspect transcript.", file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("output", type=Path)
    p.add_argument("--run", action="store_true", help="prepare a new throwaway tree and run the suite")
    p.add_argument("--horizon", action="store_true")
    p.add_argument("--fixed", action="store_true", help="force R9 fixed build and require --horizon")
    p.add_argument("--linked", action="store_true", help="PRP-04 C01 control, requires --fixed --horizon")
    args = p.parse_args()
    if not (args.linked and args.fixed and args.horizon):
        p.error("PRP04 uses --linked --fixed --horizon")
    if args.linked and not args.fixed:
        p.error("--linked requires --fixed --horizon")
    if args.fixed and not args.horizon:
        p.error("--fixed requires --horizon")
    location = args.output.resolve()
    if args.run:
        prepare(location, args.horizon, args.fixed, args.linked)
    report(location, args.horizon, args.fixed, args.linked)
