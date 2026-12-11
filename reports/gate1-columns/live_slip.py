#!/usr/bin/env python3
"""Falsify terminal-slip coupling at a single native fork. Test executable only."""
import argparse
from collections import defaultdict
import csv
import hashlib
import json
import math
from pathlib import Path
import subprocess

import coupled_slip as cs
import frozen_sweeps as fs
import work_ledger as work
from verify import Trial, require

# Through t141 inclusive, extracted before proposing this test from the
# original 360-frame work_ledger.NATIVE recordings. H includes full World hashes.
NATIVE = {
    'stack': 'be84c155cfde70a44686134c59af5958bcbcdbc9c76bddf437224f407f945876',
    'five': '639aa80aebedbddd1abcacd23da2696c1c0bca70bbdbdc7eac5ec37a9980c77c',
}
# Stock ticks 133–136 from the prior hash-checked offline observer.
NATIVE_ROWS = {
    'stack': 'e14c9512e5c101dc17da3a4a12ac045ec9a482ada98a5646bd6a53a13e0c5ab5',
    'five': '80776c764dcfd7aa3ff4f30caad8c945467ae116d925dde0ec5daf0627264fc3',
}
TICKS = range(133, 142)
PREDICATES = ('speed', 'spin', 'shift_rate', 'turn_rate', 'retained_depth',
              'discovery_depth', 'envelope', 'supported')


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def parse(lines):
    data = defaultdict(list)
    for line in lines:
        tag, _, _, *fields = line.decode('ascii').strip().split(',')
        values = (tuple(map(int, fields[:3]))+tuple(map(float, fields[3:]))
                  if tag == 'F' else tuple(map(float, fields)))
        require(all(map(math.isfinite, values)), 'nonfinite observation')
        data[tag].append(values)
    return data


def answer(data, test):
    count, asleep = data['?'][0]
    require(count == len(data['F']) == len(data['J']), 'row count')
    if asleep:
        require(not count and asleep == len(data['B']) and
                data['B'] == data['G'] == data['V'], 'unsupported partial sleep')
        return b'', [], dict(D=0., N=0., T=0., cost=0., attempts=0, idle=True)
    bodies, rows, mu, _ = fs.replay_stock(data)
    attempts, converged, reply = 0, True, []
    if test and count:
        # Solve the just-discovered problem (including any speculative targets).
        w, offset, seed = cs.problem(bodies, rows, data)
        solution, attempts, converged = cs.solve(w, offset, seed, mu)
        bodies = [fs.Body(m, data) for m in data['M']]
        rows = [fs.Row(f, j, bodies) for f, j in zip(data['F'], data['J'])]
        for i, r in enumerate(rows):
            r.lam, x, y = map(float, solution[3*i:3*i+3])
            r.t = fs.add(fs.mul(r.t1, x), fs.mul(r.t2, y))
            r.push(fs.add(fs.mul(r.n, r.lam), r.t))
            reply.append(' '.join(map(str, (data['F'][i][2], r.lam, *r.t)))+'\n')
        actual = [fs.dot(r.relative(), axis) for r in rows for axis in (r.n, r.t1, r.t2)]
        actual[::3] = [v-r.target for v, r in zip(actual[::3], rows)]
        require(max(abs(w@solution+offset-actual)) < 1e-10, 'coupled response')
    metrics = cs.observations(bodies, rows, mu, attempts, converged)
    metrics.update(idle=False, nonzero_targets=sum(r.target != 0 for r in rows))
    if test:
        require(cs.physical(metrics), 'inadmissible live reaction: '+str(metrics))
    return ''.join(reply).encode(), bodies, metrics


