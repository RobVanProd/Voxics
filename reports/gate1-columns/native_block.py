#!/usr/bin/env python3
"""Compare a native preconditioner with the independent 73-input archive."""
import argparse
from collections import Counter
from hashlib import sha256
import json
import math
from pathlib import Path
from statistics import median
import subprocess

import numpy as np

import frozen_sweeps as fs
import impact_block as joint
import transfer_blocks as transfer
import turnover_census as census
from verify import require

STATUS = ("accepted", "capacity", "invalid", "exhausted", "residual")
ARCHIVE = "a99b1f7b9ad0286e9c58b3e4b32541c41c8aecc1b9a4f1279568707f64786db6"


def pack(data, take):
    # First item is always the plane. Never give the C++ solver a solved
    # impulse, V, integration, geometry beyond the current discovery, or SAT.
    bodies, rows = transfer.original(data)
    values = [len(bodies), len(take), .7]
    for b in bodies:
        values.extend((b.im, *b.inverse, *b.v, *b.w))
    for k in take:
        r = rows[k]
        values.extend((*data["F"][k][:2], *r.ra, *r.rb, *r.n, r.target, r.lam, *r.t))
    return " ".join(map(str, values))


def invoke(exe, records, repeat):
    body = "\n".join(pack(d, ids) for _, d, ids in records)+"\n"
    command = f"{repeat} {len(records)}\n"+body
    proc = subprocess.run([exe], input=command, text=True, capture_output=True)
    require(proc.returncode == 0, "native block solver: "+proc.stderr[-320:])
    times = [list(map(float, r.split())) for r in proc.stderr.splitlines()]
    require(len(times) == len(records) and all(len(r) == repeat and min(r) >= 0 for r in times), "timings")
    return proc.stdout, times, sha256(body.encode()).hexdigest()


def parse(line, data, take, full):
    code, stages, steps, retries, *tail = line.split()
    status = STATUS[int(code)]
    code, stages, steps, retries = map(int, (code, stages, steps, retries))
    require(0 <= stages <= 48 and 0 <= steps <= 16*stages and 0 <= retries <= stages, "limits")
    values = list(map(float, tail))
    require(all(map(math.isfinite, values)), "nonfinite output")
    report = dict(status=status, stages=stages, steps=steps, retries=retries)
    if status != "accepted":
        require(len(values) == 5, "rejected reaction has output")
        return report, None
    require(len(values) == 5+4*len(take), "native impulses")
    bodies, rows = transfer.original(data)
    active = [rows[k] for k in take]
    other = [r for k, r in enumerate(rows) if k not in take]
    transfer.ordinary(other)
    for r, row in zip(active, np.array(values[5:]).reshape(-1, 4), strict=True):
        r.lam, *t = map(float, row)
        r.t = tuple(t)
        r.push(fs.add(fs.mul(r.n, r.lam), r.t))
    result = joint.residual(active, .7)
    joint.validate(result)
    report["residual"] = result
    for _ in range(4):
        for r in active:
            joint.disk_update(r, .7)
    result = joint.residual(active, .7)
    joint.validate(result)
    report["polished"] = result
    v = np.array([b.v+b.w for b in bodies[1:]])
    ref = np.array(full[-v.size:], dtype=float).reshape(v.shape)
    report["max_velocity_error"] = float(abs(v-ref).max())
    report["velocity_work"] = fs.measure(bodies, rows, .7)["D"]
    require(report["max_velocity_error"] < 1e-8 and report["velocity_work"] <= 1e-9, "independent response")
    payload = []
    for f, r in zip(data["F"], rows, strict=True):
        payload.extend((*f[:3], r.lam, *r.t))
    for b in bodies[1:]:
        payload.extend(b.v+b.w)
    return report, list(map(str, payload))


