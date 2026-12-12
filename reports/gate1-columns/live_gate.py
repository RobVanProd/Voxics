#!/usr/bin/env python3
"""Re-evaluate the strict Gate 1 criteria from archived live_matrix runs.

This is a checksummed receipt for one particular comparison, not a new gate.
The original C++ runtime replay and independent SAT observer still run.
"""
import argparse
from hashlib import sha256
import json
import math
from pathlib import Path
import statistics
import sys

import verify
from verify import require
from live_reduced import TAGS, parse

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/"scripts"))
import assess_cycle6 as provisional  # noqa: E402

CONTROL = dict(fixture="infinite-plane-v2", fixture_revision=2, bodies=216, seed=1448040521,
               dynamic_voxels=23368, substeps=4, velocity_iterations=4, position_iterations=2,
               penetration_slop_m=.0015, position_relaxation=.25, position_correction_cap_m=.005,
               position_surface_motion_cap_m=.005, contact_margin_voxels=.05,
               max_motion_voxels_per_substep=2, friction=.7, restitution=0, sleep_enabled=True)


def key(row):
    sat = float(row["oracle_max_overlap_m"])
    return verify.Step(*(int(row[k]) for k in verify.Step._fields[:6]), sat,
                       *(int(row[k]) if sat else 0 for k in verify.Step._fields[-2:]))


def digest(obj):
    return sha256(json.dumps(obj, sort_keys=True, separators=(",", ":"), allow_nan=False).encode()).hexdigest()


def stats(rows):
    series = sorted(float(r["physics_ms"]) for r in rows)
    require(series, "no active tick")
    return dict(median=statistics.median(series), **{
        f"p{x}": series[math.ceil(x*len(rows)/100)-1] for x in (50, 95, 99)}, max=series[-1])


def peak(rows, field):
    tick = max(rows, key=lambda r: float(r[field]))
    return float(tick[field]), int(tick["tick"])


def guard(rows):
    zero = ("position_sdf_queries", "final_sdf_queries", "analytic_refresh_queries",
            "candidate_refresh_passes", "candidate_refresh_evaluations",
            "candidate_refresh_admitted", "candidate_refresh_contacts")
    return (len(rows) == 360 and
            all(int(r["tick"]) == t and int(r["sleeping"])+int(r["active"]) == 216 and
                0 <= int(r["sleeping"]) <= 216 and
                int(r["geometry_refreshes"]) == 4 and r["geometry_budget_ok"] == "1" and
                r["position_correction_caps_ok"] == "1" and all(r[k] == "0" for k in zero) and
                all(0 <= float(r[k]) <= CONTROL["max_motion_voxels_per_substep"]
                    for k in ("max_motion_ratio", "max_actual_motion_ratio")) and
                all(0 <= float(r[k]) <= .005+1e-12 for k in
                    ("max_position_surface_motion_m", "max_position_correction_m")) and
                all(math.isfinite(float(x)) for x in r.values()) for t, r in enumerate(rows, 1)))


def physical(rows):
    first = next((t for t, row in enumerate(rows, 1) if int(row["sleeping"]) == 216), -1)
    return dict(guard=guard(rows), interaction=any(int(r["dynamic_impulse_pairs"]) > 0 for r in rows),
                sleep=0 < first <= 300 and all(int(r["sleeping"]) == 216 for r in rows[first-1:]),
                sat=peak(rows, "oracle_max_overlap_m")[0] <= .025,
                floor=peak(rows, "floor_intrusion_m")[0] <= .025,
                anchor=peak(rows, "max_penetration_m")[0] <= .025)


def negative_controls(rows):
    # Mutate copies, not the measurements. A late wake, an invalid motion,
    # a missed geometry cap, NaN, and a 25.1 mm overlap must fail separately.
    require(all(physical(rows).values()), "needs physics-positive control")
    for k, v, fail in (("oracle_max_overlap_m", ".0251", "sat"), ("max_motion_ratio", "2.01", "guard"),
                       ("final_sdf_queries", "1", "guard"), ("floor_intrusion_m", ".0251", "floor"),
                       ("max_penetration_m", ".0251", "anchor"), ("max_linear_m_s", "nan", "guard")):
        bad = rows.copy()
        bad[-1] = {**bad[-1], k: v}
        require(not physical(bad)[fail], "mutant escaped: "+k)
    bad = rows.copy()
    bad[-1] = {**bad[-1], "sleeping": "215", "active": "1"}
    require(not physical(bad)["sleep"], "late wake escaped")
    require(not guard(rows[:100]+rows[101:]), "dropped frame escaped")
    boundary = rows.copy()
    boundary[0] = {**rows[0], "max_motion_ratio": "2", "max_actual_motion_ratio": "2"}
    require(guard(boundary), "two-voxel equality excluded")


