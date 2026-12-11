#!/usr/bin/env python3
"""Attribute the archived tick-34 breach. Only the original compact Worlds step."""
import argparse
from collections import defaultdict
from hashlib import sha256
import json
import math
from pathlib import Path
import subprocess

import numpy as np

import frozen_sweeps as fs
import verify
from verify import require

# First hashes are the ordinary uninstrumented observe.cpp captures.
RECEIPTS = {
    'peak': ('a2ac2b06950a076e6408dae21ad05af98f273f0c98f075d29bb9d962fd369fd7',
             '4e43cf598887e240ec2ea2baeadd04862978ede9f12ee9c13b433a3d49029abb'),
    'solo': ('4572222084c45ef313cee3c04b89c7c14b03ba4dd1554c10dba941aed87da0df',
             '034e426f97213aa13844adf51eabd0f02fae8af5806c2d5965a3f3af8c7dc209'),
}
PHASES = 'BIPQ'  # discovery, integration, two position sweeps
H, VOXEL, EPS = 1/240, .1, 1e-12
PAIR = {'peak': (8, 10), 'solo': (4, 5)}  # compact IDs


def capture(probe, name):
    def run(workers):
        proc = subprocess.run([probe, name, str(workers)], capture_output=True)
        require(proc.returncode == 0, name+' native replay: '+proc.stderr[-500:].decode())
        return proc.stdout, proc.stderr

    trace, taps = run(1)
    require((trace, taps) == run(4), name+' 1/4 workers')
    require(tuple(sha256(b).hexdigest() for b in (trace, taps)) == RECEIPTS[name], name+' hashes')
    trial = verify.Trial(trace.decode('ascii'))
    require([trial.ids[i-1] for i in PAIR[name]] == [137, 173], name+' IDs')
    if name == 'peak':
        bodies, cache = trial.projection(trial.ids, 34)
        require(sha256(''.join(bodies+cache).encode()).hexdigest() == verify.PROJECTIONS[name],
                'original full projection')
    half = len(taps)//2
    require(taps[:half] == taps[half:], name+' reset taps')
    blocks = defaultdict(lambda: defaultdict(list))
    for line in taps[:half].decode('ascii').splitlines():
        tag, t, s, *fields = line.split(',')
        ints = {'F': 3, 'U': 4}.get(tag, 0)  # preserve 64-bit features
        row = tuple(map(int, fields[:ints])) + tuple(map(float, fields[ints:]))
        require(all(map(math.isfinite, row)), 'nonfinite observation')
        blocks[int(t), int(s)][tag].append(row)
    require(list(blocks) == [(t, s) for t in (31, 33, 34) for s in range(4)], 'tap extent')
    for (t, s), data in blocks.items():
        fs.replay_stock(data)  # verify all four sweeps, every impulse and terminal velocity
        require(not data['X'] and len(data['F']) == len(data['L']), 'island scale or anchor count')
        for i, original in enumerate(trial.ids):
            q = data['Q'][i]
            if s == 3:
                end = tuple(map(float, trial.bodies[t, original].split(',')[4:]))
                require(q[2:5]+q[14:]+q[5:11]+(q[1],) == end, 'end pose')
            else:
                require(q == blocks[t, s+1]['B'][i], 'substep continuity')
    return trial, blocks


def side_control(trials, blocks):
    peak, solo = trials['peak'], trials['solo']
    first = next(t for (t, i), row in solo.bodies.items() if row != peak.bodies[t, i])
    require(first == peak.first_load(59, 65) == 31, 'first divergence')
    require(peak.ids[2:4] == [59, 65] and peak.ids[1::2] == solo.ids, 'control mapping')
    for key in blocks['peak']:
        for tag in 'BVQ':
            ten, five = (blocks[name][key][tag] for name in ('peak', 'solo'))
            delta = [i for i, x, y in zip(solo.ids, ten[1::2], five) if x[1:] != y[1:]]
            index = (*key, 'BVQ'.index(tag))
            expected = [] if index < (31, 3, 1) else solo.ids[:-1] if index < (34, 1, 1) else solo.ids
            require(delta == expected, 'control divergence at '+str(index))
    impulses = [sum(j[15] for j in blocks['peak'][31, s]['J'] if j[:2] == (3, 4)) for s in range(4)]
    require(impulses[:3] == [0]*3 and impulses[3] > 0, 'side load')
    return impulses


