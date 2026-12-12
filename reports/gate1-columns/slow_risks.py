#!/usr/bin/env python3
"""Post-hoc tip speed and geometry review, not an additional acceptance metric."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

from verify import require


def risks(pairs):
    def over(row):
        return max(row["tip_speed"], row["tip_spin"]) >= .05
    return dict(n=len(pairs), old=sum(over(a) for a, _ in pairs), new=sum(over(b) for _, b in pairs),
                new_excursions=sum(not over(a) and over(b) for a, b in pairs))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("table", type=Path)
    parser.add_argument("summary", type=Path)
    args = parser.parse_args()
    data = args.table.read_bytes()
    receipt = json.loads(args.summary.read_bytes())
    require(sha256(data).hexdigest() == receipt["table"], "table mismatch")
    rows = [(name, k, r["stock"], r["native"]) for name, t in json.loads(data).items() for k, r in t.items()]
    require(len(rows) == receipt["groups"]["all"]["n"], "count")
    answer = {}
    for group in ("3-6", "25-6", "all"):
        out = {}
        for period in ("all", "last"):
            pairs = [(a, b) for name, key, a, b in rows if (name == group or group == "all")
                     and (period == "all" or key.endswith(".3"))]
            out[period] = risks(pairs)
        answer[group] = out
    answer["peaks"] = {}
    for key in ("SAT_m", "floor_m", "ratio"):
        answer["peaks"][key] = {}
        for i, tag in enumerate(("stock", "native"), start=2):
            r = max(rows, key=lambda x: x[i]["pose"][key])
            answer["peaks"][key][tag] = [r[0], r[1], r[2]["pose"][key], r[3]["pose"][key]]
    print(json.dumps(answer, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
