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


def preparation(data):
    """Check one-step reuse and report the cost on both sides of the split."""
    keys = {"prepare_ms", "prepared_cells", "reused_cells"}
    if not any(keys.intersection(r) for r in data):
        return
    previous = prepared = reused = 0
    costs, pairs = [], []
    for i, row in enumerate(data):
        if not keys.issubset(row):
            raise ValueError(f"incomplete preparation at tick {i+1}")
        count, used, cost = (row[k] for k in ("prepared_cells", "reused_cells", "prepare_ms"))
        if not (0 <= cost <= row["physics_ms"] + 1e-6 and
                cost + row["ready_ms"] <= row["physics_ms"] + row["snapshot_ms"] + 1e-6):
            raise ValueError(f"unaccounted preparation at tick {i+1}")
        if (not all(math.isfinite(c) and c >= 0 and int(c) == c for c in (count, used))
                or used > min(previous, row["transfers"], row["rebuilt_cells"])
                or (used and (row["cut"] or not row["released"]))):
            raise ValueError(f"invalid reuse at tick {i+1}")
        if count:
            costs.append(cost)
        if previous:
            pairs.append(max(data[i-1]["frame_ms"], row["frame_ms"]))
        previous = count
        prepared += count
        reused += used
    print("early geometry cells", int(prepared), "reused", int(reused),
          "discarded", int(prepared - reused - previous), "pending", int(previous))
    print("preparation on proposing tick", len(costs), summary(costs),
          "slower frame of each pair", len(pairs), summary(pairs))


def presentation(data):
    # Reconstruct the revision solely from the ownership changes.
    # Verify that every painted tick got exactly that tick's skin.
    revisions = [0]
    gaps, delays, lag, poses = [], [], [], []
    submitted = 0
    for i, row in enumerate(data, 1):
        if not (row["transfers"] >= 0 and int(row["transfers"]) == row["transfers"]):
            raise ValueError(f"invalid transfer count at tick {i}")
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
    preparation(data)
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
    if "surfaces_ms" in data[0]:
        available, waits = [], []
        for row in data:
            start, finish = row["surfaces_ms"], row["ready_ms"]
            wait = row["commit_wait_ms"]
            if not 0 <= start <= finish or not 0 <= wait <= row["render_ms"]:
                raise ValueError(f"invalid display barrier at tick {row['tick']}")
            if start:
                if not row["transfers"] or start < row["ownership_ms"]:
                    raise ValueError(f"invalid private projection at tick {row['tick']}")
                if start + row["tree_ms"] > finish + 1e-6:
                    raise ValueError(f"collision work after commit at tick {row['tick']}")
                available.append(finish - start)
                waits.append(wait)
        print("private projection window", len(available), summary(available),
              "wait before framebuffer write", summary(waits))
    if "frame_to_commit_ms" in data[0]:
        commits, tails = [], []
        for row in data:
            commit = row["frame_to_commit_ms"]
            submitted = row["submitted_ms"] - row["begin_ms"]
            if not (0 <= row["ready_ms"] <= commit + 1e-6 and
                    commit <= submitted + 1e-6 and submitted <= row["frame_ms"] + 1e-6):
                raise ValueError(f"out of order commit at tick {row['tick']}")
            if row["transfers"]:
                commits.append(commit)
                tails.append(max(0, submitted - commit))
        print("changed frame start to commit", len(commits), summary(commits),
              "commit to submission", summary(tails))
    return delays


def enforce(metric, data, delays):
    """Fail closed when the requested boundary is absent from an older capture."""
    if not metric:
        return
    if metric == "commit" and delays is None:
        raise ValueError("incomplete commit history")
    changed = [r for r in data if r.get("transfers", 0) > 0]
    if metric == "submit":
        if delays is None or len(delays) != len(changed):
            raise ValueError("incomplete submission history")
        values = delays
    else:
        field = {"ready": "total_ms" if "revision" in data[0] else "ready_ms",
                 "commit": "frame_to_commit_ms", "frame": "frame_ms",
                 "physics": "physics_ms"}[metric]
        samples = data if metric in ("frame", "physics") or field == "total_ms" else changed
        if any(field not in r for r in samples):
            raise ValueError(f"capture lacks {field}")
        values = [r[field] for r in samples]
    if not values or not all(math.isfinite(v) and v >= 0 for v in values):
        raise ValueError(f"empty or invalid {metric} timing")
    limit = 4.5 if metric == "physics" else FRAME
    late = sum(v > limit for v in values)
    if late:
        raise ValueError(f"{metric} late on {late} of {len(values)} samples")