def native(data, pair):
    for f, j, anchor in zip(data['F'], data['J'], data['L']):
        require(f[:2] == j[:2] == anchor[:2], 'anchor order')
        if f[:2] == pair:
            yield f, j, anchor


def discovery_input(blocks, pair, s):
    data = blocks[34, s]
    fields = []
    for i in pair:
        for tag in PHASES:
            state = data[tag][i-1]
            fields.extend(state[2:5]+state[14:])
        start, terminal, bound = (data[tag][i-1] for tag in 'BVY')
        require(i == start[0] == terminal[0] == bound[0], 'IDs')
        fields.extend(start[5:11]+terminal[5:11]+(start[1], bound[1], bound[3]))
    # No 137/173 rows on 33.3, so the tick-boundary cache for this pair is empty.
    prev = blocks[34, s-1] if s else blocks[33, 3]
    prior = list(native(prev, pair))
    require(s or not prior, 'unexpected tick-boundary contact')
    hints = [(f[2], *a[3:], *f[3:6]) for f, j, a in prior if j[2] <= .05*VOXEL]
    fields.append(len(hints))
    for hint in hints:
        fields.extend(hint)
    return ' '.join(map(str, fields))


def read_discovery(lines, data, pair):
    header, *content = lines.splitlines()
    margin, *counts = header.split()
    count, dup, proposed, replacements, reject_pen, reject_spec = map(int, counts)
    # F: feature, retained, separation, local A/B, normal, post-solve normal
    # velocity, signed depth at I/P/Q. T: direction and proposed source point.
    raw, sources = [], [[], []]
    for line in content:
        tag, key, *values = line.split()
        row = tuple(map(float, values))
        require(all(map(math.isfinite, row)), 'nonfinite discovery')
        if tag == 'T':
            sources[int(key)].append(row)
        else:
            require(tag == 'F' and len(row) == 15, 'raw row')
            raw.append((int(key), *row))
    require(sum(map(len, sources)) == proposed and len({r[0] for r in raw}) == len(raw) == count
            and len({r[2:12] for r in raw}) == count-dup and not replacements, 'reduction accounting')
    expected = sorted((f[2], j[2], *a[3:], *f[3:6], j[19]) for f, j, a in native(data, pair))
    # Its post-pair velocities are terminal when no later pair touches either body.
    require(all(j[:2] <= pair or not set(pair).intersection(j[:2]) for j in data['J'])
            and expected == sorted((r[0], *r[2:13]) for r in raw if r[1]),
            'native selection / post velocity')
    checks = [u for u in data['U'] if u[1:3] == pair]
    require(len(checks) == 2*len(expected), 'correction count')
    require(sorted((u[0], u[3], u[4]) for u in checks) ==
            sorted((i, r[0], -r[13+i]) for r in raw if r[1] for i in (0, 1)), 'I/P anchor transport')
    return dict(raw=raw, sources=sources, margin=float(margin), duplicates=dup,
                rejected_normals=[reject_pen, reject_spec], direct_checks=len(checks)), checks


def discovery_output(lines, data, pair):
    snap, checks = read_discovery(lines, data, pair)
    require(data['J'][-1][:2] == pair and not any(u[-1] for u in checks), 'direct correction')
    return snap


def rotation(state):
    w, x, y, z = state[14:]
    return np.array([[1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)],
                     [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)],
                     [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]])


