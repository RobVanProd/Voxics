#!/usr/bin/env python3
"""Read existing frozen Cycle 5 evidence; never execute or modify physics.

The new output hashes preserve the evidence present during this audit. They
do not retrofit run-time output hashing into older run_gate.py manifests.
"""
import csv
import functools
import hashlib
import json
import math
from pathlib import Path
import statistics
import subprocess

ROOT = Path(__file__).resolve().parents[1]
FROZEN = "2b21edcf97fcdddf23c7404e686efdb93a9fd7fd"
INPUTS = {}
CHECKS = {}


def read_bytes(path):
    path = Path(path)
    if path.is_absolute():
        path = path.relative_to(ROOT)
    data = (ROOT / path).read_bytes()
    INPUTS[str(path)] = hashlib.sha256(data).hexdigest()
    return data


def read_json(path):
    return json.loads(read_bytes(path))


def read_csv(path):
    return list(csv.DictReader(read_bytes(path).decode().splitlines()))


def check(name, condition):
    CHECKS[name] = bool(condition)


def close(a, b):
    # Gate summary uses 12 significant digits; CSV uses 17.
    return math.isclose(a, b, rel_tol=6e-12, abs_tol=2e-12)


@functools.lru_cache(None)
def frozen_hash(commit, path):
    data = subprocess.check_output(
        ["git", "show", f"{commit}:{path}"], cwd=ROOT)
    return hashlib.sha256(data).hexdigest()


def provenance(path, expected_commit=FROZEN, verify_binary=True):
    data = read_json(path)
    check(path + ":commit", data["source_commit"] == expected_commit)
    source_checks = {}
    ignored = []
    for source, value in data.get("source_sha256", {}).items():
        if source.endswith(".pyc"):
            ignored.append(source)
            continue
        source_checks[source] = frozen_hash(expected_commit, source) == value
    check(path + ":frozen_sources", all(source_checks.values()))
    binary_ok = None
    command = data.get("command", [])
    if verify_binary and command and "binary_sha256" in data:
        binary = Path(command[0])
        binary_ok = hashlib.sha256(binary.read_bytes()).hexdigest() == data["binary_sha256"]
        check(path + ":binary", binary_ok)
    outputs = {}
    for output, value in data.get("output_sha256", {}).items():
        outputs[output] = hashlib.sha256(read_bytes(output)).hexdigest() == value
    check(path + ":recorded_outputs", all(outputs.values()))
    return {
        "commit": data["source_commit"], "source_files_verified": len(source_checks),
        "source_mismatches": [k for k, v in source_checks.items() if not v],
        "untracked_python_bytecode_excluded_from_git_check": ignored,
        "current_binary_matches_run_manifest": binary_ok,
        "recorded_output_hashes_verified": outputs,
        "run_manifest_has_output_hashes": "output_sha256" in data,
        "exit_code": data["exit_code"],
        "start_utc": data.get("start_utc"), "end_utc": data.get("end_utc"),
    }


def numbers(rows, key):
    return [float(r[key]) for r in rows]


def isum(rows, key):
    return sum(int(r[key]) for r in rows)


def timing(rows):
    values = sorted(numbers(rows, "physics_ms"))
    return {"samples": len(values), "median": statistics.median(values),
            "p50": values[math.ceil(.5 * len(values)) - 1],
            "p95": values[math.ceil(.95 * len(values)) - 1],
            "p99": values[math.ceil(.99 * len(values)) - 1],
            "max": values[-1], "total": sum(values)}


def window(rows, start, end):
    selected = rows[start - 1:end]
    return {"first_tick": start, "last_tick": end, "physics_ms": timing(selected),
            "mean_active_bodies": statistics.mean(numbers(selected, "active")),
            "sleeping_at_end": int(selected[-1]["sleeping"]),
            "solver_rows": isum(selected, "total_contact_rows"),
            "sdf_queries": isum(selected, "sdf_queries"),
            "narrowphase_total_ms": sum(numbers(selected, "narrowphase_ms"))}


