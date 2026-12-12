#!/usr/bin/env python3
"""R2D: conditional local block and whole connected-column responses at 34.2."""
import argparse
from hashlib import sha256
from itertools import permutations
import json
import math
from pathlib import Path
import subprocess

import numpy as np

import coupled_slip as cs
import frozen_sweeps as fs
import patch_forward_sets as matrix
import patch_sets
import peak_ledger as peak
from peak_lead import vertex_check
from verify import require


def set_totals(rows, vector):
    for i, r in enumerate(rows):
        old = fs.add(fs.mul(r.n, r.lam), r.t)
        r.lam, tx, ty = map(float, vector[3*i:3*i+3])
        r.t = fs.add(fs.mul(r.t1, tx), fs.mul(r.t2, ty))
        r.push(fs.sub(fs.add(fs.mul(r.n, r.lam), r.t), old))


def residual(rows, mu):
    worst = disk = outside = pos = work = 0.
    for r in rows:
        v = r.relative()
        vn = fs.dot(r.n, v)
        err = vn-r.target
        worst = max(worst, abs(err) if r.lam > 0 else -err)
        tangent = fs.sub(v, fs.mul(r.n, vn))
        rho = 2/(r.k11+r.k22+math.hypot(r.k11-r.k22, 2*r.k12))
        t = fs.sub(r.t, fs.mul(tangent, rho))
        cap = mu*r.lam
        if fs.norm(t) > cap:
            t = fs.mul(t, cap/fs.norm(t))
        disk = max(disk, fs.norm(fs.sub(t, r.t))/rho)
        outside = max(outside, -r.lam, fs.norm(r.t)-cap, abs(fs.dot(r.t, r.n)))
        w = fs.dot(r.t, tangent)
        pos = max(pos, w)
        work += w+r.lam*vn
    return dict(normal=worst, tangent=disk, cone=outside, positive_friction=pos, terminal_work=work)


def validate(r):
    require(r["normal"] < 1e-8 and r["tangent"] < 1e-8 and r["cone"] < 1e-9
            and r["positive_friction"] < 1e-8 and r["terminal_work"] <= 1e-8,
            "unverified response: "+str(r))


def vectors(rows):
    y = np.array([x for r in rows for x in (r.lam, fs.dot(r.t1, r.t), fs.dot(r.t2, r.t))])
    u = np.array([x for r in rows for x in (fs.dot(r.n, r.relative())-r.target,
                                             fs.dot(r.t1, r.relative()), fs.dot(r.t2, r.relative()))])
    return y, u


def component(data, pair):
    # Zero is the static plane; it must not connect otherwise disjoint stacks.
    linked = set(pair)
    for _ in range(len(data["M"])):
        for a, b, *_ in data["F"]:
            if a in linked or b in linked:
                linked.update(i for i in (a, b) if i)
    indices = [i for i, (a, b, *_f) in enumerate(data["F"]) if a in linked or b in linked]
    return sorted(linked), indices


def disk_update(r, mu):
    # One row, same normal step and same circular disk as stock. Scale the
    # tangent step by a scalar so a sliding Coulomb solution is a fixed point.
    lam = max(0., r.lam+(r.target-fs.dot(r.relative(), r.n))/r.kn)
    r.push(fs.mul(r.n, lam-r.lam))
    r.lam = lam
    v = r.relative()
    rho = 2/(r.k11+r.k22+math.hypot(r.k11-r.k22, 2*r.k12))
    t = fs.sub(r.t, fs.mul(fs.sub(v, fs.mul(r.n, fs.dot(v, r.n))), rho))
    if fs.norm(t) > mu*lam:
        t = fs.mul(t, mu*lam/fs.norm(t))
    r.push(fs.sub(t, r.t))
    r.t = t