class Geometry:
    """Exhaustive ordered occupied-box SAT, independent of SDF and row selection."""
    def __init__(self, bodies):
        self.cells = [np.array([c[:3] for c in b['occupied_voxels']]) for b in bodies]
        self.com = [np.array(b['local_com']) for b in bodies]

    def at(self, pair, final=None):
        a, b = frames = list(map(rotation, pair))
        centers = [((cells+.5)*VOXEL-com)@frame.T+state[2:5]
                   for frame, cells, com, state in zip(frames, self.cells, self.com, pair)]
        cross = np.cross(a.T[:, None], b.T).reshape(-1, 3)
        norms = np.linalg.norm(cross, axis=1)
        require(min(norms) > EPS, 'degenerate axes')
        axes = np.vstack((a.T, b.T, cross/norms[:, None]))
        width = VOXEL/2*(np.abs(axes@a).sum(axis=1)+np.abs(axes@b).sum(axis=1))
        relative = centers[1][None, :, :]-centers[0][:, None, :]
        depths = width-np.abs(relative@axes.T)
        score = depths.min(axis=2)
        ij = tuple(map(int, np.unravel_index(np.argmax(score), score.shape)))
        k = int(np.argmin(depths[ij]))
        axis = axes[k]
        if axis@relative[ij] > 0:
            axis = -axis  # B -> A
        result = dict(index=ij, cells=[cells[i].tolist() for cells, i in zip(self.cells, ij)],
                      depth=score[ij], runner=np.partition(score.ravel(), -2)[-2], axis=k, n=axis.tolist(),
                      next_axis=np.sort(depths[ij])[1])
        if final is not None:
            result.update(final_pair_depth=score[final], final_pair_axis=int(np.argmin(depths[final])))
        return result

    def support(self, pair, sat, sources):
        """Locate material points on the winning voxel pair, not new contacts."""
        a, b = frames = list(map(rotation, pair))
        k, n, depth = sat['axis'], np.array(sat['n']), sat['depth']
        require(depth > 0 and min(depth-sat['runner'], sat['next_axis']-depth) > EPS, 'nonunique')
        local = [(np.array(c)+.5)*VOXEL for c in sat['cells']]
        centers = [r@(l-com)+s[2:5] for s, r, l, com in zip(pair, frames, local, self.com)]
        if k >= 6:
            i, j = divmod(k-6, 3)
            u, v = a[:, i], b[:, j]
            da, db = np.sign(-a.T@n)*VOXEL/2, np.sign(b.T@n)*VOXEL/2
            da[i] = db[j] = 0
            d = centers[1]+b@db-centers[0]-a@da-n*depth
            c = u@v
            db[j] = (c*(u@d)-v@d)/(1-c*c)
            da[i] = u@d+c*db[j]
            for cells, cell, delta, free in zip(self.cells, sat['cells'], (da, db), (i, j)):
                require(abs(delta[free]) < VOXEL/2-EPS, 'outside edge')
                # Every other cell incident to this winning edge is empty.
                signs = np.sign(delta).astype(int)
                signs[free] = 0
                for direction in [signs, *(np.eye(3, dtype=int)*signs)]:
                    if direction.any():
                        require(not np.any(np.all(cells == cell+direction, axis=1)), 'buried edge')
        else:
            require(k == 1, 'expected control A.Y face')
            db = np.sign(b.T@n)*VOXEL/2
            da = a.T@(centers[1]+b@db-n*depth-centers[0])
            require(abs(da[1]-VOXEL/2) < EPS and max(abs(da[[0, 2]])) < VOXEL/2, 'face bounds')
        require(np.linalg.norm(centers[1]+b@db-centers[0]-a@da-n*depth) < EPS, 'support closure')
        pts = [local[0]+da, local[1]+db]
        nearest = [min(np.linalg.norm(np.array(s)-p, axis=1)) for p, s in zip(pts, sources)]
        return dict(points=[p.tolist() for p in pts], nearest_B_source=nearest)


def path_bounds(data, pair):
    bounds = []
    for i in pair:
        _, radius, actual, budget = data['Y'][i-1]
        for sweep in (0, 1):
            dp = dr = (0., 0., 0.)
            for d in data['D']:
                for side in (0, 1):
                    if d[0] == sweep and d[1+side] == i:
                        k = 3+3*side
                        dp = fs.add(dp, d[k:k+3])
                        dr = fs.add(dr, d[k+6:k+9])
            actual += fs.norm(dp)+radius*fs.norm(dr)
        bounds.append((actual, budget))
    return bounds


def mm(x):
    return round(1000*x, 6)


