#!/usr/bin/env python3
"""Close the frozen six-vs-five column work ledger. Python standard library only."""
import argparse
import csv
import hashlib
import json
import math
import subprocess
from collections import Counter, defaultdict, namedtuple
from pathlib import Path

from verify import Trial, require

# Native stdout SHA-256 before instrumentation (all 360 frames, including
# original IDs, whole-World hashes, poses, quiet timers, SAT and cache sums).
NATIVE = {
    "stack": "a16316741782761a14651bb694ee69a5253ba659fe7573055caa9083aff6b833",
    "five": "400bacf74ea1f503a768f3eb28880292eb7a606373206e92870f5b0ca1b14dd9",
}
State = namedtuple("State", "mass p v w L q")
ZERO = (0., 0., 0.)
H = 1/240
G = 9.81


def add(a, b): return tuple(x+y for x, y in zip(a, b))
def sub(a, b): return tuple(x-y for x, y in zip(a, b))
def mul(a, s): return tuple(x*s for x in a)
def dot(a, b): return sum(x*y for x, y in zip(a, b))
def arc(a): return math.sqrt(dot(a, a))
def cross(a, b):
    x, y, z = a
    i, j, k = b
    return y*k-z*j, z*i-x*k, x*j-y*i


def spin(b): return dot(b.w, b.L)/2
def horizontal(b): return b.mass*(b.v[0]**2+b.v[2]**2)/2
def kinetic(b): return b.mass*dot(b.v, b.v)/2 + spin(b)


def rotate(q, angle):
    # Reconstruct the committed orientation from the recorded world increment.
    length = arc(angle)
    a = math.cos(length/2)
    b = mul(angle, math.sin(length/2)/length if length else .5)
    v = add(add(mul(q[1:], a), mul(b, q[0])), cross(b, q[1:]))
    return (a*q[0] - dot(b, q[1:]), *v)


