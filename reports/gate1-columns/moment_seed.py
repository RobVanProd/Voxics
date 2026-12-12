#!/usr/bin/env python3
"""R3D: approximate coupled spatial response as a seed only."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

import numpy as np

import coarse_load as coarse
import coupled_slip as cs
import frozen_sweeps as fs
import support_rest as rest
import transfer_blocks as transfer
from verify import require

MODES = ("stock", "equal", "one", "four")


def system(d):
    bodies, rows = transfer.original(d)
    w, g, x = cs.problem(bodies, rows, d)
    rho = 1/w.diagonal()
    i = np.arange(1, len(g), 3)
    a, b, c = w[i, i], w[i+1, i+1], w[i, i+1]
    rho[i] = rho[i+1] = 2/(a+b+np.hypot(a-b, 2*c))
    eye = np.eye(len(x))
    sigma = 1/(len(bodies)-1)**2
    return eye, eye-rho[:, None]*w, -rho*g, x, sigma, rho


def projected(y, mu):
    return cs.projection(y, mu)[0]


def propose(problem, mode):
    eye, q, c, x, sigma, rho = problem
    if mode == "equal":
        y = np.linalg.solve((1+sigma)*eye-q, c+sigma*x)
    else:
        require(mode in ("one", "four"), "seed")
        y = x
        for _ in range(1 if mode == "one" else 4):
            p, dp = cs.projection(q@y+c, coarse.MU)
            residual = y-p+sigma*(y-x)
            jac = (1+sigma)*eye-(dp @ q.reshape(-1, 3, len(x))).reshape(len(x), len(x))
            y = y-np.linalg.solve(jac, residual)
    out = projected(y, coarse.MU)
    # A valid projected impulse does not imply a solved system. Report
    # unshifted fixed-point residuals in velocity units.
    err = max(abs((out-projected(q@out+c, coarse.MU))/rho))
    return out, float(err)


def set_seed(rows, seed):
    for i, r in enumerate(rows):
        r.lam, tx, ty = map(float, seed[i*3:i*3+3])
        r.t = fs.add(fs.mul(r.t1, tx), fs.mul(r.t2, ty))
        require(r.lam >= 0 and fs.norm(r.t) <= coarse.MU*r.lam+1e-9 and abs(fs.dot(r.n, r.t)) < 1e-9,
                "candidate seed")


def analyze(directory, pose, modes, make=propose, read=rest.read):
    details, summary = {}, {}
    for name in rest.FILES:
        cases = {k: d for k, d in read(directory, name).items() if k[0] >= 116}
        answer = {}
        for key, d in cases.items():
            require(rest.incoming(d)["complete"], "support")
            problem = system(d)
            answer[key] = {}
            for mode in modes:
                bodies, rows = transfer.original(d)
                err = None
                if mode != "stock":
                    reaction, err = make(problem, mode)
                    set_seed(rows, reaction)
                v, score = coarse.finalize(bodies, rows, mode)
                answer[key][mode] = dict(v=v, seed_residual=err, **score)
        coarse.project_poses(name, cases, answer, modes, pose)
        details[name] = {"%d.%d"%k: a for k, a in answer.items()}
        summary[name] = dict(full=coarse.window(answer, 116, 136, modes),
                             problem=coarse.window(answer, 132, 133, modes),
                             next=coarse.window(answer, 134, 134, modes),
                             worst_seed={m: max(r[m]["seed_residual"] for r in answer.values())
                                         for m in modes if m != "stock"})
    return details, summary


def output(details, summary, modes, audit):
    raw = json.dumps(details, indent=2, allow_nan=False)+"\n"
    if audit:
        audit.write_text(raw)
    print(json.dumps(dict(table=sha256(raw.encode()).hexdigest(), failed={
        m: coarse.assess(summary, m) for m in modes if m != "stock"}, windows=summary),
        indent=2, allow_nan=False))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("pose", type=Path)
    p.add_argument("--audit", type=Path)
    args = p.parse_args()
    result = analyze(args.directory, args.pose, MODES)
    output(*result, MODES, args.audit)


if __name__ == "__main__":
    main()