def analytic_check():
    # Independent diagonal example, sliding at unit disk radius.
    u = np.array([1., 1.])
    exact = -u/np.linalg.norm(u)
    def change(move):
        trial = exact-move
        value = trial/max(1., np.linalg.norm(trial))
        return float(np.linalg.norm(value-exact))
    stock, scalar = change(np.linalg.solve(np.diag([2., 1.]), u)), change(u/2)
    require(stock > .1 and scalar < 1e-14, "diagonal sliding disk control")
    return dict(inverse_then_clip=stock, scalar_then_clip=scalar)


def solve(data, pair, mode, order):
    mu = data["K"][0][1]
    linked, comp = component(data, pair)
    native = [i for i, r in enumerate(data["F"]) if r[:2] == pair]
    require(native == list(range(len(data["F"])-4, len(data["F"]))), "patch is not last")
    index = [native[i] for i in order]
    bodies = [fs.Body(m, data) for m in data["M"]]
    rows = [fs.Row(f, j, bodies) for f, j in zip(data["F"], data["J"], strict=True)]
    active = [rows[i] for i in comp]
    patch = [rows[i] for i in index]
    efforts = []
    if mode == "stock":
        bodies, rows, _, _ = fs.replay_stock(data)
        active = [rows[i] for i in comp]
        patch = [rows[i] for i in index]
    elif mode in ("column", "seed", "disk"):
        # Solve only the component of interest, not the neighbor. Seed from
        # the discovery cache, not from a later impulse or the known answer.
        block = [rows[i] for i in comp if i not in index]+patch
        other = [r for i, r in enumerate(rows) if i not in comp]
        for r in other:
            r.push(fs.add(fs.mul(r.n, r.lam), r.t))
        for _ in range(4):
            for r in other:
                r.update(mu)
        w, g, seed = cs.problem(bodies, block, data)
        z, attempts, ok = cs.solve(w, g, seed, mu)
        require(ok, "column Newton did not converge")
        efforts.append(attempts)
        for r in block:
            r.lam = 0.
            r.t = fs.ZERO
        set_totals(block, z)
        validate(residual(block, mu))
        if mode in ("seed", "disk"):
            # A possible integration path: replace this island's warm
            # impulse, then execute all four velocity sweeps. These
            # contacts are disconnected from the other component.
            for _ in range(4):
                for r in active:
                    if mode == "disk":
                        disk_update(r, mu)
                    else:
                        r.update(mu)
            if mode == "disk":
                validate(residual(block, mu))
            # This is a negative control: stock friction uses a non-scalar
            # 2x2 inverse followed by a Euclidean radial clip, and can walk
            # away from a valid sliding Coulomb point. Measure, do not accept.
    else:
        require(mode == "pair", "mode")
        w, _, _ = cs.problem(bodies, patch, data)
        for r in rows:
            r.push(fs.add(fs.mul(r.n, r.lam), r.t))
        for _ in range(4):
            for r in rows[:-4]:
                r.update(mu)
            # Condition on the other pairs' latest ordinary impulses.
            # u is measured with this patch's accumulated impulse y already
            # applied. Remove that contribution before solving for z.
            y, u = vectors(patch)
            z, attempts, ok = cs.solve(w, u-w@y, y, mu)
            require(ok, "pair Newton did not converge")
            efforts.append(attempts)
            set_totals(patch, z)
            validate(residual(patch, mu))
    metrics = fs.measure(bodies, rows, mu)
    vel = np.array([b.v+b.w for b in bodies[1:]])
    impulses = [(*f[:3], r.lam, *r.t) for f, r in zip(data["F"], rows, strict=True)]
    state = dict(patch=residual(patch, mu), component=residual(active, mu),
                 impulses_Ns=[r.lam for r in rows[-4:]], active_bodies=linked,
                 D_scene=metrics["D"], energy_residual=metrics["energy_error"], efforts=efforts)
    return vel, impulses, state