def substep(lines, n, errors):
    """Each block starts before gravity and ends after both position sweeps."""
    values = Counter(correction_rows=0, floor_lift=0.0)
    states = defaultdict(dict)
    impulses, torques, translation, rotation = (defaultdict(lambda: ZERO) for _ in range(4))
    ordered_pairs = []
    tip_tangent = ZERO
    sweeps = []

    def at_contact(i, arm):
        if not i:
            return ZERO
        b = states['V'][i]
        return add(b.v, cross(b.w, arm))

    for tag, *fields in lines:
        f = tuple(map(float, fields))
        require(all(map(math.isfinite, f)), "nonfinite observation")
        if len(tag) == 1 and tag in "BGVIPQ":
            require(int(f[0]) not in states[tag], "duplicate phase observation")
            states[tag][int(f[0])] = State(f[1], f[2:5], f[5:8], f[8:11], f[11:14], f[14:])
        elif tag == "W":
            sweeps.append(int(f[0]))
            values["N_sweep_"+str(int(f[0])+1)] = f[1]
            values["T_sweep_"+str(int(f[0])+1)] = f[2]
        elif tag == "J":
            a, b = map(int, fields[:2])
            require(b == a+1, "unexpected nonadjacent contact")
            ordered_pairs.append(b)
            ra, rb, jn, jt = f[3:6], f[6:9], f[9:12], f[12:15]
            lam, target, own, friction, pair = f[15:]
            require(lam >= 0 and lam*target == 0, "nonzero loaded target")
            require(abs(arc(jn)-lam) < 1e-9 and abs(dot(jn, jt)) < 1e-9, "normal/tangent split")
            relative = sub(at_contact(a, ra), at_contact(b, rb))
            normal = dot(jn, relative)
            values['N'] += normal
            values['T'] += dot(jt, relative)
            values['N_own'] += lam*own
            values['N_after_friction'] += lam*friction
            values['N_pair_end'] += lam*pair
            values['N_later_pairs'] += normal-lam*pair
            if b <= 2:
                values['N_later_on_bottom_two'] += normal-lam*pair
            if lam:
                values['loaded_rows'] += 1
                errors['own_speed_m_s'] = max(errors['own_speed_m_s'], abs(own-target))
            j = add(jn, jt)
            for i, r, sign in [(a, ra, 1), (b, rb, -1)]:
                if not i:
                    continue
                impulses[i] = add(impulses[i], mul(j, sign))
                torques[i] = add(torques[i], mul(cross(r, j), sign))
                if b != n:
                    continue
                g, v = states['G'][i], states['V'][i]
                mid_v = mul(add(g.v, v.v), .5*sign)
                mid_w = mul(add(g.w, v.w), .5*sign)
                values['tip_pair_midpoint'] += dot(mid_v, j) + dot(mid_w, cross(r, j))
                if i == n:
                    tip_tangent = add(tip_tangent, mul(jt, sign))
                    for key, impulse in [('N', jn), ('T', jt)]:
                        values['tip_horizontal_'+key] += mid_v[0]*impulse[0]+mid_v[2]*impulse[2]
                        values['tip_spin_'+key] += dot(mid_w, cross(r, impulse))
        elif tag == "D":
            k, a, b = map(int, fields[:3])
            values['correction_rows'] += 1
            if not a:
                values['floor_lift'] += G*states['I'][b].mass*f[7]
            for i, start in [(a, 3), (b, 6)]:
                translation[k, i] = add(translation[k, i], f[start:start+3])
                rotation[k, i] = add(rotation[k, i], f[start+6:start+9])
        else:
            raise ValueError("unexpected row or scaled correction: "+tag)

    require(sweeps == [0, 1, 2, 3] and
            ordered_pairs == [i for i in range(1, n+1) for _ in range(4)], "sweeps, row order or count")
    require(all(len(states[tag]) == n for tag in "BGVIPQ"), "incomplete body trace")
    for i in range(1, n+1):
        b, g, v, x, p, q = (states[tag][i] for tag in "BGVIPQ")
        m = b.mass
        require(b.q == g.q == v.q and b.p == g.p == v.p and b.L == g.L and b.w == g.w and
                g.v == add(b.v, (0, -G*H, 0)) and x.v == p.v == q.v == v.v and x.w == p.w == q.w,
                "phase ordering")
        errors['linear_Ns'] = max(errors['linear_Ns'], arc(sub(mul(sub(v.v, g.v), m), impulses[i])))
        errors['angular_Nms'] = max(errors['angular_Nms'], arc(sub(sub(v.L, g.L), torques[i])),
                                    arc(sub(x.L, v.L)))
        for start, end, shift, angle in [(v, x, mul(v.v, H), mul(v.w, H)),
                                         (x, p, translation[0, i], rotation[0, i]),
                                         (p, q, translation[1, i], rotation[1, i])]:
            errors['position_m'] = max(errors['position_m'], arc(sub(add(start.p, shift), end.p)))
            errors['orientation'] = max(errors['orientation'], arc(sub(rotate(start.q, angle), end.q)))
        # Work of final accumulated impulses at post-solve velocity, minus
        # the nonnegative quadratic increment. Gravity cancels integrated U.
        dv, dw, dL = sub(v.v, b.v), sub(v.w, b.w), sub(v.L, b.L)
        cost = (m*dot(dv, dv) + dot(dw, dL))/2
        contact = dot(impulses[i], v.v) + dot(torques[i], v.w)
        remap = spin(x)-spin(v)
        correction = m*G*(q.p[1]-x.p[1]) + spin(q)-spin(x)
        delta = kinetic(q)-kinetic(b) + m*G*(q.p[1]-b.p[1])
        errors['body_J'] = max(errors['body_J'], abs(delta-(contact-cost+remap+correction)))
        values.update(dict(delta_E=delta, cost=cost, remap=remap, correction=correction,
                           correction_spin=spin(q)-spin(x)))
        if i == n:
            values.update(dict(tip_horizontal=horizontal(q)-horizontal(b), tip_spin=spin(v)-spin(g),
                               tip_integration_rad=arc(v.w)*H,
                               tip_correction_rad=arc(rotation[0, i])+arc(rotation[1, i])))
    e = values
    errors['stack_J'] = max(errors['stack_J'], abs(e['delta_E'] -
                            (e['N']+e['T']-e['cost']+e['remap']+e['correction'])))
    errors['components_J'] = max(errors['components_J'], abs(e['N_sweep_4']-e['N']),
        abs(e['T_sweep_4']-e['T']), abs(e['tip_horizontal']-e['tip_horizontal_N']-e['tip_horizontal_T']),
        abs(e['tip_spin']-e['tip_spin_N']-e['tip_spin_T']),
        abs(e['correction']-e['floor_lift']-e['correction_spin']))
    # Accounting subtraction at the recorded state, NOT a friction-off solve.
    tip = states['Q'][n]
    speeds = (arc(tip.v), arc(sub(tip.v, mul(tip_tangent, 1/tip.mass))))
    return values, states['B'], states['Q'], speeds


