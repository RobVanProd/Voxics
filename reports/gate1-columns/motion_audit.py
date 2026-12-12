#!/usr/bin/env python3
"""Risk ledger for the early R4A pose-path audit; not a replacement for the gate."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path

from live_gate import key, provisional
from live_reduced import parse
import verify
from verify import require


def analyze(folder, matrix, mode):
    prefix = matrix/(matrix.name+"-"+mode+"-4")
    rows = provisional.read_rows(prefix.with_suffix(".csv"))
    events = {}
    raw = (folder/(mode+".trace")).read_bytes()
    trace = parse(raw)[0] if mode == "block" else verify.Trial(raw.decode())
    data = json.loads(prefix.with_suffix(".json").read_text())
    require(trace.initial == int(data["initial_state_hash"]) and len(trace.ids) == 216 and
            trace.steps == {i: key(r) for i, r in enumerate(rows[:40], 1)}, "motion vs official states")
    snapshots = {}
    peaks = {}
    proof = {}
    active = None
    sweep = (folder/(mode+".sweep")).read_bytes()
    for line in sweep.decode().splitlines():
        tag, *v = line.split()
        if tag == "S":
            active = tuple(map(int, v))
            require(active not in snapshots, "duplicate snapshot")
            snapshots[active] = {}
        elif tag == "E":
            event = tuple(map(int, v[:3]))
            require(event not in events, "duplicate travel overrun")
            events[event] = tuple(map(float, v[3:]))
            require(events[event][0] > events[event][1] > 0, "travel overrun sign")
        elif tag == "P":
            a, b = map(int, v[:2])
            require(active and (a, b) not in snapshots[active] and 0 <= a < b <= 216, "bad pair")
            snapshots[active][a, b] = float(v[2]), int(v[3]), int(v[4])
            require(float(v[2]) > 0 and 0 <= int(v[4]) <= 8, "depth or row cap")
        elif tag == "M":
            group = snapshots[active]
            peak = tuple(max((d for (a, _), (d, _, _) in group.items() if bool(a) == k), default=0.)
                         for k in (True, False))
            require(peak == tuple(map(float, v)), "phase vs pair peak")
            peaks[active] = peak
            active = None
        elif tag == "W":
            kind, intervals, mids, low, high, unknown, breaches = v
            category = ("dynamic", "floor", "not_queried")[int(kind)]
            proof[category] = dict(intervals=int(intervals), midpoints=int(mids), lower_m=float(low),
                                   upper_m=float(high), unresolved=int(unknown), witnessed=int(breaches))
        else:
            raise ValueError(tag)
    require(list(peaks) == [(t, s, p) for t in range(1, 41) for s in range(4) for p in range(4)],
            "incomplete motion history")
    require(len(proof) == 3 and sum(p["intervals"] for p in proof.values()) == 40*4*3*(216*217//2),
            "motion interval count")
    counts = Counter(e[0] for e in events)
    for t, row in enumerate(rows, 1):
        require(counts[t] == int(row["discovery_envelope_exceedances"]), "changed event count")
        if t <= 40:
            sat, floor = peaks[t, 3, 3]
            require(sat == float(row["oracle_max_overlap_m"]) and abs(floor-float(row["floor_intrusion_m"])) < 1e-12,
                    "independent occupancy disagreement")
    stages = {}
    for phase, name in enumerate(("input", "integrated", "correction_1", "correction_2")):
        pairs = [(record[0], t, s, a, b) for (t, s, p), values in snapshots.items()
                 if phase == p for (a, b), record in values.items()]
        stages[name] = {category: max(x for x in pairs if bool(x[3]) == test)
                        for category, test in (("dynamic", True), ("floor", False))}
    for category in ("dynamic", "floor"):
        p = proof[category]
        require(max(stage[category][0] for stage in stages.values()) <= p["lower_m"]+1e-12 and
                p["lower_m"] <= p["upper_m"] and p["upper_m"]-p["lower_m"] <= .00005+1e-10 and not p["unresolved"],
                "swept envelope unresolved or escaped "+category)
    unknown = proof["not_queried"]
    require(unknown["intervals"] > 0 and not unknown["unresolved"] and
            unknown["lower_m"] == unknown["upper_m"] == unknown["witnessed"] == 0,
            "unqueried overlap or separation not established")
    unsupported = []
    incident = born = 0
    touching = set()
    for (t, s, p), values in snapshots.items():
        for (a, b), (d, queried, count) in values.items():
            endpoints = {(t, s, a), (t, s, b)} & events.keys()
            new = (a, b) not in snapshots[t, s, 0]
            if not count:
                unsupported.append((t, s, p, a, b, d, queried, bool(endpoints)))
            if endpoints:
                incident += 1
                if new:
                    born += 1
                    touching.update(endpoints)
    return dict(trace_sha256=sha256(raw).hexdigest(), sweep_sha256=sha256(sweep).hexdigest(),
                snapshots=len(peaks), extremes_m_tick_substep_a_b=stages,
                body_substep_excess=len(events), excess_ticks=len(counts),
                positive_pair_samples_incident=incident, disjoint_start_positive_samples_incident=born,
                events_with_new_pair=len(touching), no_row=unsupported, bounds=proof), set(events)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("matrix", type=Path)
    args = p.parse_args()
    a, old = analyze(args.directory, args.matrix, "stock")
    b, new = analyze(args.directory, args.matrix, "block")
    require(a["bounds"]["dynamic"]["lower_m"] > .025, "lost stock positive")
    print(json.dumps(dict(stock=a, block=b, common=len(old & new), stock_only=len(old-new),
                          candidate_only=len(new-old),
                          scope="Independent candidate indexing; same SAT axes. Linear COM, short-arc rotation per phase, "
                                "first 40 ticks only. Engineering bounds, not formal interval arithmetic."),
                     sort_keys=True, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
