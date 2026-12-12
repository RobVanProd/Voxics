#!/usr/bin/env python3
"""R3F: check shifted residuals, count bounded work and preserve full stock fallback."""
import argparse
from collections import Counter
from pathlib import Path

import numpy as np

import bending_modes as bend
import coarse_load as coarse
import coupled_slip as cs
import moment_seed as moment
import support_rest as rest
from verify import require

MODES = ("stock", "quarter", "bending", "repeat")


def shift(eye, q, c, anchor, sigma, limit=16, cuts=12):
    y = anchor
    evaluations = 0
    for step in range(limit+1):
        p, dp = cs.projection(q@y+c, coarse.MU)
        residual = y-p+sigma*(y-anchor)
        norm = float(np.max(abs(residual)))
        if norm < 1e-9:
            return y, dict(status="ok", steps=step, trials=evaluations, residual=norm)
        if step == limit:
            return None, dict(status="budget", steps=step, trials=evaluations, residual=norm)
        jac = (1+sigma)*eye-(dp @ q.reshape(-1, 3, len(y))).reshape(len(y), len(y))
        delta = np.linalg.solve(jac, residual)
        old = residual@residual
        for backtrack in range(cuts+1):
            evaluations += 1
            alpha = 2.**(-backtrack)
            trial = y-alpha*delta
            diff = trial-moment.projected(q@trial+c, coarse.MU)+sigma*(trial-anchor)
            if diff@diff <= (1.-2.e-4*alpha)*old:
                y = trial
                break
        else:
            return None, dict(status="stalled", steps=step+1, trials=evaluations, residual=norm)


def seed(problem, mode, predicted):
    eye, q, c, x, sigma, rho = problem
    regularizer = sigma**2 if mode == "quarter" else predicted
    records = []
    y = x
    for _ in range(2 if mode == "repeat" else 1):
        y, result = shift(eye, q, c, y, regularizer)
        records.append(result)
        if y is None:
            return None, records
    out = moment.projected(y, coarse.MU)
    err = max(abs((out-moment.projected(q@out+c, coarse.MU))/rho))
    return (out, float(err)), records


def study(cases, name, pose, modes=MODES, make=seed):
    answer, work = {}, {}
    for key, d in cases.items():
        require(rest.incoming(d)["complete"], "support")
        problem = moment.system(d)
        prediction = bend.measure(d, problem)["predicted"]
        answer[key], work[key] = {}, {}
        for mode in modes:
            bodies, rows = rest.transfer.original(d)
            err = None
            if mode != "stock":
                candidate, work[key][mode] = make(problem, mode, prediction)
                if candidate is not None:
                    reaction, err = candidate
                    moment.set_seed(rows, reaction)
            v, score = coarse.finalize(bodies, rows, mode)
            answer[key][mode] = dict(v=v, seed_residual=err, **score)
            if err is None:
                require(answer[key][mode] == answer[key]["stock"], "fallback")
    coarse.project_poses(name, cases, answer, modes, pose)
    return answer, work


def count(work, answer, mode):
    groups = [w[mode] for w in work.values()]
    steps = [sum(k["steps"] for k in g) for g in groups]
    trials = [sum(k["trials"] for k in g) for g in groups]
    ok = [r[mode]["seed_residual"] for r in answer.values() if r[mode]["seed_residual"] is not None]
    return dict(count=Counter(g[-1]["status"] for g in groups), max_steps=max(steps), max_trials=max(trials),
                mean_steps=sum(steps)/len(steps), mean_trials=sum(trials)/len(trials),
                max_unshifted=max(ok) if ok else None)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("pose", type=Path)
    p.add_argument("--audit", type=Path)
    args = p.parse_args()
    details, summary = {}, {}
    intervals = {"full": (116, 136), "problem": (132, 133), "next": (134, 134)}
    for name in rest.FILES:
        cases = {k: d for k, d in rest.read(args.directory, name).items() if k[0] >= 116}
        answer, work = study(cases, name, args.pose)
        details[name] = {"%d.%d"%k: dict(states=a, work=work[k]) for k, a in answer.items()}
        summary[name] = {j: coarse.window(answer, *span, MODES) for j, span in intervals.items()}
        summary[name]["work"] = {m: count(work, answer, m) for m in MODES[1:]}
    moment.output(details, summary, MODES, args.audit)


if __name__ == "__main__":
    main()
