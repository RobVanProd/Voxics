#!/usr/bin/env python3
"""R3A: detached test of velocity vs whole-step work on stock supports."""
import argparse
from collections import Counter, defaultdict
from hashlib import sha256
import json
import math
from pathlib import Path
import subprocess

import frozen_sweeps as fs
import native_block as native
import static_support as static
import transfer_blocks as transfer
from verify import require

FILES = {
    "stack": (25, 6, "de134c11a99778e66dac508b3d8fae2fde44d45df3226c57e2b349414c58de92"),
    "five": (25, 5, "6c31e7e3a3fee84378b3b10a53ed042c380b63017c26a289d344e45863d0f4cb"),
    "peer": (3, 6, "2c9a0145d8c4dba2127eea73933b62057107d18e5175a2a26f4633a7872e387a"),
}
POSE = "start_m after_integration_m floor_m floor_count lift_J correction_spin_J remap_J surface_m ratio SAT_m"


def read(directory, name):
    raw = (directory/(name+"-rest.taps")).read_bytes()
    root, n, digest = FILES[name]
    half = len(raw)//2
    require(sha256(raw).hexdigest() == digest and raw[:half] == raw[half:], "raw and reset")
    require((directory/(name+"-rest.trace")).read_bytes() == (directory/(name+"-4.trace")).read_bytes(),
            "stock tick hashes")
    d = defaultdict(lambda: defaultdict(list))
    for line in raw[:half].decode("ascii").splitlines():
        tag, t, s, *fields = line.split(",")
        require(tag != "X", "stock island scaling")
        if tag not in "BGVIPQKFMLJYW":
            continue
        i = 3 if tag == "F" else 0
        row = tuple(map(int, fields[:i]))+tuple(map(float, fields[i:]))
        require(all(map(math.isfinite, row)), "nonfinite")
        d[int(t), int(s)][tag].append(row)
    require(list(d) == [(t, s) for t in range(34, 137) for s in range(4)], "coverage")
    for key, block in static.capture(directory, name).items():
        require(all(d[key][k] == v for k, v in block.items()), "prior stock controls")
    for key, block in d.items():
        require(len(block["B"]) == len(block["Q"]) == n and block["K"] == [(1/240, .7, 4.)], "body count")
        require(len(block["F"]) == len(block["J"]) == len(block["L"]), "complete contacts")
        if key != (136, 3):
            t, s = key
            require(block["Q"] == d[t+(s+1)//4, (s+1)%4]["B"], "continuity")
    return d


def incoming(d):
    n = len(d["B"])
    speeds = [fs.norm(b[5:8]) for b in d["B"]]
    spins = [fs.norm(b[8:11]) for b in d["B"]]
    exact = len(d["J"]) == n*4 and all(
        j[:2] == (i//4, i//4+1) and j[2] <= 0 and j[16] == 0 for i, j in enumerate(d["J"]))
    floor = max([-j[2] for j in d["J"] if j[0] == 0]+[0.])
    worst = max([-j[2] for j in d["J"]]+[0.])
    return dict(speed=max(speeds), spin=max(spins), over=max(max(speeds), max(spins)) >= .05,
                complete=exact, floor_m=floor, depth_m=worst, floor_slop=floor <= .0015,
                all_slop=worst <= .0015, rows=len(d["J"]))


def pose_input(d, trials):
    values = [len(d["J"]), len(trials)]
    for i, r in enumerate(d["Y"]):
        values.extend((d["G"][i][1], r[1], r[3]))
        for tag in "GVIPQ":
            f = d[tag][i]
            values.extend(f[2:11]+f[14:])
    for f, j, a in zip(d["F"], d["J"], d["L"], strict=True):
        require(f[:2] == j[:2] == a[:2], "anchor")
        values.extend((*f[:2], a[2], *f[3:6], *a[3:]))
    for v in trials:
        require(len(v) == 6*len(d["G"]), "body response")
        values.extend(v)
    return " ".join(map(str, values))


def pose_output(line, velocity):
    p = dict(zip(POSE.split(), map(float, line.split()), strict=True))
    require(all(map(math.isfinite, p.values())), "pose")
    p["whole_J"] = velocity+p["remap_J"]+p["lift_J"]+p["correction_spin_J"]
    p["D"] = velocity
    return p


def analyze(directory, name, exe, pose, checked, repeats):
    root, n, _ = FILES[name]
    blocks = read(directory, name)
    records = [(key, d, list(range(len(d["J"])))) for key, d in blocks.items() if key[0] >= 116]
    text, times, receipt = native.invoke(exe, records, repeats)
    if checked:
        require(native.invoke(checked, records, 1)[0] == text, "sanitizer")
    work = [f"{root} {n} {len(records)}"]
    table = {}
    for (key, d, ids), line in zip(records, text.splitlines(), strict=True):
        require(incoming(d)["complete"], "unexpected support graph")
        reference, info = transfer.compare(d, (1, 2))
        require(reference is not None, "Python reference not certified: "+str(key))
        r, vi = native.parse(line, d, ids, reference)
        r["static_gravity"] = static.verify(d, static.solve(d, False), False) is not None
        r["static_incoming"] = static.verify(d, static.solve(d, True), True) is not None
        trials = [[v for b in d["V"] for v in b[5:11]]]
        r["stock_D"] = info["stock_work"]
        if vi is not None:
            trials.append(list(map(float, vi[-6*n:])))
        work.append(pose_input(d, trials))
        r["incoming"] = incoming(d)
        for mode, values in zip(("stock", "test"), trials):
            r[mode+"_speed"] = max(fs.norm(values[i:i+3]) for i in range(0, len(values), 6))
            r[mode+"_spin"] = max(fs.norm(values[i:i+3]) for i in range(3, len(values), 6))
            r[mode+"_over"] = max(r[mode+"_speed"], r[mode+"_spin"]) >= .05
        table[key] = r
    p = subprocess.run([pose], input="\n".join(work)+"\n", text=True, capture_output=True)
    require(p.returncode == 0, "pose audit: "+p.stderr[-300:])
    lines = iter(p.stdout.splitlines())
    for key, r in table.items():
        r["stock"] = pose_output(next(lines), r["stock_D"])
        require(abs(r["stock"]["start_m"]-r["incoming"]["floor_m"]) < 1e-12, "ground depth")
        if r["status"] == "accepted":
            r["test"] = pose_output(next(lines), r["velocity_work"])
            require(r["test"]["start_m"] == r["stock"]["start_m"], "same pose")
    require(next(lines, None) is None, "extra poses")
    prefix = {k: incoming(d) for k, d in blocks.items() if k[0] < 116}
    masks = {
        "complete": lambda x: x["complete"],
        "within_floor_slop": lambda x: x["complete"] and x["floor_slop"],
        "within_all_slop": lambda x: x["complete"] and x["all_slop"],
        "quiet": lambda x: x["complete"] and not x["over"],
        "quiet_floor": lambda x: x["complete"] and not x["over"] and x["floor_slop"],
        "quiet_all": lambda x: x["complete"] and not x["over"] and x["all_slop"],
    }
    counts = {}
    for label, test in masks.items():
        yes = ["%d.%d"%k for k, x in prefix.items() if test(x)]
        counts[label] = dict(count=len(yes), first=yes[0] if yes else None, last=yes[-1] if yes else None)
    summary = dict(inputs=receipt, responses=sha256(text.encode()).hexdigest(), poses=sha256(p.stdout.encode()).hexdigest(),
                   prefix=counts, full=summarize(list(table.values())),
                   short=summarize([r for k, r in table.items() if k[0] in (132, 133)]))
    return {"%d.%d"%k: r for k, r in table.items()}, summary, times


def summarize(rows):
    same = [r for r in rows if r["status"] == "accepted"]
    result = dict(count=Counter(r["status"] for r in rows),
                  gravity=sum(r["static_gravity"] for r in rows), incoming=sum(r["static_incoming"] for r in rows),
                  max_stages=max(r["stages"] for r in rows), max_steps=max(r["steps"] for r in rows),
                  max_error=max((r["max_velocity_error"] for r in same), default=None))
    if not same:
        return result
    for mode in ("stock", "test"):
        phased = [r[mode] for r in same]
        result[mode] = {k: sum(p[k] for p in phased) for k in "D whole_J lift_J correction_spin_J remap_J".split()}
        result[mode].update({"max_"+k: max(p[k] for p in phased) for k in "floor_m SAT_m ratio".split()})
        result[mode].update(over=sum(r[mode+"_over"] for r in same),
                            positive_D=sum(p["D"] > 1e-9 for p in phased),
                            positive_sum_J=sum(max(p["whole_J"], 0) for p in phased),
                            positive=sum(p["whole_J"] > 1e-9 for p in phased))
    result.update(new_over=sum(r["test_over"] and not r["stock_over"] for r in same),
                  new_lift=sum(r["test"]["lift_J"] > r["stock"]["lift_J"]+1e-9 for r in same),
                  new_positive=sum(r["test"]["whole_J"] > 1e-9 >= r["stock"]["whole_J"] for r in same),
                  stopped=sum(max(r["test_speed"], r["test_spin"]) < 1e-8 for r in same))
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("executable", type=Path)
    p.add_argument("pose", type=Path)
    p.add_argument("--checked", type=Path)
    p.add_argument("--audit", type=Path)
    p.add_argument("--timings", type=Path)
    p.add_argument("--repeat", type=int, default=1)
    args = p.parse_args()
    require(not args.timings or args.repeat > 1, "need warm repeats")
    table, summary, times = {}, {}, {}
    for name in FILES:
        table[name], summary[name], timing = analyze(args.directory, name, args.executable, args.pose,
                                                     args.checked, args.repeat)
        if args.timings:
            times[name] = native.quant(timing)
    raw = json.dumps(table, indent=2, allow_nan=False)+"\n"
    if args.audit:
        args.audit.write_text(raw)
    if args.timings:
        args.timings.write_text(json.dumps(times, indent=2, allow_nan=False)+"\n")
    print(json.dumps(dict(table_sha256=sha256(raw.encode()).hexdigest(), cases=summary),
                     indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
