#!/usr/bin/env python3
"""R3G: convex associated-cone preconditioner using a small velocity system.

v is a search variable only. The physical solve gets only admissible
impulses, followed by its unmodified four sweeps. The two slip laws are
different deliberately.
"""
import argparse
from pathlib import Path

import numpy as np

import bending_modes as bend
import coarse_load as coarse
import coupled_slip as cs
import frozen_sweeps as fs
import moment_seed as moment
import support_rest as rest
import transfer_blocks as transfer
import trusted_seed as trust
from verify import require

MODES = ("stock", "quartic", "bending", "unilateral")


def cone(y, mu):
    """Euclidean projection and generalized derivative of the whole cone."""
    a, b = y[::3], y.reshape(-1, 3)[:, 1:]
    r = np.hypot(b[:, 0], b[:, 1])
    outside = a+mu*r <= 0
    inside = (r <= mu*a) & ~outside
    side = ~outside & ~inside
    values = np.zeros((len(a), 3))
    grad = np.zeros((len(a), 3, 3))
    values[inside] = y.reshape(-1, 3)[inside]
    grad[inside] = np.eye(3)
    if np.any(side):
        normal = (a[side]+mu*r[side])/(1+mu*mu)
        t = b[side]/r[side, None]
        values[side, 0] = normal
        values[side, 1:] = (mu*normal)[:, None]*t
        s = np.column_stack((np.ones(len(normal)), mu*t))
        grad[side] = s[:, :, None]*s[:, None, :]/(1+mu*mu)
        grad[side, 1:, 1:] += (mu*normal/r[side])[:, None, None]*(np.eye(2)-t[:, :, None]*t[:, None, :])
    return values.ravel(), grad


def controls():
    points = np.array([[1., 2., 0.], [3., .2, .3], [-2., 0., 1.], [-1., -4., 3.]])
    x = points.ravel()
    z, deriv = cone(x, .7)
    require(np.allclose(z[:3], [2.4/1.49, .7*2.4/1.49, 0.], atol=1e-13, rtol=0),
            "sliding cone")
    require(np.array_equal(z[3:6], x[3:6]) and not z[6:9].any(), "interior and polar")
    require(max(abs(cone(z, .7)[0]-z)) < 1e-13 and abs(z@(x-z)) < 1e-12, "Moreau identity")
    for u in np.eye(len(x)):
        numerical = (cone(x+1e-6*u, .7)[0]-cone(x-1e-6*u, .7)[0])/2e-6
        exact = (deriv@u.reshape(-1, 3, 1)).ravel()
        require(max(abs(numerical-exact)) < 1e-8, "projection derivative")
    require(max(abs(cs.projection(x, .7)[0]-z)) > .1, "distinct nonassociated law")
    # Single centered contact of unit mass. No tangential motion, so the
    # compliant compression is 2/(1+sigma), not a forced velocity.
    example = (np.eye(3), np.eye(3), np.array([-2., 0., 0.]), np.zeros(3), np.ones(3))
    _, impulse, stat = solve(example, .1)
    require(stat["status"] == "ok" and abs(impulse[0]-2/1.1) < 1e-12, "unit load")
    sliding = (*example[:2], np.array([-2., 3., 0.]), *example[3:])
    v, impulse, stat = solve(sliding, .1)
    require(stat["status"] == "ok" and v[0] > 0, "associated dilatancy control")
    _, reaction, stat = solve(sliding, .1, start=v)
    require(stat["status"] == "ok" and np.max(abs(reaction-[2/1.1, -1.4/1.1, 0.])) < 1e-10,
            "nonassociated sliding")


def system(data, problem):
    bodies, rows = transfer.original(data)
    n, m = len(bodies)-1, len(rows)
    require(all(r.target == 0 for r in rows), "rest target")
    mass, jac = np.zeros((6*n, 6*n)), np.zeros((3*m, 6*n))
    for i, b in enumerate(bodies[1:]):
        mass[6*i:6*i+3, 6*i:6*i+3] = b.mass*np.eye(3)
        mass[6*i+3:6*i+6, 6*i+3:6*i+6] = np.reshape(b.I, (3, 3))
    for i, r in enumerate(rows):
        for b, arm, sign in ((r.a, r.ra, 1), (r.b, r.rb, -1)):
            k = bodies.index(b)-1
            if k >= 0:
                for j, u in enumerate((r.n, r.t1, r.t2)):
                    jac[3*i+j, 6*k:6*k+6] = sign*np.array(u+fs.cross(arm, u))
    free = np.array([b.v+b.w for b in bodies[1:]]).ravel()
    eye, q, c, x, _, rho = problem
    w = jac@np.linalg.solve(mass, jac.T)
    require(np.max(abs(eye-q-rho[:, None]*w)) < 1e-11 and np.max(abs(c+rho*(jac@free))) < 1e-11,
            "independent assembly")
    return mass, jac, free, x, np.repeat(rho.reshape(-1, 3).min(axis=1), 3)