def capture(exe, name, threads, directory):
    stem = directory/f'{name}-{threads}'
    with stem.with_suffix('.trace').open('xb') as native, stem.with_suffix('.rows').open('xb') as raw:
        with subprocess.Popen([exe, name, str(threads)], stdin=subprocess.PIPE, stdout=native,
                              stderr=subprocess.PIPE) as proc:
            branch, pending = 0, []
            try:
                for line in proc.stderr:
                    raw.write(line)
                    tag = line.split(b',', 1)[0]
                    if tag == b'R':
                        branch = int(line.split(b',')[1])
                    if tag == b'B' and not pending:
                        pending = [line]
                    elif pending:
                        pending.append(line)
                    if tag == b'?':
                        if branch >= 3:
                            reply, _, _ = answer(parse(pending), True)
                            proc.stdin.write(reply)
                            proc.stdin.flush()
                        pending = []
            finally:
                proc.stdin.close()
            require(proc.wait() == 0, f'{name}-{threads} probe failed; see {stem}.rows')


def split(raw):
    parts = [[]]
    fork = None
    for line in raw.splitlines(keepends=True):
        if line.startswith(b'R,'):
            _, index, value = line.split(b',')
            require(int(index) == len(parts) and (not fork or int(value) == fork), 'fork order / hash')
            fork = int(value)
            parts.append([])
        else:
            parts[-1].append(line)
    require(len(parts) == 5 and parts[1] == parts[2] and parts[3] == parts[4], 'reset equality')
    return fork, [b''.join(part) for part in parts]


def phases(data, trial, t, s, bodies, values):
    state = {}
    for tag in 'BAIQ':
        state[tag] = [work.State(r[1], r[2:5], r[5:8], r[8:11], r[11:14], r[14:]) for r in data[tag]]
        require(len(state[tag]) == len(trial.ids), 'phase coverage')
    if values['idle']:
        require(state['B'] == state['A'] == state['I'] == state['Q'], 'sleeping movement')
    else:
        require(all(fs.bits(b.v+b.w) == fs.bits(a.v+a.w) for b, a in zip(bodies[1:], state['A'])),
                'native application of total impulses')
    # Internal equal/opposite translations cannot change the total
    # gravitational potential. Check this independently against floor rows.
    require(not data['X'], 're-audit scaled position rows')
    floor = [r for r in data['D'] if not r[1]]
    lift = sum(fs.G*state['B'][int(r[2])-1].mass*r[7] for r in floor)
    potential = remap = position = sleep = direct = 0.
    for i, b, a, x, q in zip(trial.ids, state['B'], state['A'], state['I'], state['Q']):
        require(b.p == a.p and b.q == a.q and x.v == q.v == a.v and x.w == q.w, 'phase order')
        require(fs.add(b.p, fs.mul(a.v, fs.H)) == x.p, 'integration')
        remap += work.spin(x)-work.spin(a)
        potential += b.mass*fs.G*(q.p[1]-x.p[1])
        position += work.spin(q)-work.spin(x)+b.mass*fs.G*(q.p[1]-x.p[1])
        end_k = work.kinetic(q)
        if s == 3:
            end = trial.pose(t, i)
            require(list(q.p) == end.p, 'end position')
            if end.sleeping:
                require(end.v == end.w == [0., 0., 0.], 'sleep velocities')
                sleep -= end_k
                end_k = 0.
            else:
                require((list(q.v), list(q.w)) == (end.v, end.w), 'end velocities')
        direct += end_k-work.kinetic(b)+b.mass*fs.G*(q.p[1]-b.p[1])
    error = abs(direct-(values['D']+remap+position+sleep))
    require(error < 1e-9, 'integrated energy ledger')
    require(abs(lift-potential) < 1e-9, 'position lift vs measured potential')
    values.update(remap=remap, position=position, floor_lift=lift, floor_rows=len(floor),
                  sleep=sleep, delta_E=direct, closure=error)
    return state


