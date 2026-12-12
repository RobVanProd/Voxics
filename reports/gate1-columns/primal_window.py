#!/usr/bin/env python3
"""R3H: challenge the unmodified primal seeds before the R3A window."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

import primal_seed as primal
import coarse_load as coarse
import support_rest as rest
import trusted_seed as trust
from verify import require


def summary(answer, work, modes, first, last):
    score = coarse.window(answer, first, last, modes)
    for m in modes:
        active = [k for k in answer if first <= k[0] <= last]
        score[m]["new_positive"] = ["%d.%d"%k for k in active
            if answer[k][m]["pose"]["whole_J"] > 1e-9 >= answer[k]["stock"]["pose"]["whole_J"]]
        score[m]["new_speed"] = ["%d.%d"%k for k in active
            if answer[k][m]["tip_speed"] >= .05 > answer[k]["stock"]["tip_speed"]]
        score[m]["positive_total"] = sum(answer[k][m]["D"] > 1e-9 for k in active)
        score[m]["max_ratio"] = max(answer[k][m]["pose"]["ratio"] for k in active)
        score[m]["violations"] = [
            ["%d.%d"%k, r["ratio"], r["SAT_m"], r["floor_m"]]
            for k in active for r in [answer[k][m]["pose"]]
            if r["ratio"] > 1 or max(r["SAT_m"], r["floor_m"]) > .025]
        if m != "stock":
            score[m]["work"] = trust.count(work, answer, m)
    return score


def run(directory, pose, modes=primal.MODES, make=primal.propose):
    details, windows = {}, {}
    for name, count in (("stack", 315), ("five", 299), ("peer", 257)):
        cases = {k: d for k, d in rest.read(directory, name).items()
                 if k[0] < 116 and rest.incoming(d)["complete"]}
        require(len(cases) == count, "prior eligibility")
        ans, work = primal.study(cases, name, pose, modes, make, record_violations=True)
        details[name] = {"%d.%d"%k: dict(states=a, work=work[k]) for k, a in ans.items()}
        windows[name] = summary(ans, work, modes, 34, 115)
    return details, windows


def output(details, windows, modes, audit):
    failed = {}
    for m in modes[1:]:
        fail = []
        for name, case in windows.items():
            if case[m]["violations"]:
                fail.append("bounds_"+name)
            if case[m]["A"] > .75*case["stock"]["A"]:
                fail.append("A_"+name)
            if case[m]["positive_D"] > case["stock"]["positive_D"]+1e-9:
                fail.append("positive_D_"+name)
            if name != "peer" and case[m]["new_speed"]:
                fail.append("speed_"+name)
        failed[m] = fail
    raw = json.dumps(details, indent=2, allow_nan=False)+"\n"
    if audit:
        audit.write_text(raw)
    print(json.dumps(dict(table=sha256(raw.encode()).hexdigest(), failed=failed,
                          windows=windows), indent=2, allow_nan=False))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("pose", type=Path)
    p.add_argument("--audit", type=Path)
    args = p.parse_args()
    primal.controls()
    output(*run(args.directory, args.pose), primal.MODES, args.audit)


if __name__ == "__main__":
    main()