def audit_gate(label):
    data = read_json(f"reports/{label}.json")
    rows = read_csv(f"reports/{label}.csv")
    check(label + ":360_ticks", [int(r["tick"]) for r in rows] == list(range(1, 361)))
    check(label + ":numeric_csv_finite", all(math.isfinite(float(v)) for r in rows for v in r.values()))
    costs = timing(rows)
    for key in ("median", "p50", "p95", "p99", "max"):
        check(label + ":" + key, close(costs[key], data["physics_ms"][key]))
    check(label + ":physics_total", close(sum(numbers(rows, "physics_ms")), data["total_physics_ms"]))
    check(label + ":narrowphase_total", close(sum(numbers(rows, "narrowphase_ms")), data["total_narrowphase_ms"]))
    check(label + ":narrowphase_fraction", close(100 * sum(numbers(rows, "narrowphase_ms")) / sum(numbers(rows, "physics_ms")), data["narrowphase_percent"]))
    integer_pairs = {
        "sdf_queries": "total_sdf_queries", "projection_face_tests": "total_projection_face_tests",
        "total_contact_rows": "total_contact_rows_generated",
        "discovery_envelope_exceedances": "total_discovery_envelope_exceedances",
    }
    for column, summary in integer_pairs.items():
        check(label + ":" + summary, isum(rows, column) == data[summary])
    sat = max(rows, key=lambda r: float(r["oracle_max_overlap_m"]))
    floor = max(rows, key=lambda r: float(r["floor_intrusion_m"]))
    check(label + ":SAT_peak", close(float(sat["oracle_max_overlap_m"]), data["max_independent_voxel_overlap_m"]))
    check(label + ":floor_peak", close(float(floor["floor_intrusion_m"]), data["max_floor_penetration_m"]))
    check(label + ":sleep_5s", int(rows[299]["sleeping"]) == data["sleeping_at_300"])
    check(label + ":sleep_6s", int(rows[359]["sleeping"]) == data["final_sleeping"])
    check(label + ":reported_reset_replay", data["reset_exact"] and data["replay_bit_identical"]
          and data["replay_compared_ticks"] == 360 and data["first_replay_mismatch_tick"] == -1)
    check(label + ":body_count", all(int(r["active"]) + int(r["sleeping"]) == data["bodies"] for r in rows))
    check(label + ":four_discoveries", all(int(r["geometry_refreshes"]) == 4 for r in rows))
    zero_fields = ["candidate_refresh_passes", "candidate_refresh_evaluations", "candidate_refresh_admitted",
                   "candidate_refresh_contacts", "peak_candidate_witnesses", "candidate_pool_peak_bytes",
                   "position_sdf_queries", "final_sdf_queries", "analytic_refresh_queries"]
    check(label + ":zero_geometry_refresh_work", all(isum(rows, k) == 0 for k in zero_fields))
    check(label + ":architecture_and_caps_rows", all(r["geometry_budget_ok"] == "1" and r["position_correction_caps_ok"] == "1" for r in rows))
    check(label + ":motion_guard", max(numbers(rows, "max_actual_motion_ratio")) <= data["max_motion_voxels_per_substep"])
    check(label + ":threshold_bools", data["timing_pass"] == (costs["max"] < 4.5)
          and data["penetration_pass"] == (max(float(sat["oracle_max_overlap_m"]), float(floor["floor_intrusion_m"]), max(numbers(rows, "max_penetration_m"))) <= .025))
    return data, rows, {"timing_ms": costs, "sat_peak": {k: sat[k] for k in ("tick", "oracle_max_overlap_m", "oracle_body_a", "oracle_body_b", "state_hash")},
                       "floor_peak": {k: floor[k] for k in ("tick", "floor_intrusion_m", "floor_intrusion_body", "state_hash")},
                       "windows": [window(rows, a, a + 59) for a in range(1, 361, 60)],
                       "total_solver_rows": isum(rows, "total_contact_rows"),
                       "warm_hits": isum(rows, "warm_hits"),
                       "reported_warm_fraction": isum(rows, "warm_hits") / isum(rows, "total_contact_rows"),
                       "scope_warning": "Cycle4 used a different cache correspondence implementation. This audit does not treat its historical warm fraction as equivalent to Cycle5's guarded one-to-one accepted-reuse metric." if label.startswith("cycle4") else None}


