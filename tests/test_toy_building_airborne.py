"""Replay the published connected frame with a second edit during free fall."""
from itertools import combinations
import json
import math
from pathlib import Path
import subprocess
import sys

if not __debug__:
    raise RuntimeError("This acceptance check requires Python assertions.")

CLI, EXAMPLES = map(Path, sys.argv[1:])
UPPER, LOWER, TRIM = (9, 20, 2), (4, 10, 2), (4, 11, 1)
UPPER_B, LOWER_B = (14, 20, 2), (9, 10, 2)
EDGE = .1


def dot(a, b):
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]


def cross(a, b):
    return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])


def cubes(body, cells):
    # Reconstruct from the native grid transform and packed mask, not COM.
    w, x, y, z = body["orientation"]
    assert abs(w*w+x*x+y*y+z*z-1) < 1e-10 and body["edge"] == EDGE
    axes = ((1-2*(y*y+z*z), 2*(x*y+w*z), 2*(x*z-w*y)),
            (2*(x*y-w*z), 1-2*(x*x+z*z), 2*(y*z+w*x)),
            (2*(x*z+w*y), 2*(y*z-w*x), 1-2*(x*x+y*y)))
    origin = body["grid_position"]
    rows = tuple(zip(*axes))
    centers = []
    for p in cells:
        q = tuple((v+.5)*EDGE for v in p)
        centers.append(tuple(c+dot(row, q) for c, row in zip(origin, rows)))
    floor_y = min(p[1] for p in centers) - EDGE/2 * sum(abs(a[1]) for a in axes)
    return axes, centers, floor_y


def penetration(left, right):
    # Exact occupied-cube SAT at the sampled pose, including dynamic/spine.
    a, cells_a, _ = left
    b, cells_b, _ = right
    planes = []
    for axis in a + b + tuple(cross(i, j) for i in a for j in b):
        length = math.hypot(*axis)
        if length:
            n = tuple(x/length for x in axis)
            planes.append((n, EDGE/2 * sum(abs(dot(n, u)) for u in a+b)))
    worst = 0.
    reach = 1.8 * EDGE  # conservative center-distance cull, greater than sqrt(3)*edge
    for x, y, z in cells_a:
        for u, v, w in cells_b:
            if abs(x-u) > reach or abs(y-v) > reach or abs(z-w) > reach:
                continue
            delta = (x-u, y-v, z-w)
            depth = min(r-abs(dot(n, delta)) for n, r in planes)
            worst = max(worst, depth)
    return worst


