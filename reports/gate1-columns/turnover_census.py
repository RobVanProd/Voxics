#!/usr/bin/env python3
"""Count possible local choices on the 360-tick unmodified reference."""
import argparse
from collections import Counter
from hashlib import sha256
import json
import math
from pathlib import Path

import verify
from verify import require

TRACE = "02860d78ee0eac62fac6dedb71b4956698465dabfa70e2361e8a7f94311907ea"
EVENTS = "e8ce639ef34c91635492601a5e694a70061c8eae66579955e9e5db4adeca8a1d"


def inputs(directory):
    full = (directory/"full.trace").read_bytes()
    evidence = (directory/"full.events").read_bytes()
    require(sha256(full).hexdigest() == TRACE and sha256(evidence).hexdigest() == EVENTS, "source receipts")
    world = verify.Trial(full.decode("ascii"))
    require(world.initial == 11370402964725632251 and world.steps == verify.references()
            and world.ids == list(range(1, 217)), "not the full stock replay")
    events, counts = [], {}
    for line in evidence.decode("ascii").splitlines():
        tag, tick, sub, *v = line.split(",")
        tick, sub = int(tick), int(sub)
        require(1 <= tick <= 360 and sub in range(4), "substep")
        if tag == "T":
            vals = list(map(int, v))
            require(len(vals) == 4 and vals[0] >= vals[1] >= vals[2] >= vals[3] >= 0, "cohorts")
            require((tick, sub) not in counts, "duplicated cohort")
            counts[tick, sub] = vals
            continue
        require(tag == "E", "record")
        a, b, closing = map(int, v[:3])
        low, high = map(float, v[3:5])
        prior, loaded = map(int, v[5:7])
        old = float(v[7])
        floor, rows, *members = map(int, v[8:])
        require(all(math.isfinite(x) for x in (old, low, high)) and high >= low and high > 0
                and 1 <= closing <= 4 and (closing == 4) == (low > 0), "imminence")
        require(0 <= loaded <= prior <= 8 and (old > 0) == bool(loaded)
                and set(members) >= {a, b} and a < b and rows >= floor+4, "mapped component")
        events.append(dict(t=tick, s=sub, a=a, b=b, closing=closing, low=low, high=high,
                           prior=prior, loaded=loaded, load=old, floor=floor, rows=rows, members=members))
    require(list(counts) == [(t, s) for t in range(1, 361) for s in range(4)], "missing substep")
    identifiers = [(e["t"], e["s"], e["a"], e["b"]) for e in events]
    require(sorted(set(identifiers)) == identifiers, "order or duplicate")
    totals = dict(zip(("dynamic", "positive4", "base_margin", "cold"), map(sum, zip(*counts.values()))))
    require(totals["cold"] >= len(events), "cohort inclusion")
    return world, events, totals


def summary(group):
    return dict(events=len(group), closing=sorted(Counter(e["closing"] for e in group).items()),
                bodies=sorted(Counter(len(e["members"]) for e in group).items()),
                rows=sorted(Counter(e["rows"] for e in group).items()),
                max_per_tick=max(Counter(e["t"] for e in group).values(), default=0),
                max_per_substep=max(Counter((e["t"], e["s"]) for e in group).values(), default=0))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    world, events, totals = inputs(args.directory)
    loaded = [e for e in events if e["loaded"]]
    all_closing = [e for e in events if e["closing"] == 4]
    lost_all = [e for e in loaded if e["closing"] == 4]
    require(any(e["t"] == 34 and e["s"] == 2 and e["a"] == 137 and e["b"] == 173
                for e in lost_all), "missing target")
    report = dict(trace_sha256=TRACE, events_sha256=EVENTS, reproduced=len(world.steps),
                  totals=totals, any_closure=summary(events), all_closure=summary(all_closing),
                  prior_nonempty=summary([e for e in events if e["prior"]]),
                  turnover=summary(loaded), turnover_all_closing=summary(lost_all), turnover_cases=loaded)
    print(json.dumps(report, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
