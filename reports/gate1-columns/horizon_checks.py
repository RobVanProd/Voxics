#!/usr/bin/env python3
"""Re-assess all R4B prerequisites using only pinned raw outputs. No timing assessment."""
import argparse
import csv
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys

from control_corpus import ctest_pass
from verify import require

HERE = Path(__file__).resolve().parent


def hash_file(path):
    return sha256(path.read_bytes()).hexdigest()


def column(folder, label, mode):
    prefix = label+"-column-"+mode
    path = folder/"column"/prefix
    data = json.loads(path.with_suffix(".json").read_text())
    source = json.loads(path.with_suffix(".manifest.json").read_text())
    require(not source["worktree_status_before"] and not source["exit_code"] and
            source["engine_source_unchanged_during_run"] and source["binary_unchanged_during_run"] and
            ("--research-load-horizon" in source["command"]) == (mode == "block") and
            data.get("research_load_horizon", False) == (mode == "block"), "column run provenance")
    for key, checksum in source["output_sha256"].items():
        require(checksum == hash_file(path.parent/Path(key).name), "column digest "+key)
    with (path.parent/(prefix+"-ticks.csv")).open() as stream:
        rows = list(csv.DictReader(stream))
    require(len(rows) == data["completed_ticks"] == data["replay_hash_matches"] == 360 and
            data["architecture_checks_pass"] and data["reset_exact"] and
            all(int(r["tick"]) == i and int(r["geometry_refreshes"]) == 4 and
                not any(int(r[k]) for k in ("position_sdf_queries", "final_sdf_queries",
                                            "candidate_refresh_passes", "analytic_refresh_queries",
                                            "candidate_refresh_evaluations", "ccd_budget_failures"))
                for i, r in enumerate(rows, 1)), "column architecture or replay")
    final = 1 + max(int(r["tick"]) for r in rows if int(r["sleeping"]) != 6)
    sat = max(float(r["max_sat"]) for r in rows)
    floor = max(float(r["floor_intrusion"]) for r in rows)
    total = sum(int(r["total_contact_rows"]) for r in rows)
    hits = sum(int(r["warm_hits"]) for r in rows)
    require(data["fixture"] == "cycle5-regular-column-v1" and
            sat == data["max_sat_m"] < .015 and floor == data["max_floor_intrusion_m"] < .025 and
            0 < final == data["first_persistent_all_sleep_tick"] < 150 and
            hits/total == data["warm_start"]["all"]["hit_rate"] > .90 and data["pass"], "column gates")
    return dict(persistent_sleep=final, replay_ticks=360, sat_m=sat, floor_m=floor, hits=hits, rows=total,
                state_hashes_sha256=sha256(" ".join(r["state_hash"] for r in rows).encode()).hexdigest(),
                source=source["source_commit"], binary_sha256=source["binary_sha256"],
                tick_csv_sha256=hash_file(path.parent/(prefix+"-ticks.csv")))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--label", default="prp02-r4b")
    args = p.parse_args()
    folder = args.folder

    def analyze(name, src):
        return json.loads(subprocess.check_output([sys.executable, HERE/name, folder/src, "--horizon"]))

    reduced = analyze("live_reduced.py", "reduced")
    corpus = analyze("control_corpus.py", "control")
    rubble = analyze("rubble_probe.py", "rubble")
    require(not reduced["failed"] and len(reduced["cases"]) == 6 and
            corpus["complete"] and corpus["ctest54"] and corpus["python10"] and not corpus["failures"] and
            rubble["first_pose_difference"] is None, "opt-in controls")
    touched = corpus["completed_steps"]
    require(all(touched[k]["ticks"] > 0 for k in
                ("toy_building", "toy_building_airborne", "rubble_repeat", "cycle4_wake", "structural_debris"))
            and sum(x["floor_flag"] for x in touched.values()) > 0 and
            sum(x["no_sleep"] for x in touched.values()) > 0, "scope")
    suites = {}
    for scope, path in (("default", folder/"research.log"), ("horizon", folder/"control/correctness.log")):
        text = path.read_text()
        require(ctest_pass(text) and
                "Ran 10 tests" in text and "OK" in text and "rubble_repeat" in text, "suite "+scope)
        suites[scope] = dict(ctest=54, assessment=10, transcript_sha256=hash_file(path))
    columns = {mode: column(folder, args.label, mode) for mode in ("stock", "block")}
    require(all(columns["block"][k] == columns["stock"][k] for k in ("source", "binary_sha256")),
            "mismatched builds")
    print(json.dumps(dict(scope="R4B prerequisites, no 216-body or timing claim", columns=columns, suites=suites,
                          exposure=touched, rubble=rubble, reduced=reduced["cases"]),
                     indent=2, sort_keys=True, allow_nan=False))


if __name__ == "__main__":
    main()
