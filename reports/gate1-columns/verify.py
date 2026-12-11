#!/usr/bin/env python3
"""Read-only, deterministic reproduction of two *failures*, not a gate."""
import argparse
import csv
import gzip
import hashlib
import json
import math
import subprocess
from collections import Counter, namedtuple
from pathlib import Path

REPORTS = Path(__file__).resolve().parents[1]
STACK = (25, 61, 97, 133, 169, 205)
LATE = range(240, 361)
# From the original 216-body forward projection, not a hash of a reduced World.
# Hash B then C records in emission order, without the tag and comma, with LF.
PROJECTIONS = {
    "stack": "30c0e9a725251363e4d86e0604b4eb51457598224a21bf5e8d130fb20d8640d1",
    "peer": "7ea18fc4a473ed6c3c0c3a1d32974801c42d9386af9ffeedb9716b13e84e4075",
    "peak": "3bbac1a9827091b229adb5c0ffef83cb0ac50d6841474c207d249aac6d11682d",
}
Step = namedtuple("Step", "state_hash sleeping dynamic_impulse_pairs contact_wake_events "
                         "total_contact_rows warm_hits oracle_max_overlap_m oracle_body_a oracle_body_b")
Pose = namedtuple("Pose", "timer sleeping p v w")


def require(ok, why):
    if not ok:
        raise SystemExit("MISMATCH: " + why)


class Trial:
    def __init__(self, text):
        self.steps, self.bodies, self.cache = {}, {}, {}
        lines = text.splitlines(keepends=True)
        for line in lines:
            tag, row = line.split(",", 1)
            fields = row.split(",")
            t = int(fields[0])
            if tag == "I":
                self.initial = t
            elif tag == "H":
                self.steps[t] = Step(*map(int, fields[1:7]), float(fields[7]), *map(int, fields[8:]))
            elif tag == "B":
                self.bodies[t, int(fields[1])] = row
            elif tag == "C":
                self.cache[t, int(fields[1]), int(fields[2])] = row
            else:
                raise ValueError(tag)
        self.ids = sorted(i for t, i in self.bodies if t == 1)
        require(len(lines) == 1 + len(self.steps) + len(self.bodies) + len(self.cache), "duplicate rows")
        require(list(self.steps) == list(range(1, len(self.steps)+1)) and
                len(self.bodies) == len(self.ids)*len(self.steps), "incomplete trace")

    def pose(self, t, i):
        # B: tick, ID, quiet time, sleeping, COM, quaternion, linear v, angular v, mass
        a = list(map(float, self.bodies[t, i].split(",")))
        return Pose(a[2], bool(a[3]), a[4:7], a[11:14], a[14:17])

    def projection(self, ids, end):
        bodies = [r for (t, i), r in self.bodies.items() if t <= end and i in ids]
        cache = [r for (t, a, b), r in self.cache.items() if t <= end and (a in ids or b in ids)]
        return bodies, cache

    def first_load(self, a, b):
        # C: tick, original IDs, row count, sum of cached normal scalars, tangent vector
        return next((t for (t, i, j), r in self.cache.items()
                     if (i, j) == (a, b) and float(r.split(",")[4]) > 0), None)


def references():
    source = REPORTS / "cycle6-attempt2-t1.csv"
    require(hashlib.sha256(source.read_bytes()).hexdigest() ==
            "d6af9c5bade26355c625acdab1d71bdb37dad9951253caf57521c7ba99ed1966", "archive SHA")
    expected = {}
    for name in ["cycle6-attempt2-t1", "cycle6-attempt2-t2", "cycle6-attempt2-t4",
                 "cycle6-attempt2-t8", "cycle5-attempt3-gate1", "cycle5-final-sleep-observation"]:
        current = {}
        with (REPORTS / (name + ".csv")).open() as stream:
            for r in csv.DictReader(stream):
                vals = [int(r[k]) for k in Step._fields[:6]]
                sat = float(r["oracle_max_overlap_m"])
                pair = [int(r[k]) if sat else 0 for k in Step._fields[-2:]]
                current[int(r["tick"])] = Step(*vals, sat, *pair)
        require(list(current) == list(range(1, 361)), name + " length")
        require(not expected or current == expected, name + " hashes/contacts/SAT")
        expected = current
    return expected


def check_late(stack):
    path = REPORTS / "cycle5-final-sleep-trace.jsonl.gz"
    require(hashlib.sha256(path.read_bytes()).hexdigest() ==
            "567830b736f7572f59a291227c4508c07745753b17f26b17c31308430f207ada", "trace SHA")
    lines = gzip.decompress(path.read_bytes()).splitlines()
    half = len(lines) // 2
    require(lines[:half] == lines[half:], "archived reset trace")
    counts, hits = Counter(), Counter()
    predicates = positions = 0
    for line in lines[:half]:
        r = json.loads(line)
        t, tag = r["tick"], r["type"]
        if tag == "awake":
            if t in (300, 360):
                require(tuple(b["id"] for b in r["bodies"]) == STACK, f"awake IDs at {t}")
            for b in r["bodies"]:
                if b["id"] in STACK:
                    p = stack.pose(t, b["id"])
                    require(b["island"] == 25 and b["position"] == p.p and b["timer"] == p.timer,
                            f"position/timer at {t}")
                    positions += 1
        elif tag == "predicate" and r["body"] in STACK:
            p = stack.pose(t, r["body"])
            require(p.v == r["velocity"] and p.w == r["angular_velocity"]
                    and bool(r["quiet"]) == (p.timer > 0), f"velocity/quiet at {t}")
            predicates += 1
        elif tag == "matches" and any(i in STACK for i in r["pair"]):
            counts[t] += len(r["rows"])
            hits[t] += sum(c["match"] >= 0 for c in r["rows"])
    require(positions == predicates == 726, "late body sample count")
    for t in LATE:
        s = stack.steps[t]
        require((s.total_contact_rows, s.warm_hits) == (counts[t], hits[t]), f"cache at {t}")
    for t in range(36, 361):
        s = stack.steps[t]
        require((s.dynamic_impulse_pairs, s.contact_wake_events) == (5, 0), f"impulses/wake at {t}")
        for a, b in zip((0,)+STACK, STACK):
            require(float(stack.cache[t, a, b].split(",")[4]) > 0, f"lost support at {t}: {a}/{b}")


