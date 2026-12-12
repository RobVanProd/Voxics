#!/usr/bin/env python3
"""Cross-check bounded world-space support seeds against local coordinates."""
import argparse
from collections import Counter
from hashlib import sha256
import json
import math
from pathlib import Path
from statistics import mean
import subprocess

import numpy as np

import coarse_load as coarse
import frozen_sweeps as fs
import moment_seed as moment
import native_block as native
import primal_seed as primal
import support_rest as rest
import transfer_blocks as transfer
from verify import require

MODES = ("stock", "native")


def pack(d):
    bodies, rows = transfer.original(d)
    data = [len(bodies), len(rows), coarse.MU]
    for b in bodies:
        data.extend((b.im, getattr(b, "mass", 0.), *b.I, *b.inverse, *b.v, *b.w))
    for r, f in zip(rows, d["F"], strict=True):
        data.extend((*f[:2], *r.ra, *r.rb, *r.n, r.target, r.lam, *r.t))
    return " ".join(map(str, data))


def invoke(exe, raw, repeat):
    proc = subprocess.run([exe], input=f"{repeat} {raw.count(chr(10))}\n"+raw, text=True, capture_output=True)
    require(proc.returncode == 0, "native support: "+proc.stderr[-320:])
    times = [list(map(float, r.split())) for r in proc.stderr.splitlines()]
    require(len(times) == raw.count("\n") and all(len(r) == repeat and min(r) >= 0 for r in times), "timings")
    return proc.stdout, times


def admission(d):
    require(rest.incoming(d)["complete"], "not a closed chain")
    bodies, rows = transfer.original(d)
    groups = [rows[i:i+4] for i in range(0, len(rows), 4)]
    if any(not any(r.lam > 0 for r in group) for group in groups):
        return "load"
    for b in bodies[1:]:
        e = fs.dot(b.v0, b.v0)+fs.dot(b.w0, fs.mat(b.I, b.w0))/b.mass
        if e > 2*fs.G*.0015:
            return "fast"
    return "yes"


def assess(d, reply):
    status, steps, trials, defect, *extra = reply.split()
    code, steps, trials, defect = int(status), int(steps), int(trials), float(defect)
    admitted = admission(d)
    require((code == -1) == (admitted != "yes"), "different admission")
    require(-1 <= code < len(native.STATUS) and 0 <= steps <= 16 and steps <= trials <= 13*steps and
            math.isfinite(defect) and len(extra) == (4*len(d["F"]) if code == 0 else 0), "work bounds")
    stat = dict(status=admitted if code == -1 else native.STATUS[code], steps=steps, trials=trials, defect=defect)
    bodies, rows = transfer.original(d)
    v, score = coarse.finalize(bodies, rows, "stock")
    answer = {"stock": dict(v=v, **score)}
    bodies, rows = transfer.original(d)
    if code != -1:
        problem = moment.system(d)
        state = primal.system(d, problem)
        sigma = 1/(len(bodies)-1)**4
        _, ref, reference = primal.solve(state, sigma)
        stat["python_status"] = reference["status"]
        if code == 0:
            require(defect < 1e-9, "stationarity")
            values = list(map(float, extra))
            reaction = []
            for i, r in enumerate(rows):
                r.lam, *t = values[4*i:4*i+4]
                r.t = tuple(t)
                require(r.lam >= 0 and fs.norm(r.t) <= coarse.MU*r.lam+1e-9 and abs(fs.dot(r.t, r.n)) < 1e-9,
                        "bad impulse")
                reaction.extend((r.lam, fs.dot(r.t, r.t1), fs.dot(r.t, r.t2)))
            z = np.array(reaction)
            if ref is not None:
                stat["reference_error"] = float(np.max(abs(z-ref)))
                require(stat["reference_error"] < 1e-6, "seed difference")
            mass, jac, free, x, rho = state
            motion = free+np.linalg.solve(mass, jac.T@z)
            y = x-rho/sigma*(jac@motion)
            stat["reconstructed_error"] = float(np.max(abs(z-primal.cone(y, coarse.MU)[0])))
            require(stat["reconstructed_error"] < 1e-5, "reconstructed impulse")
    v, score = coarse.finalize(bodies, rows, "native")
    answer["native"] = dict(v=v, **score)
    if code != 0:
        require(answer["stock"] == answer["native"], "not exact fallback")
    return stat, answer


