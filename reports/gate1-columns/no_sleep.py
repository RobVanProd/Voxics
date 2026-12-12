#!/usr/bin/env python3
"""Check an opt-in and stock no-sleep holdout, not a timing or pass claim."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

from live_gate import CONTROL, guard, peak, provisional
from verify import require

FIELDS = ("max_linear_m_s", "max_angular_rad_s", "max_position_linear_rate", "max_position_angular_rate",
          "max_penetration_m", "oracle_max_overlap_m", "floor_intrusion_m")


def summarize(prefix, mode, horizon=False):
    data = json.loads(prefix.with_suffix(".json").read_text())
    provenance = json.loads(prefix.with_suffix(".manifest.json").read_text())
    rows = provisional.read_rows(prefix.with_suffix(".csv"))
    require(all(data[k] == v for k, v in dict(CONTROL, sleep_enabled=False).items()) and
            data["threads"] == 4 and data.get("research_contact_blocks", {}).get("enabled", False) == (mode == "block")
            and data.get("research_load_horizon", False) == (horizon and mode == "block")
            and ("--research-load-horizon" in provenance["command"]) == (horizon and mode == "block")
            and not provenance["worktree_status"] and "--no-sleep" in provenance["command"],
            "wrong no-sleep configuration")
    require(data["complete"] and data["all_state_finite"] and not data["fault"] and data["reset_exact"]
            and data["replay_bit_identical"] and data["replay_compared_ticks"] == len(rows) == 360
            and not data["fixture_eligible"] and not data["pass"] and
            not data["floor_tunneling_detected"] and data["architecture_pass"] and data["position_correction_caps_pass"]
            and guard(rows) and all(int(r["sleeping"]) == 0 for r in rows), "invalid no-sleep trajectory")
    window = rows[300:]
    extrema = {k: peak(window, k) for k in FIELDS}
    return dict(csv_sha256=sha256(prefix.with_suffix(".csv").read_bytes()).hexdigest(),
                result_sha256=sha256(prefix.with_suffix(".json").read_bytes()).hexdigest(),
                binary_sha256=provenance["binary_sha256"], replay_ticks=data["replay_compared_ticks"],
                final_sleeping=data["final_sleeping"], max_sat=peak(rows, "oracle_max_overlap_m"),
                max_sat_pair=[data["max_independent_voxel_overlap_body_"+k] for k in "ab"],
                max_floor=peak(rows, "floor_intrusion_m"), max_floor_body=data["max_floor_penetration_body"],
                tail_peak_and_tick=extrema, speed_controls=all(extrema[k][0] < .05 for k in FIELDS[:2]),
                load_attempts=sum(int(r.get("block_load_trials", 0)) for r in window),
                load_accepts=sum(int(r.get("block_load_accepts", 0)) for r in window),
                impact_attempts=sum(int(r.get("block_impact_trials", 0)) for r in window))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--label", default="prp02-r4a-nosleep")
    parser.add_argument("--horizon", action="store_true")
    args = parser.parse_args()
    results = {mode: summarize(args.directory/(args.label+"-"+mode), mode, args.horizon) for mode in ("stock", "block")}
    require(results["block"]["binary_sha256"] == results["stock"]["binary_sha256"], "mixed binaries")
    print(json.dumps(dict(scope="No sleeping, all 216 bodies, tail ticks 301 to 360. Timing intentionally excluded.",
                          modes=results), indent=2, sort_keys=True, allow_nan=False))


if __name__ == "__main__":
    main()