def workload(rows):
    return dict(ticks=len(rows), times_ms={k: round(v, 6) for k, v in stats(rows).items()},
                total_ms=round(sum(float(r["physics_ms"]) for r in rows), 6),
                phases_ms={k: round(sum(float(r[k+"_ms"]) for r in rows), 6)
                           for k in ("broadphase", "narrowphase", "solver")},
                pairs=sum(int(r["narrowphase_pair_calls"]) for r in rows),
                over_limit=sum(float(r["physics_ms"]) >= 4.5 for r in rows))


def physical_records(rows):
    # All non-timing observation fields except storage, thread count and job batching.
    return [{k: v for k, v in r.items() if not k.endswith(("_ms", "_bytes"))
             and k not in {"block_parallel_batches", "narrowphase_threads"}} for r in rows]


def close(a, b):
    return math.isclose(a, b, rel_tol=1e-10, abs_tol=1e-12)

def analyze(prefix, reference, mode, n, horizon=False):
    data = json.loads(prefix.with_suffix(".json").read_text())
    manifest = json.loads(prefix.with_suffix(".manifest.json").read_text())
    config = data.get("research_contact_blocks", {})
    rows = provisional.read_rows(prefix.with_suffix(".csv"))
    require(data["threads"] == n == manifest["threads_including_caller"] and
            all(data[k] == v for k, v in CONTROL.items()) and
            (config.get("enabled", False) == (mode == "block")) and
            data.get("research_load_horizon", False) == (horizon and mode == "block") and
            ("--research-load-horizon" in manifest["command"]) == (horizon and mode == "block") and
            manifest["worktree_status"] == "" and manifest["label"] == prefix.name,
            "configuration "+prefix.name)
    q = provisional.assess(prefix, reference)
    checks = physical(rows)
    require(q["provisional_correctness_pass"] and data["containment_pass"] and checks["guard"] and
            checks["interaction"] and checks["sleep"] == data["sleeping_pass"] and
            all(checks[k] for k in ("sat", "floor", "anchor")) == data["penetration_pass"],
            "provisional or reporting mismatch "+prefix.name)
    first = next((int(r["tick"]) for r in rows if int(r["sleeping"]) == 216), -1)
    sat, t = peak(rows, "oracle_max_overlap_m")
    floor, ft = peak(rows, "floor_intrusion_m")
    anchor, at = peak(rows, "max_penetration_m")
    hits = sum(int(r["warm_hits"]) for r in rows)
    total = sum(int(r["total_contact_rows"]) for r in rows)
    require(first == data["first_all_sleep_tick"] and close(sat, data["max_independent_voxel_overlap_m"]) and
            close(floor, data["max_floor_penetration_m"]) and close(anchor, data["max_contact_penetration_m"])
            and close(hits/total, data["contact_coherence"]["warm_hit_rate"]), "raw vs summary")
    timing = peak(rows, "physics_ms")[0] < 4.5
    require(timing == data["timing_pass"] and data["pass"] == (all(checks.values()) and timing),
            "strict gate disagreement")
    active = [r for r in rows if int(r["active"]) > 0]
    for part, field in ((rows, "physics_ms"), (active, "active_physics_ms")):
        require(all(close(v, data[field][k]) for k, v in stats(part).items()), "timing summaries")
    if config:
        for k in TAGS[:-2]:
            require(config[k] == sum(int(r["block_"+k]) for r in rows), "dispatch "+k)
        require(all(int(r["block_seeded_matches"]) <= min(int(r["warm_hits"]), int(r["block_seeded_rows"]))
                    and int(r["block_seeded_rows"]) <= int(r["total_contact_rows"]) for r in rows),
                "row provenance")
    observations = dict(initial=data["initial_state_hash"], ticks=len(rows),
                        state_sequence_sha256=digest([r["state_hash"] for r in rows]),
                        observations_sha256=digest(physical_records(rows)),
                        first_sleep=first, at_300=int(rows[299]["sleeping"]), terminal=int(rows[359]["sleeping"]),
                        SAT_m=sat, peak_tick=t, pair=[int(rows[t-1]["oracle_body_"+k]) for k in "ab"],
                        floor_m=floor, floor_tick=ft, anchor_m=anchor, anchor_tick=at,
                        warm_hits=hits, solver_rows=total, hit_rate=hits/total,
                        actual_voxels=peak(rows, "max_actual_motion_ratio")[0],
                        combined_predicted_and_actual_voxels=peak(rows, "max_motion_ratio")[0],
                        envelope_exceedances=sum(int(r["discovery_envelope_exceedances"]) for r in rows),
                        envelope_ticks=sum(int(r["discovery_envelope_exceedances"]) > 0 for r in rows),
                        envelope_ratio=peak(rows, "max_discovery_envelope_ratio")[0],
                        fallback_and_load={k: config[k] for k in TAGS[:-2]} if config else {},
                        controls=checks, strict_physics=all(checks.values()),
                        reset_exact=data["reset_exact"], matching_replay=data["replay_compared_ticks"])
    info = dict(all_ticks=workload(rows), active=workload(active), through_100=workload(rows[:100]),
                worst_tick=peak(rows, "physics_ms")[1], reset_ms=data["reset_ms"],
                peak_rss=data["peak_process_rss_bytes"], peak_engine_bytes=data["peak_engine_memory_bytes"],
                timing_pass=timing, strict_pass=data["pass"], observer_separate_ms=data["independent_oracle_total_ms"],
                csv_sha256=q["csv_sha256"], json_sha256=q["engine_result_sha256"],
                manifest_sha256=sha256(prefix.with_suffix(".manifest.json").read_bytes()).hexdigest())
    return observations, info, manifest, rows