def audit(trial, raw, test):
    blocks, flags, totals = defaultdict(list), defaultdict(list), {}
    for line in raw.splitlines(keepends=True):
        tag, t, sub, *rest = line.strip().split(b',')
        t, sub = int(t), int(sub) if tag != b'T' else float(sub)
        if tag == b'S':
            flags[t].append((sub, *map(float, rest)))
        elif tag == b'T':
            totals[t] = (sub, *map(float, rest))
        else:
            blocks[t, sub].append(line)
    require(list(blocks) == [(t, s) for t in TICKS for s in range(4)], 'recording window')
    require(list(totals) == list(flags) == list(TICKS), 'tick coverage')
    substeps, predicates, geometry, before_sleep = [], [], [], {}
    previous = None
    for (t, s), lines in blocks.items():
        data = parse(lines)
        _, bodies, values = answer(data, test)
        state = phases(data, trial, t, s, bodies, values)
        if not s:
            for i, b in zip(trial.ids, state['B']):
                prev = tuple(map(float, trial.bodies[t-1, i].split(',')))
                require((*b.p, *b.q, *b.v, *b.w, b.mass) == prev[4:], 'native tick input')
        else:
            require(previous == state['B'], 'propagated substep')
        previous = state['Q']
        if s == 3:
            before_sleep[t] = previous
        rows = [(f[:6], j[2:9]) for f, j in zip(data['F'], data['J'])]
        geometry.append(digest(repr(rows).encode()))
        substeps.append(dict(tick=t, substep=s, rows=len(rows), **values))
    for t in TICKS:
        require([row[0] for row in flags[t]] == list(range(1, len(trial.ids)+1)), 'predicate coverage')
        floor, depth, discoveries, ccd, envelope, scales = totals[t]
        require(discoveries == 4 and ccd == 0, 'native motion/discovery guard')
        step = trial.steps[t]
        require(step.total_contact_rows == sum(x['rows'] for x in substeps if x['tick'] == t), 'row accounting')
        for row in flags[t]:
            j, v, w, shift, turn, final, found, valid, support, quiet, asleep, timer, root = row
            i = trial.ids[j-1]
            tests = (v < .05, w < .05, shift < .05, turn < .05, final <= .003, found <= .003,
                     bool(valid), bool(support))
            q = before_sleep[t][j-1]
            require(abs(v-fs.norm(q.v)) < 1e-12 and abs(w-fs.norm(q.w)) < 1e-12,
                    'pre-sleep velocity predicates')
            prev, now = trial.pose(t-1, i), trial.pose(t, i)
            require(quiet == all(tests) and asleep == prev.sleeping and timer == prev.timer, 'quiet input')
            require(now.timer == (timer + (0 if asleep else 1/60) if quiet else 0), 'quiet timer')
            require(root == 1, 'column no longer one island')
            failures = [k for k, ok in zip(PREDICATES, tests) if not ok]
            predicates.append(dict(tick=t, body=i, **dict(zip(PREDICATES, row[1:9])),
                                   failed='+'.join(failures), timer=now.timer, asleep=now.sleeping,
                                   island=int(root), sat=step.oracle_max_overlap_m, floor=floor,
                                   solver=depth, envelope_events=int(envelope), scale_events=int(scales)))
        # In these columns the one connected island sleeps as a unit.
        poses = [trial.pose(t, i) for i in trial.ids]
        ready = min(p.timer for p in poses) >= .4
        require(all(p.sleeping == ready for p in poses) and step.sleeping == sum(p.sleeping for p in poses),
                'native island quiet-time test')
    return substeps, predicates, geometry


def summary(trial, steps, flags):
    failures = [dict(tick=x['tick'], body=x['body'], failed=x['failed']) for x in flags if x['failed']]
    sleeping = [t for t in TICKS if trial.steps[t].sleeping == len(trial.ids)]
    energy = {k: sum(x[k] for x in steps) for k in ('N', 'T', 'cost', 'D', 'remap', 'position', 'floor_lift', 'sleep', 'delta_E')}
    maxima = {k: max(x.get(k, 0.) for x in steps) for k in
              ('closure', 'max_velocity_error', 'slip_error', 'cone_error', 'positive_row_T', 'attempts')}
    peaks = {k: max(x[k] for x in flags) for k in ('sat', 'floor', 'solver', 'envelope_events')}
    return dict(end_hash=trial.steps[141].state_hash, first_sleep=min(sleeping, default=None),
                failures=failures, sleeping_by_tick=[trial.steps[t].sleeping for t in TICKS],
                substeps=len(steps), idle=sum(x['idle'] for x in steps), rows=sum(x['rows'] for x in steps),
                nonzero_targets=sum(x.get('nonzero_targets', 0) for x in steps),
                positive_D=sum(x['D'] > 1e-9 for x in steps), positive_total=sum(x['delta_E'] > 1e-9 for x in steps),
                floor_corrections=sum(x['floor_rows'] for x in steps),
                energy=energy, maxima=maxima, peaks=peaks,
                tip_speed=[x['speed'] for x in flags if x['body'] == trial.ids[-1]])


