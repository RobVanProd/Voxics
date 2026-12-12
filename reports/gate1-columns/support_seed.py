#!/usr/bin/env python3
"""Try a gravity-balanced initial reaction on frozen, then-current stock rows."""
import argparse
import json
from pathlib import Path

import frozen_sweeps as fs
import static_support as support
from verify import require


def replay(data, upward, stationary=False):
    bodies = [fs.Body(m, data) for m in data["M"]]
    rows = [fs.Row(f, j, bodies) for f, j in zip(data["F"], data["J"], strict=True)]
    if stationary:
        for b in bodies[1:]:
            b.v0 = b.w0 = b.w = fs.ZERO
            b.v = (0., -fs.G*fs.H, 0.)
    for r, v in zip(rows, upward, strict=True):
        # The recorded normal acts on the lower body. The certificate
        # expresses the opposite sign: impulse applied to the upper body.
        j = tuple(-float(x) for x in v)
        r.lam = fs.dot(j, r.n)
        r.t = fs.sub(j, fs.mul(r.n, r.lam))
        require(r.lam >= 0 and fs.norm(r.t) <= support.MU*r.lam, "invalid seed")
        r.push(fs.add(fs.mul(r.n, r.lam), r.t))
    for _ in range(4):
        for r in rows:
            r.update(support.MU)
    if stationary:
        err = max(max(fs.norm(b.v), fs.norm(b.w)) for b in bodies[1:])
        require(err < 1e-12, "drift in stationary control")
        return err
    return fs.measure(bodies, rows, support.MU)


def summarize(records):
    use = [x for x in records if x["certified"]]
    summary = dict(count=len(records), seed=len(use), fallback=len(records)-len(use),
                   max_stationary_drift=max(x["drift"] for x in use))
    for key in ("stock", "cold", "gravity"):
        measures = [sample[key] for sample in records]
        stats = {name: sum(m[name] for m in measures)
                 for name in ("abs_residual", "N", "T", "D", "positive_D")}
        stats.update({name: max(m[name] for m in measures)
                      for name in ("max_velocity_error", "cone_error", "energy_error", "tip_speed")})
        stats["new_tip_failures"] = sum(r[key]["tip_speed"] >= .05 > r["stock"]["tip_speed"]
                                       for r in records)
        stats["tip_failures"] = sum(r[key]["tip_speed"] >= .05 for r in records)
        stats["end_tip_speed"] = measures[-1]["tip_speed"]
        summary[key] = stats
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    results = {}
    passed = True
    for name in ("stack", "five", "peer"):
        records = {}
        for key, data in support.capture(args.directory, name).items():
            _, _, _, stock = fs.replay_stock(data)
            warm = support.solve(data)
            use = support.verify(data, warm) is not None
            cold = replay(data, [fs.ZERO]*len(data["F"]))
            gravity = replay(data, warm) if use else stock
            drift = replay(data, warm, True) if use else None
            records[key] = dict(certified=use, drift=drift, stock=stock, cold=cold, gravity=gravity)
        for a, b in ((132, 133), (116, 136)):
            summary = summarize([v for k, v in records.items() if a <= k[0] <= b])
            stock, test = summary["stock"], summary["gravity"]
            ratio = .5 if (a == 132 and name == "stack") else 1.
            summary["accepted"] = (test["positive_D"] <= stock["positive_D"]+1e-9
                                   and test["abs_residual"] <= ratio*stock["abs_residual"]+1e-9
                                   and not test["new_tip_failures"])
            passed &= summary["accepted"]
            results[f"{name} {a}:{b}"] = summary
    print(json.dumps(dict(accepted=passed, results=results), indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
