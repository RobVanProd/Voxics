#!/usr/bin/env python3
"""Every eligible support in a fresh 216-chunk stock run, projected separately."""
from collections import defaultdict
from contextlib import ExitStack
from hashlib import file_digest
import math
from pathlib import Path
import sys
import tempfile

import frozen_sweeps as fs
import slow_native as native
import slow_probe
import turnover_census as census
from verify import require

SOURCE = {"slow.trace": census.TRACE,
          "slow.mask": "b5b20b5a93d50264e8e418817e77554438d6d4a6c9c69391a95921939879fc0e",
          "slow.taps": "6dba405d06ad316bad32b6b4666d5f030f4ac6fc7bcdb4ea830612fcc85807a0"}


def split(directory, scratch):
    # Stream by substep, staging only the original rows of one shape set
    # per file. This avoids expanding hundreds of MB to GB of Python tuples.
    for name, digest in SOURCE.items():
        with (directory/name).open("rb") as src:
            require(file_digest(src, "sha256").hexdigest() == digest, name)
    plan = defaultdict(list)
    inputs = defaultdict(list)
    for t, s, ids in slow_probe.schedule(directory):
        plan[t, s].append(ids)
        inputs[ids].append((t, s))
    with ExitStack() as stack:
        outputs = {ids: stack.enter_context((scratch/label(ids)).open("w")) for ids in inputs}
        current, seen = None, []
        with (directory/"slow.taps").open() as src:
            for line in src:
                tag, t, s, fields = line.split(",", 3)
                key = int(t), int(s)
                if key != current:
                    seen.append(key)
                    current = key
                    lookup = {i: ids for ids in plan[key] for i in ids}
                require(tag in "BGVIPQKFMLJYW", "scaling or unknown tap")
                if tag == "W":
                    continue
                if tag == "K" or (tag == "M" and fields.startswith("0,")):
                    for ids in plan[key]:
                        outputs[ids].write(line)
                    continue
                a, b, _ = fields.split(",", 2)
                ids = lookup[int(b if tag in "FLJ" else a)]
                outputs[ids].write(line)
    require(seen == list(plan), "probe timeline")
    return inputs


def label(ids):
    return f"{ids[0]}-{len(ids)}"


def parse(scratch, ids, keys):
    remap = {b: i for i, b in enumerate((0, *ids))}
    result = {k: defaultdict(list) for k in keys}
    with (scratch/label(ids)).open() as src:
        for line in src:
            tag, t, s, *values = line.split(",")
            fields = 2 if tag in "FLJ" else 0 if tag == "K" else 1
            transformed = tuple(remap[int(i)] for i in values[:fields])
            first = 3 if tag == "F" else fields
            r = transformed+tuple(map(int, values[fields:first]))+tuple(map(float, values[first:]))
            require(all(map(math.isfinite, r)), "finite")
            result[int(t), int(s)][tag].append(r)
    for d in result.values():
        require(d["K"] == [(fs.H, .7, 4.)] and len(d["M"]) == len(ids)+1, "configuration")
        require(all(len(d[k]) == len(ids) for k in "BGVIPQY") and
                all(len(d[k]) == 4*len(ids) for k in "FJL"), "tap counts")
        require(native.admission(d) == "yes", "mask mispredicted admission")
    return result


def main():
    args = native.parser().parse_args()
    times, details, reports = {}, {}, {}
    groups = {"prior": [], "withheld": [], "all": []}
    with tempfile.TemporaryDirectory(dir=args.directory) as tmp:
        scratch = Path(tmp)
        plan = split(args.directory, scratch)
        for ids in sorted(plan):
            cases = parse(scratch, ids, plan[ids])
            table, receipt = native.run(cases, ids[0], len(ids), args, times)
            name = label(ids)
            print(name, len(table), receipt["output"][:10], file=sys.stderr, flush=True)
            details[name] = {"%d.%d"%k: r for k, r in table.items()}
            rows = list(table.values())
            reports[name] = dict(receipt=receipt, **native.describe(rows))
            groups["prior" if ids[0] in (3, 25) else "withheld"].extend(rows)
            groups["all"].extend(rows)
    summary = {name: native.describe(rows) for name, rows in groups.items()}
    native.output(dict(groups=summary, columns=reports), details, times, args)


if __name__ == "__main__":
    main()