def study(name, data, pair, snap, geo, s):
    raw = snap['raw']
    kept = [r for r in raw if r[1]]
    def poses(tag):
        return [data[tag][i-1] for i in pair]
    final = geo.at(poses('Q'))['index']
    sat = {tag: geo.at(poses(tag), final) for tag in PHASES}
    def transported(rows):
        return [max(-r[2] for r in rows), *(max(r[i] for r in rows) for i in (13, 14, 15))]
    all_depths, selected = transported(raw), transported(kept)
    snap.update(sat=sat, path=path_bounds(data, pair), maximum_raw=all_depths, maximum_kept=selected)
    table = dict(SAT_mm=[mm(sat[t]['depth']) for t in PHASES], raw_mm=list(map(mm, all_depths)),
                 kept_mm=list(map(mm, selected)), path_over=[i > b for i, b in snap['path']])
    if s < 3:
        require(all_depths == selected and max(table['SAT_mm']) < 1, 'earlier substep')
        return table
    initial, end = sat['B'], sat['Q']
    require(initial['cells'] == [[0, 4, 1], [0, 0, 1]] and initial['axis'] == 8 and
            initial['final_pair_depth'] < 0 and sat['I']['depth'] > sat['P']['depth'] > end['depth'] and
            all(sat[t]['index'] == final for t in 'IPQ'), 'moving winner')
    for tag in PHASES:
        sat[tag].update(geo.support(poses(tag), sat[tag], snap['sources']))
    require(min(initial['nearest_B_source']) > EPS and selected[0] == all_depths[0] < initial['depth'],
            'discovery support coverage')
    require(not any(table['path_over']) and len(kept) == 4 and all(r[10] < -.999 for r in raw)
            and all(r[2] < 0 <= r[12] for r in kept), 'single -Y bucket / retained rows')
    canonical = {}
    for r in sorted(raw):
        canonical.setdefault(r[2:12], r)  # minimum feature ID among aliases
    unique = list(canonical.values())
    positive = [r for r in unique if r[2] > 0]
    require(len(unique)-len(positive) > 4 and max(r[2] for r in positive) <= .05*VOXEL, 'priority')
    # Was closure already visible at discovery, or only after velocity changes?
    # Check independently reconstructed terminal speeds against the C++ tap.
    def speeds(states):
        values = []
        for i, (body, com) in enumerate(zip(states, geo.com)):
            anchors = np.array([r[3+3*i:6+3*i] for r in raw])
            arms = (anchors-com)@rotation(body).T
            values.append(body[5:8]+np.cross(body[8:11], arms))
        return np.sum((values[0]-values[1])*np.array([r[9:12] for r in raw]), axis=1)
    require(max(abs(speeds(poses('V'))-[r[12] for r in raw])) < EPS, 'post-normal velocity')
    snap['B_vn'] = speeds(poses('B')).tolist()
    entering = {r[0]: v for r, v in zip(raw, snap['B_vn'])}
    # Closed voxel boxes intentionally count anchors on shared cell boundaries.
    centers = (np.array(end['cells']).ravel()+.5)*VOXEL
    incident = [r for r in unique if np.max(np.abs(r[3:9]-centers)) <= VOXEL/2+EPS]
    require(len(incident) == 5 and all(not r[1] and r[2] > 0 and
            max(entering[r[0]], r[12]) < -r[2]/H for r in incident),
            'omitted incoming patch')
    row = max(incident, key=lambda r: r[13])
    va, vb = poses('V')
    linear = fs.dot(fs.sub(va[5:8], vb[5:8]), row[9:12])
    if name == 'peak':
        require(end['axis'] == 8 and min(end['nearest_B_source']) > EPS
                and max(end['runner'], *all_depths) < .025 < end['depth'], 'unique SAT breach')
        require(all(max(entering[r[0]], r[12]) < -r[2]/H for r in positive), 'closing coverage')
    else:
        require(end['axis'] == 1 and end['nearest_B_source'][1] < EPS and end['depth'] < .025
                and np.linalg.norm(np.array(row[6:9])-end['points'][1]) < EPS, 'face control')
    return dict(**table, cells=end['cells'], axis=end['axis'], runner_mm=mm(end['runner']),
                end_pair_at_B_mm=mm(initial['final_pair_depth']), end_pair_at_B_axis=initial['final_pair_axis'],
                B_source_dist_mm={t: list(map(mm, sat[t]['nearest_B_source'])) for t in 'BQ'},
                path_budget_mm=[list(map(mm, p)) for p in snap['path']],
                raw_unique_penetrating_kept=[len(raw), len(unique), len(unique)-len(positive), len(kept)],
                positive_below_B_V_total=[sum(entering[r[0]] < -r[2]/H for r in positive),
                                          sum(r[12] < -r[2]/H for r in positive), len(positive)],
                normal_impulse_Ns=round(sum(j[15] for _, j, _ in native(data, pair)), 6),
                min_kept_vn=round(min(r[12] for r in kept), 6), incident_unique=len(incident),
                example=dict(feature=str(row[0]), gap_mm=mm(row[2]), target=round(-row[2]/H, 6),
                             B_vn=round(entering[row[0]], 6), V_vn=round(row[12], 6), linear=round(linear, 6),
                             angular=round(row[12]-linear, 6), I_mm=mm(row[13]), Q_mm=mm(row[15])))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('probe', type=Path)
    parser.add_argument('geometry', type=Path)
    parser.add_argument('--detail', type=Path)
    args = parser.parse_args()
    archive = verify.references()
    buf = (verify.REPORTS/'cycle6-attempt2-t1-peak-sat.json').read_bytes()
    require(sha256(buf).hexdigest() == '0489a5cfc7e0e4430f1488479c69ca257a2d4408e1abbe8362cf7fbdebd31dd6',
            'archived geometry')
    doc = json.loads(buf)
    bodies = doc['bodies']
    require([b['id'] for b in bodies] == [137, 173] and
            all(b['voxel_size_m'] == VOXEL and b['material_1_density_kg_m3'] == 2400 and
                all(c[3] == 1 for c in b['occupied_voxels']) for b in bodies), 'material')
    geo = Geometry(bodies)
    blocks, trials = {}, {}
    for name in PAIR:
        trials[name], blocks[name] = capture(args.probe.resolve(), name)
    require(trials['peak'].steps[34][6:] == archive[34][6:] == (doc['depth_m'], 137, 173)
            and int(doc['state_hash']) == archive[34].state_hash
            and trials['solo'].steps[34][6:] == (.022103457173993785, 137, 173), 'archived SAT')
    for i, body in zip(PAIR['peak'], bodies):
        q = blocks['peak'][34, 3]['Q'][i-1]
        require(q[1] == body['mass_kg'] and list(q[2:11]) == body['position_com']+body['linear_velocity']+
                body['angular_velocity'] and list(q[14:]) == body['orientation_wxyz'], 'peak body')
    side = side_control(trials, blocks)
    # Only now, after both replays and resets have exited, query the saved B
    # poses in the separate discovery-only process. There is no feedback path.
    keys = [(name, s) for name in PAIR for s in range(4)]
    inputs = [discovery_input(blocks[name], PAIR[name], s) for name, s in keys]
    output = subprocess.check_output([args.geometry.resolve()], text=True,
                                     input=str(len(inputs))+'\n'+'\n'.join(inputs)+'\n')
    chunks = output.split('R ')
    require(not chunks[0] and len(chunks) == 1+len(keys), 'external discovery count')
    summary, detail = {}, {}
    for (name, s), lines in zip(keys, chunks[1:]):
        key = f'{name} 34.{s}'
        data = blocks[name][34, s]
        detail[key] = snap = discovery_output(lines, data, PAIR[name])
        summary[key] = study(name, data, PAIR[name], snap, geo, s)
        if s == 3:
            require(abs(snap['sat']['Q']['depth']-trials[name].steps[34].oracle_max_overlap_m) < EPS,
                    'independent SAT')
    if args.detail:
        with args.detail.open('x') as stream:
            json.dump(detail, stream, allow_nan=False, sort_keys=True)
            stream.write('\n')
    print(json.dumps(dict(strict_gate='FAIL', compact_reset_workers='exact', stock_substeps=24,
                          side_59_65_Ns=side, phases=PHASES, samples=summary), indent=2, allow_nan=False))


if __name__ == '__main__':
    main()
