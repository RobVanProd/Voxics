#!/usr/bin/env python3
"""Project 73 frozen starts, reconstitute stock and test one detached reaction each."""
import argparse
from collections import defaultdict
from hashlib import sha256
import json
import math
from pathlib import Path
import subprocess
from types import SimpleNamespace

import coupled_slip as cs
import frozen_sweeps as fs
import impact_block as joint
import patch_forward_sets as matrix
import patch_sets
import peak_ledger as peak
import turnover_census as census
from verify import require

TAPS = "dcb3a46bbcf3a00a9b39cef94bb9e0afb54f7244994ee0ad44e6ae902eb3d64e"


def read(directory, full):
    require(sha256((directory/"full.trace").read_bytes()).hexdigest() == census.TRACE, "stock rerun")
    raw = (directory/"full.taps").read_bytes()
    require(sha256(raw).hexdigest() == TAPS, "stock tap receipt")
    blocks = defaultdict(lambda: defaultdict(list))
    for line in raw.decode("ascii").splitlines():
        tag, t, s, *fields = line.split(",")
        if tag not in "BGVIPQKFMLJY":
            continue
        i = 3 if tag == "F" else 0
        record = tuple(map(int, fields[:i]))+tuple(map(float, fields[i:]))
        require(all(map(math.isfinite, record)), "nonfinite stock state")
        blocks[int(t), int(s)][tag].append(record)
    for (t, s), d in blocks.items():
        require(len(d["B"]) == len(d["Q"]) == len(full.ids) and d["K"] == [(1/240, .7, 4.)], "input")
        require(len(d["F"]) == len(d["J"]) == len(d["L"]), "complete impulses")
        for j, q in enumerate(d["Q"]):
            if s == 3:
                end = tuple(map(float, full.bodies[t, j+1].split(",")[4:]))
                require(q[2:5]+q[14:]+q[5:11]+(q[1],) == end, "tick-end pose")
            else:
                require(q == blocks[t, s+1]["B"][j], "within-tick continuity")
    return blocks


def interval(events, records):
    t, s = events["t"], events["s"]
    times = [(t, j) for j in range(s, 4)]
    if s == 3:
        times.extend((t+1, j) for j in range(4))
    full = [records[time] for time in times]
    # Include every endpoint connected by any of the stock interval's
    # retained constraints. Only the observer chooses this horizon. The
    # alternate reaction sees the first frame of the current component.
    linked = {events["a"], events["b"]}
    while True:
        old = len(linked)
        for d in full:
            for a, b, *_ in d["F"]:
                if a in linked or b in linked:
                    linked.update(i for i in (a, b) if i)
        if len(linked) == old:
            break
    ids = sorted(linked)
    remap = {j: i for i, j in enumerate([0, *ids])}
    frames = []
    for d in full:
        keep = [j for j, (a, b, *_) in enumerate(d["F"]) if b in linked or a in linked]
        small = {"K": d["K"]}
        for tag in "BGVIPQMY":
            small[tag] = [(remap[a], *row) for a, *row in d[tag] if a in remap]
        for tag in "FJL":
            small[tag] = [(remap[r[0]], remap[r[1]], *r[2:]) for j in keep for r in [d[tag][j]]]
        frames.append(small)
    pair = (remap[events["a"]], remap[events["b"]])
    actual, comp = joint.component(frames[0], pair)
    require([ids[i-1] for i in actual] == events["members"] and len(comp) == events["rows"],
            "trigger versus recorded component")
    return SimpleNamespace(ids=ids), pair, frames


class Point(fs.Row):
    def __init__(self, f, j, bodies):
        super().__init__(f, j, bodies)
        # General 3D basis branch not exercised by the earlier axial recordings.
        if abs(self.n[0]) >= .5773502691896258 and abs(self.n[1]) >= .5773502691896258:
            t1 = fs.cross(self.n, (0, 0, 1))
            self.t1 = fs.mul(t1, 1./fs.norm(t1))
            self.t2 = fs.cross(self.n, self.t1)
            self.k11 = self.entry(self.t1, self.t1)
            self.k22 = self.entry(self.t2, self.t2)
            self.k12 = self.entry(self.t1, self.t2, diagonal=False)
            self.det = self.k11*self.k22-self.k12*self.k12


def original(data):
    bodies = [fs.Body(m, data) for m in data["M"]]
    rows = [Point(f, j, bodies) for f, j in zip(data["F"], data["J"], strict=True)]
    return bodies, rows


def ordinary(rows):
    for r in rows:
        r.push(fs.add(fs.mul(r.n, r.lam), r.t))
    for _ in range(4):
        for r in rows:
            r.update(.7)