def verify(directory, name, tables):
    def read(threads, ext):
        return (directory/f'{name}-{threads}.{ext}').read_bytes()
    native, raw = read(1, 'trace'), read(1, 'rows')
    require(native == read(4, 'trace') and raw == read(4, 'rows'), 'worker equality')
    fork, output = split(native)
    fork2, details = split(raw)
    require(fork == fork2 and not details[0], 'fork marker')
    require(digest(output[0]+output[1]) == NATIVE[name], 'original 141-frame trace')
    stock = b''.join(r for r in details[1].splitlines(keepends=True)
                     if r[:1] not in (b'?', b'A', b'S', b'T') and int(r.split(b',', 2)[1]) <= 136)
    require(digest(stock) == NATIVE_ROWS[name], 'prior stock solver inputs and outputs')
    require(details[1].split(b'?,', 1)[0] == details[3].split(b'?,', 1)[0], 'first substep inputs')
    report, geometry = dict(fork_hash=fork, trace_sha256=digest(native), rows_sha256=digest(raw)), []
    for label, index in [('stock', 1), ('slip', 3)]:
        trial = Trial((output[0]+output[index]).decode('ascii'))
        require(trial.steps[132].state_hash == fork and len(trial.steps) == 141, 'full state fork')
        steps, flags, keys = audit(trial, details[index], label == 'slip')
        geometry.append(keys)
        report[label] = summary(trial, steps, flags)
        for title, rows in [('energy', steps), ('predicates', flags)]:
            tables[title].extend(dict(fixture=name, branch=label, **row) for row in rows)
    different = [i for i, pair in enumerate(zip(*geometry)) if pair[0] != pair[1]]
    require(different and different[0] == 1, 'fresh discovery after first intervention')
    report['different_geometries'] = len(different)
    result = report['slip']
    report['sleep_velocity_geometry_pass'] = (
        not result['failures'] and result['sleeping_by_tick'][-1] == len(trial.ids)
        and not result['positive_D'] and not result['peaks']['envelope_events']
        and max(result['peaks'][k] for k in ('sat', 'floor', 'solver')) <= .025)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='saved traces, or a NEW directory for --capture')
    parser.add_argument('--capture', type=Path, help='run the throwaway live probe; otherwise verify files only')
    parser.add_argument('--tables', type=Path, help='create a new directory with energy and predicate CSVs')
    args = parser.parse_args()
    tables = defaultdict(list)
    if args.capture:
        args.directory.mkdir()
        for name in NATIVE:
            for threads in (1, 4):
                capture(args.capture.resolve(), name, threads, args.directory)
    report = {name: verify(args.directory, name, tables) for name in NATIVE}
    require(report['five']['stock']['first_sleep'] == 141 and not report['stack']['stock']['first_sleep'],
            'stock control')
    report['sleep_velocity_geometry_pass'] = all(report[name]['sleep_velocity_geometry_pass'] for name in NATIVE)
    report['full_energy_nonincreasing'] = not any(report[name]['slip']['positive_total'] for name in NATIVE)
    if args.tables:
        args.tables.mkdir()
        for key, rows in tables.items():
            with (args.tables/f'{key}.csv').open('x', newline='') as handle:
                writer = csv.DictWriter(handle, fieldnames=list(dict.fromkeys(k for row in rows for k in row)))
                writer.writeheader()
                writer.writerows(rows)
    print(json.dumps(report, indent=2, allow_nan=False))


if __name__ == '__main__':
    main()