def solve(state, sigma, *, start=None, limit=16, cuts=12):
    mass, jac, free, x, rho = state
    eta = rho/sigma
    associated = start is None
    project = cone if associated else cs.projection
    v = np.zeros_like(free) if associated else start
    trials = 0
    for step in range(limit+1):
        impulse, dp = project(x-eta*(jac@v), coarse.MU)
        residual = mass@(v-free)-jac.T@impulse
        norm = float(np.max(abs(residual)))
        info = dict(status="ok", steps=step, trials=trials, residual=norm)
        if norm < 1e-9:
            return v, impulse, info
        if step == limit:
            return None, None, dict(info, status="budget")
        left = (dp@jac.reshape(-1, 3, len(free))).reshape(len(x), -1)
        h = mass+jac.T@(eta[:, None]*left)
        if associated:
            require(np.max(abs(h-h.T)) < 1e-8, "symmetric associated derivative")
        delta = np.linalg.solve(h, residual)
        slope = float(delta@residual) if associated else float(residual@residual)
        for j in range(cuts+1):
            alpha = 2.**(-j)
            trials += 1
            y = v-alpha*delta
            out = project(x-eta*(jac@y), coarse.MU)[0]
            next_residual = mass@(y-free)-jac.T@out
            if associated:
                diff = .5*((y-v)@mass@(y+v-2*free)+((out-impulse)/eta)@(out+impulse))
            else:
                diff = .5*(next_residual@next_residual-slope)
            if diff <= -1e-4*alpha*slope or (
                    norm < 1e-6 and np.max(abs(next_residual)) < .5*norm):
                v = y
                break
        else:
            return None, None, dict(info, status="stalled", steps=step+1, trials=trials)


def propose(problem, state, mode, prediction):
    eye, q, c, x, sigma, rho = problem
    shift = sigma**2 if mode == "quartic" else prediction
    v, candidate, info = solve(state, shift)
    work = [info]
    if candidate is not None and mode == "unilateral":
        v, candidate, info = solve(state, shift, start=v)
        work.append(info)
    if candidate is None:
        return None, work
    # Never equate a shifted/associated certificate with solving the
    # actual contacts. Record unshifted, nonassociated error.
    err = max(abs((candidate-moment.projected(q@candidate+c, coarse.MU))/rho))
    return (candidate, float(err)), work


def study(cases, name, pose, modes=MODES, make=propose, *, record_violations=False):
    answer, work = {}, {}
    for key, d in cases.items():
        require(rest.incoming(d)["complete"], "support")
        problem = moment.system(d)
        state = system(d, problem)
        predicted = bend.measure(d, problem)["predicted"]
        answer[key], work[key] = {}, {}
        for mode in modes:
            bodies, rows = transfer.original(d)
            err = None
            if mode != "stock":
                candidate, work[key][mode] = make(problem, state, mode, predicted)
                if candidate is not None:
                    reaction, err = candidate
                    moment.set_seed(rows, reaction)
            v, score = coarse.finalize(bodies, rows, mode)
            answer[key][mode] = dict(v=v, seed_residual=err, **score)
            if err is None:
                require(answer[key][mode] == answer[key]["stock"], "fallback")
    coarse.project_poses(name, cases, answer, modes, pose, record_violations=record_violations)
    return answer, work


def run(args, modes=MODES, make=propose):
    details, summary = {}, {}
    intervals = {"full": (116, 136), "problem": (132, 133), "next": (134, 134)}
    for name in rest.FILES:
        cases = {k: d for k, d in rest.read(args.directory, name).items() if k[0] >= 116}
        answer, work = study(cases, name, args.pose, modes, make)
        details[name] = {"%d.%d"%k: dict(states=a, work=work[k]) for k, a in answer.items()}
        summary[name] = {j: coarse.window(answer, *span, modes) for j, span in intervals.items()}
        summary[name]["work"] = {m: trust.count(work, answer, m) for m in modes[1:]}
    moment.output(details, summary, modes, args.audit)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("pose", type=Path)
    p.add_argument("--audit", type=Path)
    args = p.parse_args()
    controls()
    run(args)


if __name__ == "__main__":
    main()