def compare(data, pair):
    take = set(joint.component(data, pair)[1])
    bodies, rows = original(data)
    ordinary(rows)
    require(all(fs.bits(b.v+b.w) == fs.bits(b.native) for b in bodies[1:]), "stock dynamics")
    require(all(fs.bits(r.t+(r.lam,)) == fs.bits(r.native) for r in rows), "stock reactions")
    check = joint.residual([r for i, r in enumerate(rows) if i in take], .7)
    score = dict(stock_work=fs.measure(bodies, rows, .7)["D"], stock_residual=check)
    bodies, rows = original(data)
    active = [r for i, r in enumerate(rows) if i in take]
    other = [r for i, r in enumerate(rows) if i not in take]
    w, g, seed = cs.problem(bodies, active, data)
    solution, attempts, ok = cs.solve(w, g, seed, .7)
    score["stages"] = attempts
    if not ok:
        return None, dict(score, failure="not_converged")
    ordinary(other)
    for r in active:
        r.lam, r.t = 0., fs.ZERO
    joint.set_totals(active, solution)
    for phase in ("simultaneous", "polished"):
        if phase == "polished":
            for _ in range(4):
                for r in active:
                    joint.disk_update(r, .7)
        score[phase] = joint.residual(active, .7)
        try:
            joint.validate(score[phase])
        except SystemExit:
            return None, dict(score, failure="residual_"+phase)
    score["test_work"] = fs.measure(bodies, rows, .7)["D"]
    payload = []
    for f, r in zip(data["F"], rows, strict=True):
        payload.extend((*f[:3], r.lam, *r.t))
    for b in bodies[1:]:
        payload.extend(b.v+b.w)
    return list(map(str, payload)), score


def transfer(event, blocks, exe, reaction=compare):
    trial, ids, frames = interval(event, blocks)
    data = frames[0]
    s = event["s"]
    keep = list(peak.native(data, ids))
    require(len(keep) == 4 and all(f[6:10] == (0., 0., 0., 0.) for f, _, _ in keep), "not cold")
    # Rehydrate the known cold patch with zero impulse. Any previous
    # geometric zero match makes no physical contribution, checked against
    # every original stock impulse, velocity and intermediate pose below.
    pool = [(f[2], True, j[2], *a[3:], *f[3:6]) for f, j, a in keep]
    key = tuple(row[0] for row in pool)
    # The original serializer uses 34 as a dictionary key for ordering
    # only. Real tick labels and measured input come from the event.
    alone = {(34, s): data, (34, s-1): dict(F=[], J=[], L=[])}
    external, result = reaction(data, ids)
    length = 1+int(external is not None)
    fields = patch_sets.encode(trial, alone, ids, s, [key]*length, pool).split()
    step = ["4", *map(str, key)]
    require(fields[-5*length:] == step*length, "expected patch IDs")
    fields = fields[:-5*length]+step+["0"]
    if external is not None:
        fields.extend(step+["1"]+external)
    raw = subprocess.check_output([exe], input=" ".join(fields)+"\n", text=True)
    lines = iter(raw.splitlines())
    for label in ["stock", "test"][:length]:
        row = list(map(float, next(lines).split()))
        require(len(row) == 32 and all(map(math.isfinite, row)), "instant receipt")
        end = [matrix.record(next(lines), j, trial, frame, label == "stock")
               for j, frame in enumerate(frames[1:])]
        result[label] = [peak.mm(row[0])]+[peak.mm(r["depth"]) for r in end]
        result[label+"_over"] = [r > .025 for r in [row[0], *[q["depth"] for q in end]]]
    require(next(lines, None) is None, "extra output")
    return dict(event=[event[k] for k in ("t", "s", "a", "b")], receipt=sha256(raw.encode()).hexdigest(),
                ids=trial.ids, turnover=bool(event["loaded"]), all=event["closing"] == 4, **result)


def summary(rows):
    observed = [r for r in rows if "test" in r]
    return dict(events=len(rows), solved=len(observed), max_stages=max(r["stages"] for r in rows),
                unresolved=[r["event"] for r in rows if "test" not in r],
                strict_end={label: sum(not r[label+"_over"][-1] for r in observed) for label in ("stock", "test")},
                worst_end_mm={label: max(r[label][-1] for r in observed) for label in ("stock", "test")},
                any_new_over=[r["event"] for r in observed if any(test and not stock for test, stock in
                                                                    zip(r["test_over"], r["stock_over"], strict=True))],
                worst_delta_mm=max(round(r["test"][-1]-r["stock"][-1], 6) for r in observed),
                increased=sum(r["test"][-1] > r["stock"][-1] for r in observed),
                positive_work=sum(r["test_work"] > 1e-9 for r in observed),
                max_polished={key: max(r["polished"][key] for r in observed)
                              for key in observed[0]["polished"]},
                worst_sample_mm=max(max(r["test"]) for r in observed))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--audit", type=Path, help="save the entire per-event table for review")
    args = parser.parse_args()
    full, events, _ = census.inputs(args.directory)
    directory = args.directory/"transfer"
    blocks = read(directory, full)
    rows = []
    for e in events:
        rows.append(transfer(e, blocks, (directory/"driver").resolve()))
    raw = json.dumps(rows, indent=2, allow_nan=False)+"\n"
    if args.audit:
        args.audit.write_text(raw)
    lost = [r for r in rows if r["turnover"]]
    four = [r for r in lost if r["all"]]
    report = dict(table_sha256=sha256(raw.encode()).hexdigest(), tap_sha256=TAPS,
                  all=summary(rows), turnover=summary(lost), full_turnover=summary(four),
                  without_prior_load=summary([r for r in rows if not r["turnover"]]),
                  other_turnover=summary([r for r in lost if not r["all"]]),
                  cases=[{k: r[k] for k in ("event", "ids", "turnover", "all", "stages", "stock", "test", "failure")
                          if k in r} for r in rows])
    print(json.dumps(report, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