def run(cases, root, size, args, times):
    body = "".join(pack(d)+"\n" for d in cases.values())
    text, duration = invoke(args.exe, body, args.repeats)
    if args.sanitized:
        require(invoke(args.sanitized, body, 1)[0] == text, "Release and sanitizer")
    packets = [f"{root} {size} {len(cases)}"]
    table = {}
    for (k, d), line, t in zip(cases.items(), text.splitlines(), duration, strict=True):
        stat, answer = assess(d, line)
        table[k] = dict(stat=stat, **answer)
        times.setdefault(stat["status"], []).append(t)
        packets.append(rest.pose_input(d, [answer[label]["v"] for label in MODES]))
    p = subprocess.run([args.pose], input="\n".join(packets)+"\n", capture_output=True, text=True)
    require(p.returncode == 0, "pose driver: "+p.stderr[-200:])
    lines = iter(p.stdout.splitlines())
    for r in table.values():
        for label in MODES:
            x = r[label]
            x["pose"] = rest.pose_output(next(lines), x["D"])
            del x["v"]
        if r["stat"]["status"] != "accepted":
            require(r["stock"] == r["native"], "pose fallback")
    require(next(lines, None) is None, "extra poses")
    receipt = dict(input=sha256(body.encode()).hexdigest(), output=sha256(text.encode()).hexdigest(),
                   pose=sha256(p.stdout.encode()).hexdigest())
    return table, receipt


def breaches(rows, mode):
    count = Counter()
    checks = {"SAT": ("SAT_m", .025), "floor": ("floor_m", .025), "margin": ("ratio", 1.)}
    for r in rows:
        current, old = r[mode]["pose"], r["stock"]["pose"]
        for k, (field, bound) in checks.items():
            if current[field] > bound:
                count[k] += 1
                if not old[field] > bound:
                    count["new_"+k] += 1
        if r[mode]["tip_speed"] >= .05 > r["stock"]["tip_speed"]:
            count["new_speed"] += 1
        if r[mode]["tip_spin"] >= .05 > r["stock"]["tip_spin"]:
            count["new_spin"] += 1
    return dict(count)


def describe(rows):
    stats = [r["stat"] for r in rows]
    work = [r for r in stats if r["status"] == "accepted"]
    summary = dict(count=Counter(r["status"] for r in stats), n=len(stats),
                   python=Counter(r["python_status"] for r in stats if "python_status" in r),
                   compared=sum("reference_error" in r for r in work),
                   steps=mean(r["steps"] for r in work) if work else None,
                   peak_steps=max((r["steps"] for r in stats), default=None),
                   peak_trials=max((r["trials"] for r in stats), default=None))
    for k in ("defect", "reference_error", "reconstructed_error"):
        summary["max_"+k] = max((r[k] for r in work if k in r), default=None)
    if not rows:
        return summary
    window = coarse.window({(i, 0): r for i, r in enumerate(rows)}, 0, len(rows), MODES)
    for label in MODES:
        summary[label] = dict(**window[label], violations=breaches(rows, label))
    base, test = summary["stock"], summary["native"]
    summary["fail"] = [k for k in ("new_margin", "new_SAT", "new_floor") if test["violations"].get(k)]
    if test["positive_D"] > base["positive_D"]+1e-9:
        summary["fail"].append("positive_D")
    if test["A"] > .75*base["A"]:
        summary["fail"].append("A")
    return summary


def parser():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("exe", type=Path)
    p.add_argument("pose", type=Path)
    p.add_argument("--sanitized", type=Path)
    p.add_argument("--repeats", type=int, default=1)
    p.add_argument("--times", type=Path)
    p.add_argument("--audit", type=Path)
    return p


def output(summary, details, times, args):
    raw = json.dumps(details, separators=(",", ":"), allow_nan=False)+"\n"
    if args.audit:
        args.audit.write_text(raw)
    if args.times:
        args.times.write_text(json.dumps(times, allow_nan=False)+"\n")
    print(json.dumps(dict(table=sha256(raw.encode()).hexdigest(), **summary), indent=2, allow_nan=False))


def main():
    args = parser().parse_args()
    primal.controls()
    summary, details, times = {}, {}, {}
    for name, (root, n, _) in rest.FILES.items():
        cases = {k: d for k, d in rest.read(args.directory, name).items() if rest.incoming(d)["complete"]}
        table, receipt = run(cases, root, n, args, times)
        details[name] = {"%d.%d"%k: r for k, r in table.items()}
        summary[name] = dict(receipt=receipt, all=describe(list(table.values())),
                             eligible=describe([r for r in table.values() if "python_status" in r["stat"]]),
                             original=describe([r for k, r in table.items() if k[0] >= 116]),
                             problem=describe([r for k, r in table.items() if 132 <= k[0] <= 133]))
    output(summary, details, times, args)


if __name__ == "__main__":
    main()
