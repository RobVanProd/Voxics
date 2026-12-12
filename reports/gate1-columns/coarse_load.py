#!/usr/bin/env python3
"""R3C: cheap directional or coarse preconditioning on immutable stock inputs."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess

import numpy as np

import coupled_normals as cn
import frozen_sweeps as fs
import support_rest as rest
import transfer_blocks as transfer
from verify import require

MU = .7
SCHEDULE = {
    "stock": "++++", "reverse_last_two": "++--", "alternating": "+-+-",
    "global": "++++", "patch": "++++", "translations": "++++",
}


def world_response(bodies, rows):
    # Unknowns in world-space impulse coordinates, not tangent bases.
    m = len(rows)
    jac = np.zeros((3*m, 6*len(bodies)))
    x = np.array([fs.add(fs.mul(r.n, r.lam), r.t) for r in rows])
    speed = np.array([r.relative() for r in rows])
    for i, r in enumerate(rows):
        for j, arm, sign in ((r.lower, r.ra, 1), (r.lower+1, r.rb, -1)):
            a, b, c = arm
            jac[i*3:i*3+3, j*6:j*6+3] = sign*np.eye(3)
            jac[i*3:i*3+3, j*6+3:j*6+6] = sign*np.array([[0., c, -b], [-c, 0., a], [b, -a, 0.]])
    w = jac @ cn.inverse_mass(bodies) @ jac.T
    check = jac @ np.array([b.v+b.w for b in bodies]).ravel()
    require(max(abs(check-speed.ravel())) < 1e-12, "independent relative motion")
    return x, w, speed.ravel()


def nnqp(matrix, gradient):
    """Tiny exact nonnegative quadratic, exhaustive faces if needed (≤6 vars)."""
    n = len(gradient)
    require(n <= 6, "coarse dimension")
    for mask in range(2**n-1, -1, -1):
        idx = [j for j in range(n) if (mask >> j) & 1]
        z = np.zeros(n)
        if idx:
            sub = matrix[np.ix_(idx, idx)]
            try:
                z[idx] = np.linalg.solve(sub, -gradient[idx])
            except np.linalg.LinAlgError:
                continue
        if np.min(z) < 0:
            continue
        y = matrix@z+gradient
        if min(y) >= -1e-10 and max(abs(z*y)) < 1e-9:
            return z
    raise RuntimeError("no certified nonnegative scale")


def clip(r, force):
    normal = max(0., fs.dot(force, r.n))
    t = fs.sub(force, fs.mul(r.n, fs.dot(force, r.n)))
    if fs.norm(t) > MU*normal:
        t = fs.mul(t, MU*normal/fs.norm(t))
    return normal, t


def project(rows, system, mode):
    x, w, g = system
    n = len(rows)//4
    if mode == "global":
        basis = x.reshape(-1, 1)
    elif mode == "patch":
        basis = np.zeros((12*n, n))
        for i, r in enumerate(rows):
            basis[3*i:3*i+3, r.lower] = x[i]
    elif mode == "translations":
        # One coarse 3-vector per interface. This is the moment arm
        # weighted by actual cached normal load, not the mean of the patch.
        basis = np.zeros((12*n, 3*n))
        for j in range(n):
            group = rows[j*4:j*4+4]
            total = sum(r.lam for r in group)
            for k, r in enumerate(group):
                i = j*4+k
                basis[3*i:3*i+3, 3*j:3*j+3] = np.eye(3)*(r.lam/total if total else .25)
    else:
        return
    matrix, gradient = basis.T@w@basis, basis.T@g
    z = np.linalg.solve(matrix, -gradient) if mode == "translations" else nnqp(matrix, gradient)
    # Scaling entire existing impulses preserves their original Coulomb
    # direction, while a translation response requires a local cone clip.
    if mode == "translations":
        for force, r in zip((basis@z).reshape(-1, 3), rows, strict=True):
            r.lam, r.t = clip(r, tuple(map(float, force)))
    else:
        for r in rows:
            scale = float(z[r.lower if mode == "patch" else 0])
            r.lam *= scale
            r.t = fs.mul(r.t, scale)
    require(all(r.lam >= 0 and fs.norm(r.t) <= MU*r.lam+1e-9 and abs(fs.dot(r.n, r.t)) < 1e-9
                for r in rows), "inadmissible seed")


def evaluate(d, mode, system):
    bodies, rows = transfer.original(d)
    project(rows, system, mode)
    return finalize(bodies, rows, mode, SCHEDULE[mode])


def finalize(bodies, rows, mode, schedule="++++"):
    for r in rows:
        r.push(fs.add(fs.mul(r.n, r.lam), r.t))
    for sign in schedule:
        for r in rows if sign == "+" else reversed(rows):
            r.update(MU)
    if mode == "stock":
        require(all(fs.bits(b.v+b.w) == fs.bits(b.native) for b in bodies[1:]) and
                all(fs.bits(r.t+(r.lam,)) == fs.bits(r.native) for r in rows), "stock replay")
    score = fs.measure(bodies, rows, MU)
    v = [val for b in bodies[1:] for val in b.v+b.w]
    return v, {k: score[k] for k in ("tip_speed", "tip_spin", "D", "abs_residual", "cone_error")}


def project_poses(name, cases, answer, modes, pose, *, record_violations=False):
    root, n, _ = rest.FILES[name]
    packets = [f"{root} {n} {len(cases)}"]
    for key, d in cases.items():
        packets.append(rest.pose_input(d, [answer[key][label]["v"] for label in modes]))
    run = subprocess.run([pose], input="\n".join(packets)+"\n", capture_output=True, text=True)
    require(run.returncode == 0, "pose driver: "+run.stderr[-200:])
    lines = iter(run.stdout.splitlines())
    for key in cases:
        for mode in modes:
            r = answer[key][mode]
            result = rest.pose_output(next(lines), r["D"])
            if not record_violations:
                require(result["ratio"] <= 1 and max(result["SAT_m"], result["floor_m"]) <= .025,
                        "travel or overlap: "+str((name, key, mode, result)))
            require("pose" not in r or r["pose"] == result, "stock pose repeat")
            r["pose"] = result
    require(next(lines, None) is None, "trailing record")


def window(answer, first, last, modes=SCHEDULE):
    subset = [r for k, r in answer.items() if first <= k[0] <= last]
    out = {}
    for mode in modes:
        cases = [r[mode] for r in subset]
        out[mode] = dict(A=sum(r["abs_residual"] for r in cases), D=sum(r["D"] for r in cases),
                         positive_D=sum(max(r["D"], 0.) for r in cases),
                         whole=sum(r["pose"]["whole_J"] for r in cases),
                         positive_whole=sum(max(r["pose"]["whole_J"], 0.) for r in cases),
                         lift=sum(r["pose"]["lift_J"] for r in cases),
                         over=sum(r["tip_speed"] >= .05 for r in cases),
                         new_over=sum(r[mode]["tip_speed"] >= .05 > r["stock"]["tip_speed"] for r in subset),
                         max_speed=max(r["tip_speed"] for r in cases),
                         max_spin=max(r["tip_spin"] for r in cases),
                         max_floor_mm=max(r["pose"]["floor_m"] for r in cases)*1000,
                         max_SAT_mm=max(r["pose"]["SAT_m"] for r in cases)*1000,
                         max_cone=max(r["cone_error"] for r in cases))
    return out


def assess(results, mode):
    fail = []
    for key in ("problem", "next"):
        group = results["stack"][key]
        if group[mode]["A"] > .75*group["stock"]["A"]:
            fail.append("A_"+key)
        if group[mode]["positive_D"] > group["stock"]["positive_D"]+1e-9:
            fail.append("positive_D_"+key)
    if results["stack"]["problem"][mode]["D"] > 1e-9:
        fail.append("signed_D")
    for name in ("stack", "five"):
        if results[name]["full"][mode]["new_over"]:
            fail.append(name+"_new_speed")
    return fail


def controls():
    m = np.array([[2., -1.], [-1., 2.]])
    require(np.array_equal(nnqp(m, np.array([1., -1.])), [0., .5]), "active face")
    require(np.array_equal(nnqp(m, np.array([1., 1.])), [0., 0.]), "no compression")
    require(np.array_equal(nnqp(m, np.array([-1., -1.])), [1., 1.]), "two loads")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("pose", type=Path)
    p.add_argument("--audit", type=Path)
    args = p.parse_args()
    controls()
    details, summary = {}, {}
    for name in rest.FILES:
        cases = {k: d for k, d in rest.read(args.directory, name).items() if k[0] >= 116}
        answer = {}
        for key, d in cases.items():
            require(rest.incoming(d)["complete"], "support tree")
            system = world_response(*transfer.original(d))
            answer[key] = {}
            for mode in SCHEDULE:
                v, score = evaluate(d, mode, system)
                answer[key][mode] = {"v": v, **score}
        project_poses(name, cases, answer, tuple(SCHEDULE)[:3], args.pose)
        project_poses(name, cases, answer, ("stock", *tuple(SCHEDULE)[3:]), args.pose)
        details[name] = {"%d.%d"%k: a for k, a in answer.items()}
        summary[name] = dict(full=window(answer, 116, 136), problem=window(answer, 132, 133),
                             next=window(answer, 134, 134))
    raw = json.dumps(details, indent=2, allow_nan=False)+"\n"
    if args.audit:
        args.audit.write_text(raw)
    print(json.dumps(dict(table=sha256(raw.encode()).hexdigest(), failed={
        m: assess(summary, m) for m in SCHEDULE if m != "stock"}, windows=summary),
        indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