def check(exe, name):
    def run(threads):
        p = subprocess.run([exe, name, str(threads)], capture_output=True, check=True)
        require(hashlib.sha256(p.stdout).hexdigest() == NATIVE[name], name+" native trace")
        lines = p.stderr.decode('ascii').splitlines()
        half = len(lines)//2
        require(lines[:half] == lines[half:], name+" reset work")
        return Trial(p.stdout.decode('ascii')), lines[:half]

    original, trace = run(1)
    require(trace == run(4)[1], name+" work across workers")
    if name == "stack":
        require(all(original.pose(t, i).timer > 0 for t in range(116, 133) for i in original.ids)
                and [i for i in original.ids if not original.pose(133, i).timer] == [205], "quiet interval")
    groups = defaultdict(list)
    for tag, t, s, *row in csv.reader(trace):
        groups[int(t), int(s)].append((tag, *row))
    require(list(groups) == [(t, s) for t in range(116, 134) for s in range(4)], "substeps")
    errors, rows, prior, speeds = Counter(), {}, None, []
    for (t, s), block in groups.items():
        totals, begin, end, speed = substep(block, len(original.ids), errors)
        if t == 133:
            speeds.append(speed)
        require(not prior or prior == begin, "state discontinuity")
        if s in (0, 3):
            boundary, frame = (begin, t-1) if s == 0 else (end, t)
            for i, body in enumerate(original.ids, 1):
                snapshot = boundary[i]
                native = tuple(map(float, original.bodies[frame, body].split(",")))
                require((*snapshot.p, *snapshot.q, *snapshot.v, *snapshot.w, snapshot.mass) == native[4:],
                        f"native tick boundary {frame}/{body}")
        prior = end
        rows[t, s] = totals
    require(all(math.isfinite(x) and x < 1e-9 for x in errors.values()), str(errors))

    def window(first, last=133):
        subtotal = Counter()
        for (t, _), row in rows.items():
            if first <= t <= last:
                subtotal.update(row)
        return {k: round(v, 12) for k, v in sorted(subtotal.items())}

    return dict(max_errors=errors, tip_speed_133_m_s=[v[0] for v in speeds],
                tip_speed_minus_this_substep_tangent_133_m_s=[v[1] for v in speeds],
                ticks_116_133=window(116), end116_to_end133=window(117),
                ticks_132_133=window(132), tick_133=window(133)), rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("observer", type=Path)
    parser.add_argument("--csv", type=Path, help="write a new per-substep ledger")
    args = parser.parse_args()
    results = {}
    records = []
    for name in NATIVE:
        results[name], rows = check(args.observer.resolve(), name)
        records.extend(dict(case=name, tick=t, substep=s, **row) for (t, s), row in rows.items())
    if args.csv:
        with args.csv.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=sorted(set().union(*(r.keys() for r in records))),
                                    restval=0)
            writer.writeheader()
            writer.writerows(records)
    print(json.dumps(results, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
