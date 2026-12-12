#!/usr/bin/env python3
"""Can a frozen column carry gravity? Construct or refute support, without stepping."""
import argparse
from hashlib import sha256
from itertools import combinations
import json
from pathlib import Path

import numpy as np

import coupled_slip as slip
import frozen_sweeps as fs
from verify import require
from work_ledger import G, H

MU = .7
PEER = ("3c28eebe5b04f760f4ecbe0612da50a1ef97443f652710b6c76de33722b0679e",
        "4e7f776b81e59e6fd6def43fd98801d63ee9e72a0383e5309066e3728091c8bd")


def capture(directory, name):
    if name != "peer":
        return slip.inputs(directory, name)
    for ext, digest in zip(("trace", "frozen"), PEER):
        raw = (directory/f"peer-1.{ext}").read_bytes()
        require(raw == (directory/f"peer-4.{ext}").read_bytes()
                and sha256(raw).hexdigest() == digest, "peer workers and SHA")
    lines = raw.splitlines(keepends=True)
    half = len(lines)//2
    require(lines[:half] == lines[half:], "peer reset")
    return fs.samples_from_rows(lines[:half], 116, 136)


def support_vertical(r, force, torque):
    """Possible sufficient construction, not a feasibility decision."""
    require(abs(force[0])+abs(force[2])+abs(torque[1]) < 1e-10, "vertical demand")
    a = np.stack((np.ones(len(r)), r[:, 0], r[:, 2]))
    b = np.array([force[1], torque[2], -torque[0]])
    # Try a full, minimum-norm vertical distribution. If it pulls,
    # search for a nonnegative triangle carrying the same resultant.
    for subset in (tuple(range(len(r))), *combinations(range(len(r)), 3)):
        x = np.zeros(len(r))
        x[list(subset)] = np.linalg.lstsq(a[:, subset], b, rcond=1e-12)[0]
        if min(x) >= 0 and np.max(abs(a@x-b)) < 1e-10:
            return x[:, None]*np.array([0., 1., 0.])


def support_wrench(r, force, torque):
    """Unconstrained minimum-norm row impulses, disk checks done separately."""
    dc = r-r.mean(axis=0)
    inertia = (dc*dc).sum()*np.eye(3) - dc.T@dc
    angular = np.linalg.solve(inertia, torque-np.cross(r.mean(axis=0), force))
    return force/len(r) + np.cross(angular, dc)


def demand(data, dynamic):
    if dynamic:
        return np.array([np.r_[-g[1]*np.array(g[5:8]), -np.array(g[11:14])] for g in data["G"]])
    return np.array([[0., g[1]*G*H, 0., 0., 0., 0.] for g in data["G"]])


def solve(data, dynamic=False):
    target = demand(data, dynamic)
    m = len(target)
    mapping = np.zeros((m, 6))
    result = np.zeros((4*m, 3))
    for body in reversed(range(m)):
        rows = slice(body*4, (body+1)*4)
        desired = target[body]-mapping[body]
        arms = np.array([row[6:9] for row in data["J"][rows]])
        impulses = (support_wrench if dynamic else support_vertical)(arms, desired[:3], desired[3:])
        if impulses is None:
            return None
        result[rows] = impulses
        if body:
            lower = np.array([row[3:6] for row in data["J"][rows]])
            mapping[body-1] = -np.r_[impulses.sum(axis=0), np.cross(lower, impulses).sum(axis=0)]
    return result


def verify(data, candidate, dynamic=False):
    """Reconstruct every body from all rows independently of top-down recursion."""
    if candidate is None:
        return None
    residual = -demand(data, dynamic)
    margin = np.inf
    ratio = 0.
    for f, j, v in zip(data["F"], data["J"], candidate, strict=True):
        n = -np.array(f[3:6])
        normal = n@v
        tangent = np.linalg.norm(v-normal*n)
        if normal < 0 or tangent > MU*normal:
            return None
        margin = min(margin, MU*normal-tangent)
        ratio = max(ratio, tangent/normal if normal else 0.)
        a, b = f[:2]
        if a:
            residual[a-1] -= np.r_[v, fs.cross(j[3:6], v)]
        residual[b-1] += np.r_[v, fs.cross(j[6:9], v)]
    # Absolute impulse and angular impulse errors (N s and N m s).
    require(np.max(abs(residual)) < 1e-9, "unbalanced impulse or torque")
    return float(margin), float(ratio), float(np.max(abs(residual)))