def slowest_window(rows, width=300):
    """Most elapsed work in a contiguous window, preferring the first tie."""
    if width <= 0:
        raise ValueError("invalid window length")
    first, peak, running = 0, -1, 0.0
    for i, row in enumerate(rows):
        running += row["frame_ms"]
        if i >= width:
            running -= rows[i - width]["frame_ms"]
        if i + 1 >= width and running > peak:
            first, peak = i + 1 - width, running
    return rows[first:first + width] if len(rows) >= width else []


# Compare the emitted strings. Converting the 64-bit world hashes to
# doubles would lose the low bits. Polygon and caster counts refer to
# renderer-specific primitives, so only compare physical geometry here.
WORLD_FIELDS = """tick cut crushed shed released fractures broken bodies awake chips fixed detached
    grains patches queries witnesses rubble_hits impacts overlap_mm travel speed stress drop
    substeps retries active_chips transfers rebuilt_cells rebuilt_tiles new_boxes new_panels
    world_revision painted_tick painted_revision pose_tick hash""".split()


def compare_world(path, rows, expected=None):
    if not rows:
        raise ValueError("empty comparison run")
    if expected is not None and len(rows) != len(expected):
        raise ValueError(f"expected {len(expected)} ticks, got {len(rows)}")
    for i, row in enumerate(rows):
        if row.get("tick") != str(i + 1):
            raise ValueError(f"missing or reordered tick {i + 1}")
        digest = row.get("hash")
        if not digest or not digest.isdecimal() or int(digest) >= 1 << 64:
            raise ValueError(f"missing or invalid hash at tick {i + 1}, record with --verify")
        for k in WORLD_FIELDS:
            if not row.get(k):
                raise ValueError(f"missing {k} at tick {i + 1}")
            if expected is not None and row[k] != expected[i][k]:
                raise ValueError(f"tick {i + 1} {k} differs, expected {expected[i][k]}, got {row[k]}")
    if expected is not None:
        print(f"{path.name} matched {len(WORLD_FIELDS)} fields across {len(rows)} ticks")
    return rows


def read_csv(path):
    opener = gzip.open if path.suffix == ".gz" else open
    with opener(path, "rt", newline="") as file:
        return list(csv.DictReader(file))


def report(path, metric=None, rows=None):
    if rows is None:
        rows = read_csv(path)
    data = [{k: float(v) for k, v in row.items() if v and k != "hash"} for row in rows]
    if not data:
        raise ValueError("empty run")
    if "revision" in data[0]:
        print(f"{path.name}  n  ownership  products  hierarchy  total")
        for name, rows in [("all", data), ("large", [r for r in data if r["transfers"] >= 10000])]:
            print(name, len(rows), *(summary([r[k] for r in rows]) for k in
                                    ("ownership_ms", "products_ms", "index_ms", "total_ms")))
        enforce(metric, data, None)
        return

    if any(r["tick"] != i for i, r in enumerate(data, 1)):
        raise ValueError("missing or reordered tick")
    delays = presentation(data) if "painted_tick" in data[0] else None
    groups = {"all": data,
              "moving": [r for r in data if r["awake"] > 0],
              "high": [r for r in data if 1601 <= r["tick"] <= 1900],
              "cut": [r for r in data if r["cut"] > 0],
              "release": [r for r in data if r["released"] > 0],
              "large": [r for r in data if r.get("transfers", 0) >= 10000],
              "change": [r for r in data if r.get("transfers", 0) > 0]}
    window = slowest_window(data)
    if window:
        groups[f"slowest-{window[0]['tick']:.0f}-{window[-1]['tick']:.0f}"] = window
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
    enforce(metric, data, delays)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", nargs="+", type=Path)
    parser.add_argument("--same-world", action="store_true",
                        help="compare each verified trajectory and painted revision to the first CSV")
    parser.add_argument("--enforce", choices=("ready", "commit", "submit", "frame", "physics"),
                        help="fail on a single late sample or missing timing at this boundary")
    print("Nearest-rank p50/p95/p99/max milliseconds (misses). "
          "Limits 1000/60 ms, physics 4.5 ms. Ready only on material changes.")
    args = parser.parse_args()
    if args.same_world and len(args.csv) < 2:
        parser.error("--same-world needs at least two --verify runs")
    failures = []
    reference = None
    for source in args.csv:
        try:
            rows = read_csv(source)
            if args.same_world:
                compare_world(source, rows, reference)
                if reference is None:
                    reference = rows
            report(source, args.enforce, rows)
        except (ValueError, KeyError) as error:
            failures.append(f"{source.name} {error}")
    if failures:
        raise SystemExit("\n".join(failures))