def main():
    old, old_rows, old_audit = audit_gate("cycle4-attempt3-gate1")
    new, rows, new_audit = audit_gate("cycle5-attempt3-gate1")
    provenance_results = {
        "cycle4_gate": provenance("reports/cycle4-attempt3-gate1.manifest.json", "b7853470860729a88fc20f7ca617a00122eb5614", False),
        "final_gate": provenance("reports/cycle5-attempt3-gate1.manifest.json"),
        "final_column": provenance("reports/cycle5-attempt3-column.manifest.json"),
    }
    suite = read_json("reports/cycle5-attempt3-suite.json")
    check("suite:frozen_commit", suite["source_commit"] == FROZEN)
    check("suite:22_of_22", suite["passed"] == suite["total"] == len(suite["tests"]) == 22 and suite["pass"])
    for test in suite["tests"]:
        provenance_results[test["program"]] = provenance(test["manifest"])
        check(test["program"] + ":exit", test["exit_code"] == 0 and provenance_results[test["program"]]["exit_code"] == 0)
        read_bytes(test["manifest"].replace(".manifest.json", ".log"))
    check("execution_order:suite_before_column", max(provenance_results[t["program"]]["end_utc"] for t in suite["tests"]) <= provenance_results["final_column"]["start_utc"])
    check("execution_order:column_before_pile", provenance_results["final_column"]["end_utc"] <= provenance_results["final_gate"]["start_utc"])
    common_fields = ["cpu", "compiler", "threads", "fixture", "fixture_revision", "seed", "bodies",
                     "dynamic_voxels", "min_chunk_voxels", "max_chunk_voxels", "initial_state_hash",
                     "fixed_dt_s", "substeps", "velocity_iterations", "position_iterations", "penetration_slop_m",
                     "position_relaxation", "position_correction_cap_m", "position_surface_motion_cap_m",
                     "contact_margin_voxels", "max_motion_voxels_per_substep", "friction", "restitution", "sleep_enabled"]
    comparison_contract = {k: {"cycle4": old[k], "cycle5": new[k], "same": old[k] == new[k]} for k in common_fields}
    check("same_fixture_and_numeric_config", all(v["same"] for v in comparison_contract.values()))
    cold_keys = ["warm_cold_" + k for k in ("no_pair", "revision", "separated", "kind", "normal", "anchor", "conflict")]
    check("gate:all_row_warm_accounting", all(int(r["warm_hits"]) + sum(int(r[k]) for k in cold_keys) == int(r["total_contact_rows"]) for r in rows))
    check("gate:exact_plus_geometric", all(int(r["warm_exact_hits"]) + int(r["warm_geometric_hits"]) == int(r["warm_hits"]) for r in rows))
    coherence = new["contact_coherence"]
    check("gate:warm_summary", coherence["warm_hits"] == isum(rows, "warm_hits") and coherence["solver_rows"] == isum(rows, "total_contact_rows"))
    for kind in ("sat", "floor"):
        peak = read_json(f"reports/cycle5-attempt3-gate1-peak-{kind}.json")
        row = rows[peak["tick"] - 1]
        field = "oracle_max_overlap_m" if kind == "sat" else "floor_intrusion_m"
        check("gate:" + kind + "_saved_pose_matches_csv", peak["state_hash"] == row["state_hash"] and peak["depth_m"] == float(row[field]))
    column = read_json("reports/cycle5-attempt3-column.json")
    column_rows = read_csv("reports/cycle5-attempt3-column-ticks.csv")
    column_bodies = read_csv("reports/cycle5-attempt3-column-bodies.csv")
    check("column:360_ticks_2160_bodies", len(column_rows) == 360 and len(column_bodies) == 2160)
    check("column:checks_pass", column["pass"] and all(column["checks"].values()))
    check("column:reported_reset_replay", column["reset_exact"] and column["replay_hash_matches"] == 360 and not column["replay_fault"])
    check("column:SAT_csv", max(numbers(column_rows, "max_sat")) == column["max_sat_m"])
    check("column:floor_csv", max(numbers(column_rows, "floor_intrusion")) == column["max_floor_intrusion_m"])
    first_sleep = next(int(r["tick"]) for r in column_rows if int(r["sleeping"]) == 6)
    check("column:sleep_before_150_persists", first_sleep == 112 and all(int(r["sleeping"]) == 6 for r in column_rows[first_sleep - 1:]))
    check("column:all_row_warm_accounting", all(int(r["warm_hits"]) + sum(int(r[k]) for k in cold_keys) == int(r["total_contact_rows"]) for r in column_rows))
    check("column:warm_above_90pct", isum(column_rows, "warm_hits") / isum(column_rows, "total_contact_rows") > .9)
    sanitizer = {}
    for label in ("cycle5-attempt3-persistence-sanitized", "cycle5-attempt3-persistence-asan-ubsan"):
        sanitizer[label] = provenance(f"reports/{label}.manifest.json")
        read_bytes(f"reports/{label}.log")
    sanitizer_build = read_json("reports/cycle5-attempt3-sanitizer-build.manifest.json")
    read_bytes("reports/cycle5-attempt3-bounds-audit.md")
    check("sanitizer:same_frozen_binary", read_json("reports/cycle5-attempt3-persistence-sanitized.manifest.json")["binary_sha256"] == read_json("reports/cycle5-attempt3-persistence-asan-ubsan.manifest.json")["binary_sha256"] == sanitizer_build["binary_sha256"])
    check("sanitizer:ASan_UBSan_pass", sanitizer["cycle5-attempt3-persistence-asan-ubsan"]["exit_code"] == 0)
    sat = float(new_audit["sat_peak"]["oracle_max_overlap_m"])
    exact_gaps = {"SAT_limit_mm": 25, "SAT_measured_mm": sat * 1000, "SAT_over_limit_mm": (sat - .025) * 1000,
                  "SAT_percent_above_limit": (sat / .025 - 1) * 100,
                  "sleeping_at_5s": int(rows[299]["sleeping"]), "sleeping_at_6s": int(rows[-1]["sleeping"]),
                  "required_sleeping": 216, "missing_sleepers_at_5s": 216 - int(rows[299]["sleeping"]),
                  "sleeping_percent_at_5s": 100 * int(rows[299]["sleeping"]) / 216,
                  "physics_limit_ms": 4.5, "physics_gate_statistic": "maximum over all completed forward ticks"}
    for metric in ("median", "p99", "max"):
        value = new_audit["timing_ms"][metric]
        exact_gaps[metric + "_over_4_5_ms"] = value - 4.5
        exact_gaps[metric + "_times_4_5_ms"] = value / 4.5
    reductions = {"median_physics_percent": 100 * (1 - new["physics_ms"]["median"] / old["physics_ms"]["median"]),
                  "P99_physics_percent": 100 * (1 - new["physics_ms"]["p99"] / old["physics_ms"]["p99"]),
                  "total_physics_percent": 100 * (1 - new["total_physics_ms"] / old["total_physics_ms"]),
                  "SAT_peak_percent": 100 * (1 - sat / float(old_audit["sat_peak"]["oracle_max_overlap_m"])),
                  "floor_peak_percent": 100 * (1 - new["max_floor_penetration_m"] / old["max_floor_penetration_m"]),
                  "solver_rows_percent": 100 * (1 - new["total_contact_rows_generated"] / old["total_contact_rows_generated"]),
                  "sdf_queries_percent": 100 * (1 - new["total_sdf_queries"] / old["total_sdf_queries"])}
    result = {"audit_scope": "read-only evidence arithmetic, file provenance, source contract review; no physics executable run",
              "frozen_engine_commit": FROZEN, "audit_consistency_pass": all(CHECKS.values()),
              "gate1_pass": False, "failed_checks": [k for k, v in CHECKS.items() if not v],
              "checks": CHECKS, "exact_failure_gaps": exact_gaps, "comparison_reductions": reductions,
              "same_fixture_numeric_config": comparison_contract,
              "cycle4_final": old_audit, "cycle5_final": new_audit, "provenance": provenance_results,
              "column": {"first_persistent_sleep_tick": first_sleep, "sleep_seconds": first_sleep / 60,
                         "SAT_mm": column["max_sat_m"] * 1000, "floor_mm": column["max_floor_intrusion_m"] * 1000,
                         "warm_hits": isum(column_rows, "warm_hits"), "solver_rows": isum(column_rows, "total_contact_rows"),
                         "active_timing": column["contact_active_physics_ms"], "full_timing": column["physics_ms"]},
              "sanitizer": {"runs": sanitizer, "scope": "test_cycle5_persistence.cpp and src/manifold.cpp only; no sanitized World or full-pile run; leak checking unavailable under ptrace",
                            "successful_environment": {"ASAN_OPTIONS": "detect_leaks=0"}},
              "limitations": ["Final Gate1 manifest hashes sources and binary at launch; it does not contain output hashes or an end-of-run source check. This audit independently matches source hashes to frozen Git blobs and records current evidence hashes.",
                              "Reset/replay was performed inside each benchmark. The audit checks the published outcome and source logic; no second replay trace is independently serialized for the full pile.",
                              "Same machine/compiler/config and initial hash are verified. No CPU-frequency/host-load control or isolated constant-active-body performance comparison was recorded.",
                              "791 speculative discovery-envelope exceedances remain; successful 2-voxel travel guards do not establish complete contact discovery or continuous collision detection.",
                              "Floor tunneling check detects a whole occupied chunk below the plane; SAT only samples completed-tick poses. Neither proves zero between-tick tunneling."],
              "input_sha256": INPUTS, "audit_script_sha256": hashlib.sha256(Path(__file__).read_bytes()).hexdigest()}
    output = ROOT / "reports/cycle5-final-result-audit.json"
    output.write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps({"audit_consistency_pass": result["audit_consistency_pass"], "failed_checks": result["failed_checks"],
                      "checks": len(CHECKS), "failure_gaps": exact_gaps, "reductions": reductions}, indent=2))
    return 0 if result["audit_consistency_pass"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