def quant(times):
    def span(values):
        ordered = sorted(values)
        return dict(n=len(ordered), median=median(ordered), p99=ordered[math.ceil(.99*len(ordered))-1],
                    maximum=max(ordered))
    return dict(first=span([t[0] for t in times]), warm=span([x for t in times for x in t[1:]]))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("executable", type=Path)
    p.add_argument("--audit", type=Path)
    p.add_argument("--timings", type=Path)
    p.add_argument("--repeat", type=int, default=1)
    p.add_argument("--checked", type=Path, help="independent build: require identical numerical outputs")
    args = p.parse_args()
    require(not args.timings or args.repeat > 1, "need warm measurements")
    full, events, _ = census.inputs(args.directory)
    d = args.directory/"transfer"
    blocks = transfer.read(d, full)
    archive = (d/"table.json").read_bytes()
    require(sha256(archive).hexdigest() == ARCHIVE, "frozen Python projections")
    python_rows = json.loads(archive)
    records = []
    for event in events:
        _, pair, frames = transfer.interval(event, blocks)
        comp = joint.component(frames[0], pair)[1]
        records.append((pair, frames[0], comp))
    text, durations, receipt = invoke(args.executable.resolve(), records, args.repeat)
    if args.checked:
        require(invoke(args.checked.resolve(), records, 1)[0] == text, "instrumented build mismatch")
    rows, timing = [], []
    for e, (pair, data, comp), line, times, control in zip(
            events, records, text.splitlines(), durations, python_rows, strict=True):
        reference, info = transfer.compare(data, pair)
        require(reference is not None and "failure" not in info, "Python control solver")
        r, external = parse(line, data, comp, reference)
        if external is not None:
            def reaction(frozen, ids):
                require(frozen == data and ids == pair, "native projection input")
                return external, {}
            observed = transfer.transfer(e, blocks, (d/"driver").resolve(), reaction=reaction)
            require(observed["event"] == control["event"] and observed["stock"] == control["stock"],
                    "native/stock ordering")
            require(not any(observed["test_over"]), "new native projection breach")
            r.update(projected_mm=observed["test"], projection_sha256=observed["receipt"],
                     projection_delta_mm=round(max(abs(x-y) for x, y in zip(
                         observed["test"], control["test"], strict=True)), 6))
        hot = bool(e["loaded"] and e["closing"] == 4)
        require(not hot or r["status"] == "accepted", "full turnover not certified")
        r.update(id=[e[k] for k in ("t", "s", "a", "b")], rows=len(comp), full_turnover=hot)
        rows.append(r)
        timing.append(dict(id=r["id"], rows=len(comp), us=times))
    accepted = [r for r in rows if r["status"] == "accepted"]
    raw = json.dumps(rows, indent=2, allow_nan=False)+"\n"
    if args.audit:
        args.audit.write_text(raw)
    if args.timings:
        held = [t["us"] for t, r in zip(timing, rows) if r["full_turnover"]]
        args.timings.write_text(json.dumps(dict(unit="microseconds", full_turnover=quant(held), samples=timing),
                                           indent=2, allow_nan=False)+"\n")
    report = dict(control_table=ARCHIVE, native_input=receipt, native_output=sha256(text.encode()).hexdigest(),
                  per_case_sha256=sha256(raw.encode()).hexdigest(), count=Counter(r["status"] for r in rows),
                  max_projection_delta_mm=max(r["projection_delta_mm"] for r in accepted),
                  max_projection_mm=max(max(r["projected_mm"]) for r in accepted),
                  max_velocity_error=max(r["max_velocity_error"] for r in accepted),
                  max_stages=max(r["stages"] for r in rows), max_linearizations=max(r["steps"] for r in rows),
                  max_retries=max(r["retries"] for r in rows), worst_velocity_work=max(r["velocity_work"] for r in accepted),
                  max_errors={label: {k: max(r[label][k] for r in accepted) for k in accepted[0][label]}
                              for label in ("residual", "polished")},
                  turnover=[r for r in rows if r["full_turnover"]],
                  rejected=[r for r in rows if r["status"] != "accepted"])
    print(json.dumps(report, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