def run(args, name, ids, detail, geometry):
    trial, blocks = peak.capture(args.probe.resolve(), name)
    step = blocks[34, 2]
    choices, pool = matrix.matrix(detail, name, 2)
    identity = tuple(range(4))
    cases = [("stock", identity), ("net_stock", identity)] + [
        (mode, order) for mode in ("pair", "column", "seed", "disk") for order in permutations(identity)]
    patch = choices[0]
    line = patch_sets.encode(trial, blocks, ids, 2, [patch]*len(cases), pool).split()
    group = ["4", *map(str, patch)]
    require(line[-5*len(cases):] == group*len(cases), "payload")
    payload = line[:-5*len(cases)]
    simulated = []
    first_external = None
    for mode, order in cases:
        v, impulses, m = solve(step, ids, "stock" if mode == "net_stock" else mode, order)
        simulated.append((v, m))
        payload.extend(group)
        payload.append("0" if mode == "stock" else "1")
        if mode != "stock":
            if first_external is None:
                first_external = len(payload)
            for row in impulses:
                payload.extend(map(str, row))
            payload.extend(map(str, v.ravel().tolist()))
    text = subprocess.check_output([args.engine.resolve()], input=" ".join(payload)+"\n", text=True)
    lines = iter(text.splitlines())
    results = dict(receipt=sha256(text.encode()).hexdigest())
    first = {}
    for (mode, order), (velocity, report) in zip(cases, simulated, strict=True):
        instant = list(map(float, next(lines).split()))
        require(len(instant) == 32 and all(map(math.isfinite, instant)), "instant values")
        result = matrix.record(next(lines), 0, trial, blocks[34, 3], mode == "stock")
        check = geometry.at([result["poses"][i] for i in ids])["depth"]
        require((result["pair"] != list(ids) or abs(check-result["depth"]) < 1e-12)
                and check <= result["depth"]+1e-12, "SAT discrepancy")
        if order == identity:
            vertex_check(geometry, [result["poses"][i] for i in ids], check)
            first[mode] = (velocity, result["depth"])
            rows = [r for k, r in result["contacts"].items() if k[:2] == ids]
            results[mode] = dict(report, instant_mm=peak.mm(instant[0]),
                                 final_pair_mm=peak.mm(check), final_mm=peak.mm(result["depth"]),
                                 next_max_loaded_z_mm=peak.mm(max((r[7] for r in rows if r[1] > 0), default=0)),
                                 positive=sum(r[0] > 0 for r in rows),
                                 orders=0, velocity_spread=0., depth_spread_m=0., passes=0)
        stat = results[mode]
        stat["orders"] += 1
        stat["passes"] += int(result["depth"] <= .025)
        v, d = first[mode]
        stat["velocity_spread"] = max(stat["velocity_spread"], np.max(abs(v-velocity)))
        stat["depth_spread_m"] = max(stat["depth_spread_m"], abs(d-result["depth"]))
        require(stat["velocity_spread"] < 1e-8, "permutation sensitivity")
    require(next(lines, None) is None, "extra observations")
    require(first["stock"][1] == trial.steps[34].oracle_max_overlap_m, "native peak")
    require(abs(first["net_stock"][1]-first["stock"][1]) < 1e-11, "net reaction control")
    # A malformed normal impulse and a wrong velocity witness must both
    # fail, rather than allowing a plausible looking endpoint.
    for label, idx, message in (("cone", first_external+3, "external contact key or impulse cone"),
                               ("state", first_external+7*len(step["F"]), "independent momentum reconstruction")):
        bad = payload.copy()
        bad[idx] = "-123456"
        proc = subprocess.run([args.engine.resolve()], input=" ".join(bad)+"\n",
                              text=True, capture_output=True)
        require(proc.returncode != 0 and message in proc.stderr, "injected "+label)
        results["rejected_"+label] = True
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("probe", "engine", "detail"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    detail, geo = patch_sets.corpus(args.detail)
    out = {name: run(args, name, ids, detail, geo) for name, ids in peak.PAIR.items()}
    out["diagonal_control"] = analytic_check()
    print(json.dumps(out, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