def observed(folder, matrix):
    full_raw = (folder/"full-4.trace").read_bytes()
    trial, events, _ = parse(full_raw)
    prefix = matrix/(matrix.name+"-block-4")
    rows = provisional.read_rows(prefix.with_suffix(".csv"))
    data = json.loads(prefix.with_suffix(".json").read_text())
    require(trial.initial == int(data["initial_state_hash"]) and len(trial.ids) == 216 and
            {int(r["tick"]): key(r) for r in rows} == trial.steps and
            all(events[int(r["tick"])][k] == int(r["block_"+k]) for r in rows for k in TAGS),
            "full trace vs benchmark")
    controls = {}
    for name in verify.PROJECTIONS:
        raw = (folder/(name+"-1.trace")).read_bytes()
        control, _, _ = parse(raw)
        capture = trial.projection(control.ids, len(control.steps))
        require(capture == control.projection(control.ids, len(control.steps)), "full projection "+name)
        controls[name] = dict(ticks=len(control.steps), ids=control.ids, SHA256=digest(capture))
    return dict(full_SHA256=sha256(full_raw).hexdigest(), controls=controls,
                impact_frames={t: [d["impact_trials"], d["impact_accepts"]]
                               for t, d in events.items() if d["impact_trials"]})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--observations", type=Path, help="full-4 and reduced -1 traces")
    parser.add_argument("--horizon", action="store_true")
    args = parser.parse_args()
    folder = args.directory
    stock = verify.references()
    archive = ROOT/"reports/cycle6-attempt2-t1.csv"
    modes = {}
    source = {}
    for mode in ("stock", "block"):
        reference = archive if mode == "stock" else folder/(folder.name+"-block-1.csv")
        info, first = {}, None
        for n in (1, 2, 4, 8):
            prefix = folder/f"{folder.name}-{mode}-{n}"
            obs, timing, manifest, rows = analyze(prefix, reference, mode, n, args.horizon)
            actual = {k: manifest[k] for k in ("source_commit", "binary_sha256")}
            actual["source_files_digest"] = digest(manifest["source_sha256"])
            require(not source or source == actual, "mixed source or binary")
            source = actual
            if mode == "stock":
                require({int(r["tick"]): key(r) for r in rows} == stock, "stock vs archived observations")
            elif n == 1:
                negative_controls(rows)
            require(first is None or first == obs, "physical observation drift at "+prefix.name)
            first, info[str(n)] = obs, timing
        modes[mode] = dict(physics=first, timing=info)
    require(modes["stock"]["physics"]["initial"] != modes["block"]["physics"]["initial"], "opt-in hash domain")
    if args.horizon:
        source["research_load_horizon"] = True
    print(json.dumps(dict(format="PRP02-live-matrix-v1", source=source, config=CONTROL,
                          workers=[1, 2, 4, 8], modes=modes,
                          observer=observed(args.observations, folder) if args.observations else None,
                          scope="One matched pair/worker. SAT sampled at tick boundaries; timing excludes oracle. "
                                "Physical observations matched within mode, not between modes. "
                                "The strict pass includes timing; strict_physics does not."),
                     sort_keys=True, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