def top_separation(r, n, impulse, moment):
    """Sufficient obstruction, never use an unsuccessful search as impossibility.

    For the near-vertical normals here, any allowed contact force has
    horizontal magnitude <= its upward component (checked below). Both
    horizontal moment equations then force the projected center of pressure
    to lie within one half-height spread of the contact polygon.
    """
    sine = np.linalg.norm(n[:, [0, 2]], axis=1)
    require(np.max(abs(np.linalg.norm(n, axis=1)-1)) < 1e-12
            and np.max(sine+MU-(n[:, 1]-MU*sine)) < -1e-8,
            "near-vertical disk bound")
    require(impulse[1] > 1e-8, "positive net vertical demand")
    h = .5*(min(r[:, 1])+max(r[:, 1]))
    c = np.array([moment[2]+h*impulse[0], -moment[0]+h*impulse[2]])/impulse[1]
    points = r[:, [0, 2]]-c
    best = None
    for x, y in combinations(points, 2):
        edge = x-y
        if np.linalg.norm(edge) < 1e-12:
            continue
        axis = np.array([-edge[1], edge[0]])/np.linalg.norm(edge)
        for a in (axis, -axis):
            gap = min(points@a)-max(abs(r[:, 1]-h))
            if gap > 1e-9 and (best is None or gap > best["excess_mm"]/1000):
                best = dict(axis=a.tolist(), target_xz_m=c.tolist(), excess_mm=1000*gap)
    return best


def controls():
    square = np.array([[x, -.25, z] for x in (-.25, .25) for z in (-.25, .25)])
    n = np.tile([0., 1., 0.], (4, 1))
    load, torque = np.array([0., 12., 0.]), np.zeros(3)
    for method in (support_vertical, support_wrench):
        require(np.max(abs(method(square, load, torque)-load/4)) < 1e-12, "uniform square")
    require(not top_separation(square, n, load, torque), "false rejection")
    shifted = square + [.30, 0., 0.]
    proof = top_separation(shifted, n, load, torque)
    require(support_vertical(shifted, load, torque) is None and proof is not None
            and abs(proof["excess_mm"]-50) < 1e-9, "overhanging square")


def audit(name, captures, dynamic):
    cases, successes, negatives = [], {}, {}
    for key, data in captures.items():
        label = "%d.%d" % key
        if not dynamic:
            fs.replay_stock(data)
        require(len(data["J"]) == len(data["B"])*4
                and all(j[:2] == (i//4, i//4+1) and j[2] <= 0 and j[16] == 0
                        for i, j in enumerate(data["J"])), "nonpositive retained support")
        r = np.array([j[6:9] for j in data["J"][-4:]])
        n = -np.array([f[3:6] for f in data["F"][-4:]])
        request = demand(data, dynamic)[-1]
        reject = top_separation(r, n, request[:3], request[3:])
        answer = solve(data, dynamic)
        positive = verify(data, answer, dynamic)
        require(not (positive and reject), "incompatible certificates")
        if positive:
            successes[label] = positive
        if reject:
            negatives[label] = reject
        if key == (133, 0) or (dynamic and positive):
            # Only store one representative test or the rare dynamic witnesses.
            cases.append(dict(tick=label, certificate=reject,
                              impulses_on_upper_Ns=answer.tolist() if positive else None))
    require(successes or dynamic, name+" static support")
    if not dynamic:
        require(len(successes)+len(negatives) == len(captures), "inconclusive static record")
    return dict(constructive=len(successes), impossible=len(negatives),
                unresolved=len(captures)-len(successes)-len(negatives),
                possible_ticks=list(successes) if dynamic else None,
                impossible_ticks=list(negatives) if not dynamic else None,
                min_disk_margin_Ns=min((x[0] for x in successes.values()), default=None),
                max_friction_ratio=max((x[1] for x in successes.values()), default=None),
                max_balance_error=max((x[2] for x in successes.values()), default=None),
                min_separation_mm=min((x["excess_mm"] for x in negatives.values()), default=None),
                examples=cases)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    controls()
    results = {}
    for name in ("stack", "five", "peer"):
        records = capture(args.directory, name)
        results[name] = dict(static=audit(name, records, False),
                             dynamic=audit(name, records, True))
    print(json.dumps(results, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
