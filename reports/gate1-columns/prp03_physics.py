#!/usr/bin/env python3
"""P0: replay the R9 executable on the mandatory and all eight R6F layouts.

Run only at the physics baseline (before enabling PRP-03 engine changes).
Reuse the pinned R9 executor; preserve all original gate exit codes and raw files.
"""
import argparse
import csv
import hashlib
import json
from pathlib import Path

from fixed_runs import Case, DEFAULT, R4B, R6F, ROOT, SEEDS, execute, git, manifest_check, sha
from live_gate import CONTROL, close, digest, negative_controls, peak, physical, require, workload


def signature(initial, rows):
    words = [int(initial)] + [int(r["state_hash"]) for r in rows]
    return hashlib.sha256(b"".join(w.to_bytes(8, "little") for w in words)).hexdigest()


def assess(a, m, rows):
    require(len(rows) == 360 and all(a[k] == v for k, v in CONTROL.items()
            if k not in ("dynamic_voxels", "seed", "sleep_enabled")), "physics configuration")
    checks = physical(rows)
    require(checks["guard"] and checks["interaction"] and a["containment_pass"]
            and checks["sleep"] == a["sleeping_pass"]
            and all(checks[k] for k in ("sat", "floor", "anchor")) == a["penetration_pass"],
            "physical discrepancy")
    first = next((int(r["tick"]) for r in rows if int(r["sleeping"]) == 216), -1)
    require(first == a["first_all_sleep_tick"] and int(rows[299]["sleeping"]) == a["sleeping_at_300"]
            and int(rows[-1]["sleeping"]) == a["final_sleeping"], "sleep discrepancy")
    peaks = {}
    for name, field, output in (("sat", "oracle_max_overlap_m", "max_independent_voxel_overlap_m"),
                                 ("floor", "floor_intrusion_m", "max_floor_penetration_m"),
                                 ("solver", "max_penetration_m", "max_contact_penetration_m"),
                                 ("motion_ratio", "max_actual_motion_ratio", "max_actual_motion_ratio")):
        value, tick = peak(rows, field)
        require(close(value, a[output]), "peak " + name)
        peaks[name] = [value, tick]
    witness = rows[peaks["sat"][1]-1]
    peaks["pair"] = [int(witness["oracle_body_" + k]) for k in "ab"]
    timing = peak(rows, "physics_ms")[0] < 4.5
    require(a["timing_pass"] == timing and a["pass"] == (all(checks.values()) and timing)
            and m["exit_code"] == int(not a["pass"]), "strict gate disagreement")
    return dict(seed=a["seed"], guard=checks["guard"], physical=all(checks.values()),
                sleeping=[first, a["sleeping_at_300"], a["final_sleeping"]], peaks=peaks,
                residual_301_360={k:peak(rows[300:], k)
                                  for k in ("max_linear_m_s", "max_angular_rad_s")},
                initial=a["initial_state_hash"], replay=a["replay_compared_ticks"],
                states=signature(a["initial_state_hash"], rows), reset_ms=a["reset_ms"],
                real_gate_exit=m["exit_code"], work=workload(rows),
                t34_ms={k:float(rows[33][k]) for k in ("physics_ms", "solver_ms", "narrowphase_ms")},
                utc=m["start_utc"], wall_s=m["wall_s"])


def main(out, read):
    if not read:
        out.mkdir(parents=True)
    ids = {"F":git(ROOT, "rev-parse", "HEAD")}
    proof = {"F":sha(ROOT/"build/fixed-work/gate1_bench")}
    jobs = [Case("pair", "F", 8, 0, True)]
    jobs += [Case("transfer", "F", 8, i, True, SEEDS[i]) for i in (1, 5, 4, 7, 0, 2, 3, 6)]
    report = {"modes":"fixed, horizon, 8 workers, 216 bodies, 360 ticks + reset/replay",
              "order":[j.name for j in jobs], "runs":{}}
    for job in jobs:
        if not read:
            execute(job, out, {"F":ROOT}, ids, proof)
        def file(ext):
            return out/(job.name + ext)
        a = json.loads(file(".json").read_text())
        m = json.loads(file(".manifest.json").read_text())
        cost = json.loads(file(".cost.json").read_text())
        manifest_check(job, m, a)
        require(all(sha(file(k)) == v for k, v in cost["files"].items())
                and cost["git"] == m["source_commit"] and cost["binary"] == m["binary_sha256"]
                and cost["status"] == m["exit_code"], "provenance " + job.name)
        with file(".csv").open() as f:
            rows = list(csv.DictReader(f))
        result = assess(a, m, rows)
        if job.series == "pair":
            negative_controls(rows)
            oracle = json.loads(R4B.read_text())["modes"]["block"]["physics"]
            require(result["initial"] == oracle["initial"] and a["seed"] == DEFAULT
                    and digest([r["state_hash"] for r in rows]) == oracle["state_sequence_sha256"],
                    "mandatory trajectory")
            key = "mandatory"
        else:
            oracle = json.loads(R6F.read_text())["runs"]["8"][str(job.index)]["horizon"]
            require(result["states"] == oracle["trajectory"], "transfer trajectory")
            key = "i" + str(job.index)
        result.update(hashes=cost["files"], cpu_s=cost["user_s"]+cost["sys_s"])
        report["runs"][key] = result
        for k, v in {"binary":cost["binary"], "source":cost["git"], "compiler":a["compiler"],
                     "cpu":a["cpu"], "recipe":m["build_flags"]}.items():
            require(report.setdefault(k, v) == v, "mixed " + k)
    misses = sorted(k for k, v in report["runs"].items() if not v["physical"])
    require(misses == ["i1", "i4", "i7"], "not P0")
    text = json.dumps(report, sort_keys=True, indent=2, allow_nan=False) + "\n"
    with (out / "p0.json").open("x") as f:
        f.write(text)
    print("P0 trajectory rechecks 9/9; physical misses:", misses)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("--read", action="store_true", help="check an existing raw directory, do not rerun")
    args = p.parse_args()
    main(args.directory.resolve(), args.read)