def run(trim):
    scene = EXAMPLES / ("toy-building-airborne-trim.voxreplay" if trim else "toy-building-airborne.voxreplay")
    def invoke(workers):
        return subprocess.run([CLI, scene, "--threads", str(workers)], capture_output=True, check=True).stdout
    raw = invoke(1)
    assert raw == invoke(4)
    header, initial, *events, end = map(json.loads, raw.splitlines())
    assert header["scene"] == "toy-building-v1" and header["gravity"] == [0, -9.81, 0]
    assert header["fixed_dt_s"] == 1/60 and initial["source"]["cells"] == 900
    steps = [r for r in events if r["event"] == "step"]
    cuts = [r for r in events if r["event"] == "cut"]
    assert len(steps) == 540 and end["reset_verified"] and end["state_hash"] == steps[-1]["state_hash"]
    assert [(c["source_tick"], tuple(c["cell"]), c["released"]) for c in cuts] == [
        (30, UPPER, []), (48, TRIM if trim else LOWER, [])]
    for c in cuts:
        t = c["source_tick"]
        assert c["before_source_cells"] == c["after_source_cells"] + 1
        assert steps[t-1]["state_hash"] == c["before_hash"] != c["after_hash"] == steps[t]["before_hash"]

    source = initial["source"]
    fixed = {(x, y, z): p for x, y, z, p in source["voxels"]}
    assert len(fixed) == 900
    masks = {1: source["mask_hash"]}
    grids = {1: cubes(source, fixed)}
    payloads, poses = {}, {}
    received = False
    peaks = {"floor": 0., "retained": 0., "dynamic": 0., "solver": 0.}
    for t, row in enumerate(steps):
        assert row["source_tick"] == t and row["tick"] == t+1
        source = row["source"]
        loads = {tuple(l["cell"]): abs(l["signed_load"]) for l in row["graph"]["links"]}
        expected = {}
        if t < 30:
            expected.update({UPPER: 5886, UPPER_B: 11772})
        elif t == 30:
            expected[UPPER_B] = 17658
        if t < 48 or trim:
            expected.update({LOWER: 5886, LOWER_B: 11772})
        elif t == 48:
            expected[LOWER_B] = 17658
        assert loads == expected and row["graph"]["rooted_reaction"] == sum(expected.values())
        if t == 30 or (t == 48 and not trim):
            a, b, child, origin = ((UPPER, UPPER_B, 2, (8, 20, 3)) if t == 30 else
                                   (LOWER, LOWER_B, 3, (3, 10, 3)))
            assert tuple(row["automatic_cut"]) == b and row["released"] == [child]
            assert fixed.pop(a) == fixed.pop(b) == 0x801
            piece = row["dynamic"][-1]
            payload = {(x, y, z): p for x, y, z, p in piece["voxels"]}
            assert piece["id"] == child and len(payload) == piece["cells"] == 96
            for p, packed in payload.items():
                assert fixed.pop(tuple(x+y for x, y in zip(p, origin))) == packed
            masks[child] = piece["mask_hash"]
            payloads[child] = payload
        else:
            assert row["automatic_cut"] is None and not row["released"]
            if t == 48:
                del fixed[TRIM]
        if t in (30, 48):
            assert fixed == {(x, y, z): p for x, y, z, p in source["voxels"]}
            masks[1] = source["mask_hash"]
            grids[1] = cubes(source, fixed)
        assert source["mask_hash"] == masks[1] and source["cells"] == len(fixed)
        assert math.hypot(*source["grid_position"]) < 1e-12 and source["orientation"] == [1, 0, 0, 0]
        assert [b["id"] for b in row["dynamic"]] == list(payloads)
        assert 0 <= row["max_penetration"] < .025
        peaks["solver"] = max(peaks["solver"], row["max_penetration"])
        changed = t in (30, 48)
        for body in row["dynamic"]:
            key = body["id"]
            assert body["mask_hash"] == masks[key] and body["cells"] == 96
            pose = (body["grid_position"], body["orientation"])
            if poses.get(key) != pose:
                poses[key] = pose
                grids[key] = cubes(body, payloads[key])
                changed = True
        if changed:
            for i, j in combinations(grids, 2):
                kind = "retained" if i == 1 else "dynamic"
                peaks[kind] = max(peaks[kind], penetration(grids[i], grids[j]))
                peaks["floor"] = max(peaks["floor"], -grids[j][2])
        if row["dynamic_impulse_pairs"] and not received:
            received = True
            assert min(grids[2][2], grids[3][2]) > .8 and peaks["retained"] == 0.
    assert max(peaks.values()) < .025
    assert received != trim and len(fixed) == (801 if trim else 704)
    rest = 1 + max(r["tick"] for r in steps if any(not b["sleeping"] for b in r["dynamic"]))
    assert rest <= 451 and all(r["dynamic"] == steps[-1]["dynamic"] for r in steps[rest-1:])
    print(scene.name, "stable_since", rest, "peak_metres", peaks)
    return steps


flight, held = run(False), run(True)
assert flight[:48] == held[:48]
assert all(not r["dynamic_impulse_pairs"] and not r["dynamic_contact_pairs"] for r in held)
contact = next(i for i, r in enumerate(flight) if r["dynamic_contact_pairs"])
impact = next(i for i, r in enumerate(flight) if r["dynamic_impulse_pairs"])
assert 48 < contact <= impact and flight[impact]["dynamic_impulse_pairs"] == 1
# The decks have an initial surface gap of 0.8 m. Equal accelerations after
# the second edit leave the upper deck closing at its 18-tick head start.
lead = (48 - 30)*4
gap = .8 - 9.81*lead*(lead+1)/(2*240**2)
assert impact + 1 == 48 + math.ceil(60*gap/(9.81*lead/240))
# Before the impulse both pieces are genuinely descending under gravity, not
# merely waiting for a sleep timer. No prescribed launch velocity or wake.
for row in flight[30:impact]:
    for b, release, initial_y in zip(row["dynamic"], (30, 48), (2.1, 1.1)):
        n = 4*(row["tick"]-release)
        assert not b["sleeping"] and math.dist(b["velocity"], (0, -9.81*n/240, 0)) < 1e-10
        assert abs(b["com"][1] - (initial_y - 9.81*n*(n+1)/(2*240**2))) < 1e-10
before, after = (r["dynamic"] for r in flight[impact-1:impact+1])
assert all(b["velocity"][1] < -1 and not b["sleeping"] for b in before+after)
# Equal mass: remove the gravity increment, then the changes must cancel.
kicks = [[v-u-g/60 for u, v, g in zip(a["velocity"], b["velocity"], (0, -9.81, 0))]
         for a, b in zip(before, after)]
assert kicks[0][0] > .1 and kicks[0][1] > .1 and math.dist(kicks[0], [-v for v in kicks[1]]) < 1e-10
assert math.dist(flight[-1]["dynamic"][0]["com"], held[-1]["dynamic"][0]["com"]) > .1
print("PASS: first dynamic contact", contact+1, "first positive impulse", impact+1, "gravity-corrected dv", kicks)