def sway(stack):
    # Compare two kinematic predictions of top horizontal velocity. No fit,
    # force law or changes to simulation. Neither model assumes a sleep policy.
    horizontal_v2 = Counter()
    vertical = rigid_error = chain_error = 0.0
    for t in LATE:
        column = [stack.pose(t, i) for i in STACK]
        base, tip = column[0], column[-1]
        for i, b in zip(STACK, column):
            horizontal_v2[i] += b.v[0]**2 + b.v[2]**2
        vertical += tip.v[1]**2
        for j, k, l in [(0, 1, 2), (2, 0, 1)]:
            def rotational(a, b, w):
                return w[k]*(b.p[l]-a.p[l]) - w[l]*(b.p[k]-a.p[k])
            observed = tip.v[j] - base.v[j]
            rigid_error += (observed - rotational(base, tip, base.w))**2
            chain = sum(rotational(a, b, [(x+y)/2 for x, y in zip(a.w, b.w)])
                        for a, b in zip(column, column[1:]))
            chain_error += (observed - chain)**2
    top = horizontal_v2[205]
    return dict(horizontal_rms_m_s=[round(math.sqrt(horizontal_v2[i]/len(LATE)), 8) for i in STACK],
                top_horizontal_v2_fraction=round(top/(top+vertical), 6),
                relative_horizontal_rms_errors=dict(rigid=round(math.sqrt(rigid_error/top), 6),
                                                    linked=round(math.sqrt(chain_error/top), 6)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("observer", type=Path)
    parser.add_argument("--full-trace", type=Path, help="optional stdout of 'observe full 4'")
    args = parser.parse_args()
    archive = references()
    full = None
    if args.full_trace:
        full = Trial(args.full_trace.read_text())
        require(full.initial == 11370402964725632251 and len(full.ids) == 216 and
                len(full.steps) == 360, "full initial state or extent")
        for t in archive:
            require(full.steps[t] == archive[t], f"full hash, contact counts or SAT at {t}")
    cases = {}
    for name in ["stack", "peer", "five", "base", "peak", "solo"]:
        def run(threads):
            return subprocess.check_output([args.observer.resolve(), name, str(threads)], text=True)
        raw = run(1)
        require(raw == run(4), name + " 1/4-worker trace")
        cases[name] = trial = Trial(raw)
        if name in PROJECTIONS:
            projection = trial.projection(trial.ids, len(trial.steps))
            digest = hashlib.sha256("".join(projection[0]+projection[1]).encode("ascii")).hexdigest()
            require(digest == PROJECTIONS[name], name + " frozen full projection")
            if full:
                require(projection == full.projection(trial.ids, len(trial.steps)), name + " fresh full projection")
    stack, peer, peak = cases["stack"], cases["peer"], cases["peak"]
    check_late(stack)
    split = next(t for t in stack.steps if stack.steps[t].dynamic_impulse_pairs !=
                 peer.steps[t].dynamic_impulse_pairs)
    require(split == 40 and peer.steps[split].dynamic_impulse_pairs == 3, "peer pair-count split")
    quiet_split = {i: next(t for t in stack.steps if bool(stack.pose(t, i).timer) !=
                           bool(peer.pose(t, j).timer)) for i, j in zip(STACK, peer.ids)}
    sleep = {n: next((t for t, s in x.steps.items() if s.sleeping == len(x.ids)), None)
             for n, x in cases.items() if len(x.steps) == 360}
    require(sleep == {"stack": None, "peer": 256, "five": 141, "base": 86}, "first sleep")
    for n, t in sleep.items():
        x = cases[n]
        require(all(s.sleeping == (len(x.ids) if t and k >= t else 0)
                    for k, s in x.steps.items()), n + " sleep continuity")
    for x, control, link, tick in [(stack, "five", (169, 205), 36), (peak, "solo", (59, 65), 31)]:
        first = next(t for (t, i), row in cases[control].bodies.items() if row != x.bodies[t, i])
        require(first == x.first_load(*link) == tick, control + " first split")
    require(all(stack.bodies[36, i] != cases["five"].bodies[36, i] for i in STACK[:-1]),
            "lower five did not all diverge at first top load")
    require(peak.steps[34][6:] == archive[34][6:] and cases["solo"].steps[34][6:] ==
            (0.022103457173993785, 137, 173), "SAT at 34")
    require([t for t, s in archive.items() if s.oracle_max_overlap_m > .025] == [34], "strict SAT breaches")
    last = {i: max(t for t in stack.steps if not stack.pose(t, i).timer) for i in STACK}
    print(json.dumps(dict(strict_gate="FAIL", full_trace_checked=bool(full), compact_reset_and_workers="exact",
                          first_peer_pair_count_split=split, first_peer_quiet_split=quiet_split,
                          first_all_sleep=sleep, last_nonquiet=last, **sway(stack),
                          peak_sat_mm={n: max(s.oracle_max_overlap_m for s in x.steps.values())*1000
                                       for n, x in cases.items()}), indent=2))


if __name__ == "__main__":
    main()
