#!/usr/bin/env python3
"""Compact stock time-step sensitivity. Not a change to the benchmark."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess

from peak_ledger import RECEIPTS, mm
from verify import Trial, require
from work_ledger import NATIVE


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("observe", type=Path)
    args = parser.parse_args()
    results = {}
    for case in ("peak", "solo", "stack", "five", "peer"):
        for count in (4, 8, 16, 32):
            proc = [args.observe.resolve(), case, "1", str(count)]
            record = subprocess.check_output(proc)
            trial = Trial(record.decode("ascii"))  # observer also replays after reset
            if count == 4 and case in RECEIPTS:
                reference = b"".join(x for x in record.splitlines(keepends=True)
                                     if x.startswith(b"I,") or int(x.split(b",")[1]) <= 34)
                require(sha256(reference).hexdigest() == RECEIPTS[case][0], "stock "+case)
            if count == 4 and case in NATIVE:
                require(sha256(record).hexdigest() == NATIVE[case], "stock "+case)
            end, n = len(trial.steps), len(trial.ids)
            require(end == (60 if case in RECEIPTS else 360), "incomplete trace")
            tick, maximum = max(trial.steps.items(), key=lambda item: item[1].oracle_max_overlap_m)
            last = max(t for t, row in trial.steps.items() if row.sleeping != n)
            require(last >= 1, "sleep before first impact")
            results[f"{case}/{count}"] = dict(
                sha256=sha256(record).hexdigest(), ticks=end, n=n,
                peak_mm=mm(maximum.oracle_max_overlap_m),
                tick=tick, ids=[maximum.oracle_body_a, maximum.oracle_body_b],
                first_persistent_sleep_tick=last+1 if last < end else None,
                sleeping_at_5s=trial.steps[300].sleeping if end >= 300 else None)
    print(json.dumps(results, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
