#!/usr/bin/env python3
"""Corroborate the R4B frozen pair tape, accounting, passive clocks and exact-coordinate census."""
import argparse
from collections import Counter
import csv
import hashlib
import json
from pathlib import Path
import statistics

from live_gate import key
from live_reduced import TAGS, parse
from pair_capture import PHASES
from verify import require

FIELDS = ("tick narrowphase_sdf_pair_calls narrowphase_plane_pair_calls raw_sdf raw_plane retained "
          "duplicate_contacts sdf_queries scalar_field_probes full_field_probes optimized_patches projection_probes "
          "projection_face_tests projection_pruned_planes projection_pruned_rows patch_search_limit_hits "
          "boundary_normal_queries analytic_queries analytic_refresh_queries sdf_ns plane_ns").split()
PROBES = ("calls prior_satisfies_probe prior_full prior_vertex inside probes probes_at_repeats "
          "probes_at_vertices full_probes full_at_repeats").split()
LABELS = "vertex center corner seed trial descent final vertex_projection final_projection".split()
PINS = {"calls": "bbb6f4ad6384a2eeb5d4821e4cbfcf87ab5ff8defad0a7a29d42446c79771bb8",
        "witnesses": "7b43bad43dd276a93120ca3bdaef55470a9aec01f2735707de5fafcfd7d01444"}


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def canonical(matrix, n):
    prefix = matrix/(matrix.name+"-block-"+str(n))
    data = json.loads(prefix.with_suffix(".json").read_text())
    with prefix.with_suffix(".csv").open() as stream:
        rows = list(csv.DictReader(stream))
    require(data["research_load_horizon"] and data["threads"] == n and len(rows) == 360 and
            data["replay_bit_identical"] and data["reset_exact"] and data["dynamic_voxels"] == 23368,
            "wrong source")
    return rows, int(data["initial_state_hash"])


def check_trace(path, matrix, n):
    rows, initial = canonical(matrix, n)
    trial, events, _ = parse(path.read_bytes())
    require(initial == trial.initial and len(trial.ids) == 216 and
            trial.steps == {int(r["tick"]): key(r) for r in rows} and
            all(events[int(r["tick"])][k] == int(r["block_"+k]) for r in rows for k in TAGS),
            "instrumentation changed state, SAT, contacts or seed work")
    return sha(path)


def phase(path):
    frames = []
    for row in path.read_text().splitlines():
        t, total, *split = map(float, row.split())
        require(t == len(frames)+1 and min(split) >= 0 and 0 <= total-sum(split) < .01, "bad stage sum")
        frames.append(dict(zip(["total", *PHASES], [total, *split], strict=True)))
    require(len(frames) == 360, "time horizon")
    result = {}
    for name, a, b in (("first_100", 1, 100), ("crowded", 36, 65), ("sleep", 141, 360)):
        result[name] = {k: round(statistics.mean(r[k] for r in frames[a-1:b]), 6) for k in frames[0]}
    return dict(raw_sha256=sha(path), mean_ms=result)


def replay(path, reference):
    counts, census = Counter(), {}
    stage = None
    t = 0
    for line in path.read_text().splitlines():
        tag, *words = line.split()
        if tag == "F":
            r = dict(zip(FIELDS, map(int, words), strict=True))
            t += 1
            require(t == r["tick"] and min(r.values()) >= 0, "pair replay order")
            q = reference[t-1]
            for k in FIELDS:
                if k in ("raw_sdf", "raw_plane", "retained", "sdf_ns", "plane_ns"):
                    continue
                require(int(q[k]) == r[k], f"pair replay {t} {k}")
            require(r["raw_sdf"]+r["raw_plane"] == int(q["raw_contacts"]) and
                    r["retained"] == int(q["total_contact_rows"])+int(q["discarded_sleeping_contact_rows"]) and
                    r["sdf_queries"] == r["scalar_field_probes"]+r["full_field_probes"],
                    "raw, reduction or probe accounting")
            counts.update(r)
        elif tag == "C":
            name = LABELS[int(words[0])]
            require(name not in census, "duplicate census label")
            census[name] = dict(zip(PROBES, map(int, words[1:]), strict=True))
        elif tag == "T":
            require(stage is None, "duplicate phase totals")
            stage = dict(zip(("sample_ns", "patch_ns", "reduce_ns", "project_inside_ns", "inside"),
                             map(int, words), strict=True))
        else:
            raise ValueError(tag)
    require(t == 360, "incomplete pair tape")
    counts.pop("tick")
    times = dict(sdf_ns=counts.pop("sdf_ns"), plane_ns=counts.pop("plane_ns"))
    if stage is not None:
        times.update(stage)
    return counts, times, census


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("matrix", type=Path)
    args = p.parse_args()
    folder, matrix = args.folder, args.matrix
    pins = {name: sha(folder/"export"/(name+".bin")) for name in PINS}
    require(pins == PINS, "uncertified tapes")
    traces = {"export": check_trace(folder/"export/1.trace", matrix, 1)}
    stages = {}
    for k in (1, 8):
        traces[k] = check_trace(folder/"timer"/f"{k}.trace", matrix, k)
        stages[k] = phase(folder/"timer"/f"{k}.times")
    require(traces["export"] == traces[1], "raw export and split clock traces differ")
    rows = canonical(matrix, 1)[0]
    counts, _, _ = replay(folder/"raw.out", rows)
    check, _, census = replay(folder/"census.out", rows)
    require(counts == check and set(census) == set(LABELS), "incomplete census")
    require(census["center"]["calls"] == counts["optimized_patches"] == census["final"]["calls"] and
            census["corner"]["calls"] == 4*counts["optimized_patches"], "seed coverage")
    remainder = counts["sdf_queries"] - sum(v["probes"] for v in census.values())
    require(0 <= remainder and remainder == counts["projection_probes"] -
            sum(census[k]["probes"] for k in LABELS[-2:]), "missing non-projection calls")
    timers = {}
    for label in ("reference1", "timed1", "exits1", "exits2", "timed2", "reference2"):
        more, times, _ = replay(folder/(label+".out"), rows)
        require(more == counts, "timed probe counter drift")
        if label.startswith("exits"):
            require(times["inside"] == sum(census[k]["inside"] for k in LABELS[-2:]),
                    "inside population drift")
        timers[label] = times
    print(json.dumps(dict(pins=pins, traces={str(k): v for k,v in traces.items()}, counts=counts,
                          repeated_points_by_direction=census, recovery_probe_remainder=remainder,
                          diagnostic_timings=timers, world_phases=stages,
                          scope="360 frozen R4B steps. Replay checks every dynamic raw witness on raw runs. "
                                "Timers exclude shape/tape setup, validation and raw copying; clocks perturb work. "
                                "Negative projection time is a subset of sample and patch time."),
                     indent=2, sort_keys=True, allow_nan=False))


if __name__ == "__main__":
    main()
