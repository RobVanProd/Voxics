#!/usr/bin/env python3
"""PRP-02 live reduced controls. Not a 216-body or timing qualification."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import subprocess

import verify
from verify import require

TAGS = ("impact_trials impact_accepts load_trials load_accepts capacity invalid exhausted residual "
        "seeded_rows seeded_matches linearizations impact_stages load_lines parallel_batches dispatch_peak_bytes").split()
STOCK = {
    "stack": "a16316741782761a14651bb694ee69a5253ba659fe7573055caa9083aff6b833",
    "five": "400bacf74ea1f503a768f3eb28880292eb7a606373206e92870f5b0ca1b14dd9",
    "peer": "3c28eebe5b04f760f4ecbe0612da50a1ef97443f652710b6c76de33722b0679e",
    "base": "ea15d77b326957818636d74becb4e04dfc6c7c38550d01bfda0562edc6cfa728",
    "peak": "a2ac2b06950a076e6408dae21ad05af98f273f0c98f075d29bb9d962fd369fd7",
    "solo": "4572222084c45ef313cee3c04b89c7c14b03ba4dd1554c10dba941aed87da0df",
}


def parse(raw):
    events, physical = {}, []
    for line in raw.decode("ascii").splitlines(keepends=True):
        if not line.startswith("R,"):
            physical.append(line)
            continue
        _, t, *v = line.split(",")
        d = dict(zip(TAGS, map(int, v), strict=True))
        require(min(d.values()) >= 0 and int(t) not in events, "duplicate or negative")
        require(d["impact_trials"]+d["load_trials"] ==
                sum(d[k] for k in ("impact_accepts", "load_accepts", "capacity", "invalid", "exhausted", "residual")),
                "fallback count")
        events[int(t)] = d
    body = "".join(physical)
    trial = verify.Trial(body)
    require(events.keys() == trial.steps.keys(), "missing block counts")
    for t, d in events.items():
        require(d["seeded_matches"] <= min(d["seeded_rows"], trial.steps[t].warm_hits) and
                d["seeded_rows"] <= trial.steps[t].total_contact_rows, "row provenance")
    return trial, events, body


def summary(trial):
    t = max(trial.steps, key=lambda k: trial.steps[k].oracle_max_overlap_m)
    first = next((k for k, step in trial.steps.items() if step.sleeping == len(trial.ids)), None)
    persistent = max((k for k, step in trial.steps.items() if step.sleeping != len(trial.ids)), default=0)+1
    trial_end = max(trial.steps)
    return dict(frames=trial_end, first_sleep=first, persistent_sleep=persistent if persistent <= trial_end else None,
                final_sleep=trial.steps[trial_end].sleeping, SAT_m=trial.steps[t].oracle_max_overlap_m, peak_tick=t,
                SAT_34_m=trial.steps[34].oracle_max_overlap_m)


def compare(stock, raw, many, name):
    require(sha256(stock).hexdigest() == STOCK[name], "stock "+name)
    base = verify.Trial(stock.decode("ascii"))
    if name in verify.PROJECTIONS:
        projected = base.projection(base.ids, len(base.steps))
        digest = sha256("".join(projected[0]+projected[1]).encode("ascii")).hexdigest()
        require(digest == verify.PROJECTIONS[name], "archived stock projection")
    a, stats, body = parse(raw)
    _, alternate, body4 = parse(many)
    require(body == body4 and all(stats[k][j] == alternate[k][j] for k in stats for j in TAGS[:-2]),
            "physical state or solve-work mismatch")
    require(base.initial != a.initial and base.ids == a.ids and base.steps.keys() == a.steps.keys(),
            "configuration or shape mismatch")
    totals = Counter()
    for row in stats.values():
        totals.update({k: row[k] for k in TAGS[:-2]})
    first = next((t for t, row in stats.items() if row["seeded_rows"]), None)
    before = first-1 if first else len(a.steps)
    require(a.projection(a.ids, before) == base.projection(base.ids, before), "drift before first acceptance")
    if name in ("base", "solo"):
        require(not first and all(base.steps[k][1:] == a.steps[k][1:] for k in base.steps), "negative control")
    return dict(stock=summary(base), candidate=summary(a), totals=totals, first_accept=first,
                stock_trace=STOCK[name], single=sha256(raw).hexdigest(), four=sha256(many).hexdigest(),
                physical=sha256(body.encode()).hexdigest())


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("--run", type=Path, help="write traces to a new directory before checking")
    p.add_argument("--horizon", action="store_true")
    args = p.parse_args()
    if args.run:
        args.directory.mkdir(parents=True)
    reports = {}
    for name in STOCK:
        def capture(key):
            path = args.directory/(name+"-"+key+".trace")
            if args.run:
                choice = "--research-load-horizon" if args.horizon else "--research-contact-blocks"
                flags = ["1"] if key == "stock" else [key, choice]
                path.write_bytes(subprocess.check_output([args.run, name, *flags]))
            return path.read_bytes()
        reports[name] = compare(capture("stock"), capture("1"), capture("4"), name)
    issues = []
    for name, data in reports.items():
        r = data["candidate"]
        if r["SAT_m"] > .025:
            issues.append(name+" overlap")
        if r["frames"] == 360 and not 0 < (r["persistent_sleep"] or 361) <= 300:
            issues.append(name+" sleep")
        if data["totals"]["invalid"]:
            issues.append(name+" invalid inputs")
    print(json.dumps(dict(scope="reduced controls, not qualification", failed=issues, cases=reports),
                     indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
