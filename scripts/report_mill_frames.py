#!/usr/bin/env python3
"""Distribution and deadline report for a native Mill or volume replay CSV."""

import argparse
import csv
import gzip
import math
from pathlib import Path
from statistics import mean

FRAME = 1000 / 60


def summary(values, limit=FRAME):
    if not values:
        return "-"
    if not all(math.isfinite(v) and v >= 0 for v in values):
        raise ValueError("invalid sample")
    values = sorted(values)
    q = [values[math.ceil(p * len(values) / 100) - 1] for p in (50, 95, 99, 100)]
    return "/".join(f"{x:.3f}" for x in q) + f" ({sum(v > limit for v in values)})"


def presentation(data):
    # Reconstruct the revision solely from the ownership changes.
    # Verify that every painted tick got exactly that tick's skin.
    revisions = [0]
    gaps, delays, lag, poses = [], [], [], []
    submitted = 0
    for i, row in enumerate(data, 1):
        revisions.append(i if row["transfers"] else revisions[-1])
        tick = int(row["painted_tick"])
        if (row["world_revision"] != revisions[i] or tick != row["painted_tick"]
                or tick not in (i-1, i) or row["painted_revision"] != revisions[tick]):
            raise ValueError(f"stale or invalid revision at tick {i}")
        if "pose_tick" in row:
            if tick != i or row["pose_tick"] not in (i-1, i):
                raise ValueError(f"missed publication at tick {i}")
            poses.append(i - row["pose_tick"])
        if not submitted <= row["begin_ms"] <= row["submitted_ms"]:
            raise ValueError(f"out of order timestamp at tick {i}")
        if submitted:
            gaps.append(row["submitted_ms"] - submitted)
        submitted = row["submitted_ms"]
        lag.append(i-tick)
    if min(lag) != max(lag):
        raise ValueError("overlap changed during the benchmark")
    for i, row in enumerate(data):
        if row["transfers"] and i + lag[i] < len(data):
            shown = data[i + lag[i]]
            if shown["painted_revision"] != row["world_revision"]:
                raise ValueError(f"missing painted revision {i + 1}")
            delays.append(shown["submitted_ms"] - row["begin_ms"])
    pending = sum(bool(r["transfers"]) for r in data) - len(delays)
    print("paint lag in ticks", lag[0], "submit gap", summary(gaps))
    if poses:
        if max(poses) != min(poses):
            raise ValueError("motion phase changed during benchmark")
        print("pose at start of integration" if poses[0] else "pose at end of integration")
    print("changed tick start to first submission", len(delays), summary(delays),
          "pending at end", pending)
    if "early_render_ms" in data[0]:
        early = []
        for row in data:
            t = row["early_render_ms"]
            if not 0 <= t <= row["render_ms"] or t and (not row["transfers"] or lag[0]):
                raise ValueError(f"invalid early drawing time at tick {row['tick']}")
            if t:
                early.append(t)
        print("fragment preparation included in render time", len(early), summary(early))


def report(path):
    opener = gzip.open if path.suffix == ".gz" else open
    with opener(path, "rt", newline="") as file:
        data = [{k: float(v) for k, v in row.items() if v and k != "hash"}
                for row in csv.DictReader(file)]
    if not data:
        raise ValueError("empty run")
    if "revision" in data[0]:
        print(f"{path.name}  n  ownership  products  hierarchy  total")
        for name, rows in [("all", data), ("large", [r for r in data if r["transfers"] >= 10000])]:
            print(name, len(rows), *(summary([r[k] for r in rows]) for k in
                                    ("ownership_ms", "products_ms", "index_ms", "total_ms")))
        return

    if any(r["tick"] != i for i, r in enumerate(data, 1)):
        raise ValueError("missing or reordered tick")
    if "painted_tick" in data[0]:
        presentation(data)
    groups = {"all": data,
              "moving": [r for r in data if r["awake"] > 0],
              "high": [r for r in data if 1601 <= r["tick"] <= 1900],
              "cut": [r for r in data if r["cut"] > 0],
              "release": [r for r in data if r["released"] > 0],
              "large": [r for r in data if r.get("transfers", 0) >= 10000],
              "change": [r for r in data if r.get("transfers", 0) > 0]}
    print(f"{path.name}  n  work_fps  whole  physics  ready")
    for name, rows in groups.items():
        if not rows:
            continue
        times = [r["frame_ms"] for r in rows]
        print(name, len(rows), f"{1000 / mean(times):.2f}", summary(times),
              summary([r["physics_ms"] for r in rows], 4.5),
              summary([r["ready_ms"] for r in rows if r.get("transfers", 0)]))
    if groups["change"]:
        print("largest transfer and all late publications")
        peak = max(groups["change"], key=lambda r: r["transfers"])
        for r in groups["change"]:
            if r is peak or r["ready_ms"] > FRAME:
                print(" ", *(f"{k}={r[k]:g}" for k in
                             ("tick", "transfers", "rebuilt_cells", "ownership_ms", "ready_ms",
                              "tree_ms", "tree_caller_cpu_ms", "physics_ms", "frame_ms") if k in r))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", nargs="+", type=Path)
    print("Nearest-rank p50/p95/p99/max milliseconds (misses). "
          "Limits 1000/60 ms, physics 4.5 ms. Ready only on material changes.")
    for source in parser.parse_args().csv:
        report(source)
