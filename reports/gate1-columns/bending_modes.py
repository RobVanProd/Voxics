#!/usr/bin/env python3
"""Predict the least energetic contact modes without fitting a trajectory."""
import argparse
from pathlib import Path

import numpy as np

import coarse_load as coarse
import coupled_slip as cs
import frozen_sweeps as fs
import moment_seed as moment
import support_rest as rest
import transfer_blocks as transfer
from verify import require

MODES = ("stock", "quartic", "predicted", "continuation")


def trials(bodies, rows, rho):
    n = len(bodies)-1
    # Physical column velocity, with the two columns of Y denoting
    # independent horizontal bend axes. No desired engine velocity here.
    mass = np.zeros((6*n, 6*n))
    y = np.zeros((6*n, 2))
    edges = np.zeros((3*len(rows), 2))
    for j, body in enumerate(bodies[1:]):
        i = 6*j
        mass[i:i+3, i:i+3] = body.mass*np.eye(3)
        mass[i+3:i+6, i+3:i+6] = np.reshape(body.I, (3, 3))
        group = rows[4*j:4*j+4]
        require(all(r.lower == j and r.target == 0 for r in group), "one patch per level")
        a = np.mean([r.ra for r in group], axis=0)
        b = np.mean([r.rb for r in group], axis=0)
        for k, axis in enumerate(((1., 0., 0.), (0., 0., 1.))):
            v, w = (y[i-6:i-3, k], y[i-3:i, k]) if j else (fs.ZERO, fs.ZERO)
            u = fs.add(w, fs.mul(axis, (n-j)**2))
            y[i+3:i+6, k] = u
            y[i:i+3, k] = fs.add(v, fs.sub(fs.cross(w, a), fs.cross(u, b)))
            for l, r in enumerate(group):
                dv = fs.sub(fs.add(v, fs.cross(w, r.ra)), fs.add(y[i:i+3, k], fs.cross(u, r.rb)))
                for q, direction in enumerate((r.n, r.t1, r.t2)):
                    edges[(4*j+l)*3+q, k] = fs.dot(direction, dv)
    inertia = y.T@mass@y
    cost = edges.T@(rho[:, None]*edges)
    return y, mass, inertia, cost


def measure(d, problem):
    eye, q, _, _, _, rho = problem
    bodies, rows = transfer.original(d)
    y, mass, inertia, cost = trials(bodies, rows, rho)
    pred = float(np.trace(cost)/np.trace(inertia))
    # Normalize J M^-1 J^T by square roots of the response step.
    h = (eye-q)*np.sqrt(rho[None, :]/rho[:, None])
    ev = np.linalg.eigvalsh(h)
    n = len(y)
    require(abs(ev[-n-1]) < 1e-10 and ev[-n] > 1e-10, "support rank")
    lo, hi, third = ev[-n:-n+3]
    require(pred > 0 and lo <= pred+1e-11, "variational bound")
    out, _ = moment.propose(problem, "four")
    moment.set_seed(rows, out)
    values, _ = coarse.finalize(bodies, rows, "four")
    v = np.array(values)
    coupling = y.T@(mass@v)
    captured, total = coupling@np.linalg.solve(inertia, coupling), v@mass@v
    require(total > 0 and 0 <= captured <= total+1e-9, "kinetic projection")
    return dict(first=float(lo), second=float(hi), third=float(third), predicted=pred,
                ratio=float(pred/lo), captured_J=float(captured/2), total_J=float(total/2),
                fraction=float(captured/total))


def propose(problem, mode, predicted):
    eye, q, c, x, sigma, rho = problem
    if mode != "continuation":
        anchor = sigma**2 if mode == "quartic" else predicted
        return moment.propose((eye, q, c, x, anchor, rho), "four")
    # One Newton linearization per log-spaced shift, keeping the same
    # unprojected anchor x and changing only the search metric.
    y = x
    for anchor in (sigma, (sigma*sigma*predicted)**(1/3), (sigma*predicted**2)**(1/3), predicted):
        p, dp = cs.projection(q@y+c, coarse.MU)
        residual = y-p+anchor*(y-x)
        jac = (1+anchor)*eye-(dp @ q.reshape(-1, 3, len(x))).reshape(len(x), len(x))
        y = y-np.linalg.solve(jac, residual)
    seed = moment.projected(y, coarse.MU)
    return seed, float(max(abs((seed-moment.projected(q@seed+c, coarse.MU))/rho)))


def spectral_summary(spectrum, first, last):
    rows = [r for key, r in spectrum.items() if first <= key[0] <= last]
    def bounds(k):
        a = [r[k] for r in rows]
        return [min(a), float(np.median(a)), max(a)]
    return dict(n=len(rows), bounds={k: bounds(k) for k in ("first", "second", "third",
                "predicted", "ratio", "fraction")}, kinetic_fraction=sum(r["captured_J"] for r in rows)
                /sum(r["total_J"] for r in rows), within_3=sum(r["ratio"] <= 3 for r in rows))


def study(cases, name, pose, modes, make):
    answer, spectrum = {}, {}
    for key, d in cases.items():
        require(rest.incoming(d)["complete"], "support")
        problem = moment.system(d)
        spectrum[key] = measure(d, problem)
        answer[key] = {}
        for mode in modes:
            bodies, rows = transfer.original(d)
            err = None
            if mode != "stock":
                reaction, err = make(problem, mode, spectrum[key]["predicted"])
                moment.set_seed(rows, reaction)
            v, score = coarse.finalize(bodies, rows, mode)
            answer[key][mode] = dict(v=v, seed_residual=err, **score)
    coarse.project_poses(name, cases, answer, modes, pose)
    return answer, spectrum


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
        answer, spectrum = study(cases, name, args.pose, MODES, propose)
        details[name] = {"%d.%d"%k: dict(states=a, modes=spectrum[k]) for k, a in answer.items()}
        summary[name] = {j: coarse.window(answer, *span, MODES) for j, span in intervals.items()}
        summary[name]["spectrum"] = {j: spectral_summary(spectrum, *span) for j, span in intervals.items()}
    moment.output(details, summary, MODES, args.audit)


if __name__ == "__main__":
    main()
