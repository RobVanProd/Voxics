#!/usr/bin/env python3
"""Attribute the late fork's floor lift, using only its prior receipts."""
import argparse
import csv
import io
import json
import math
from collections import defaultdict
from pathlib import Path
import subprocess

import live_slip as live
from verify import require

# The complete original reset/worker streams, not just a few terminal poses.
RECEIPTS = {
    'stack': ('05e12f27c132a13e3c108be49aec72bafae98ee93caa3c4bc61d7dc1e657d1a9',
              'def076f062ee7310649dadab0151bc48827e8c53917a501e3938c38e823173ec'),
    'five': ('ba01b5752b89379d695c0ee0ceebfceb3123324b16058531ef3015ef3ecd9ae8',
             '6759489e252a3bd3118184d46bd00b100617114b43240b9426867f9f275c6ad0'),
}
SLOP, EPS = .0015, 1e-12


def sweeps(raw):
    phases = defaultdict(list)
    for line in raw.splitlines():
        kind, tick, step, _ = line.split(b',', 3)
        if kind not in (b'S', b'T'):
            phases[int(tick), int(step)].append(line)
    for (tick, step), lines in phases.items():
        data = live.parse(lines)
        require(not data['X'], 'scaled corrections')
        m = data['M'][1]
        require(m[0] == 1, 'bottom inertia')
        floor = []
        for f, j in zip(data['F'], data['J']):
            if f[0] == 0:
                require(f[1] == 1 and f[3:6] == (0, -1, 0), 'plane normal / ID')
                floor.append([f[2], *j[2:9]])
        for sweep, tags in enumerate(('BIP', 'BPQ')):
            values = [data['B'][0][1], m[1], *m[11:20]]
            for tag in tags:
                body = data[tag][0]
                require(body[0] == 1, 'bottom pose')
                values.extend(body[2:5]+body[14:])
            values.append(len(floor))
            for item in floor:
                values.extend(item)
            increments = []
            for d in data['D']:
                if d[0] != sweep or 1 not in d[1:3]:
                    continue
                require(d[1:3] in ((0, 1), (1, 2)), 'unexpected neighbor')
                is_floor = int(not d[1])
                i = 6 if is_floor else 3
                increments.append([is_floor, *d[i:i+3], *d[i+6:i+9]])
            values.append(len(increments))
            for item in increments:
                values.extend(item)
            yield (tick, step, sweep), ' '.join(map(str, values))


def summarize(rows, original, tables, case, label):
    require(len(rows) == 72, 'sweep coverage')
    active = [r for r in rows if r['active']]
    present = [r for r in rows if r['floor_rows']]
    for r in rows:
        require(all(math.isfinite(x) for x in r.values()), 'nonfinite audit')
        require(r['anchor_error'] < EPS and r['bound_J'] <= r['block_J']+1e-9,
                'anchor or upward work bound')
    for r in tables['energy']:
        if r['fixture'] == case and r['branch'] == label:
            index = 2*((r['tick']-133)*4+r['substep'])
            pair = rows[index:index+2]
            require(abs(sum(s['native_J'] for s in pair)-r['floor_lift']) < 1e-9 and
                    sum(s['active'] for s in pair) == r['floor_rows'], 'prior floor ledger')
    for r in tables['predicates']:
        if r['fixture'] == case and r['branch'] == label and r['body'] == 25:
            require(rows[(r['tick']-132)*8-1]['committed'] == r['floor'], 'tick floor cross-check')
    def total(key):
        return math.fsum(r[key] for r in rows)

    def peak(key):
        return max(r[key] for r in rows)

    removed = math.fsum(r['before']-r['native_floor'] for r in active)
    returned = math.fsum(r['committed']-r['native_floor'] for r in active)
    require(abs(total('native_J')-original['energy']['floor_lift']) < 1e-9, 'branch ledger')
    return dict(
        sweeps=len(rows), with_rows=len(present), active=len(active),
        corrections=int(total('active')), multi_active=sum(r['active'] > 1 for r in active),
        pre_sweep_over_slop=sum(r['before'] > SLOP for r in rows),
        stale=sum(r['before'] <= SLOP for r in active),
        active_witness_inside_slop=sum(r['active_min'] <= SLOP for r in active),
        multi_violation=sum(r['violations'] > 1 for r in present),
        max_anchor_error=peak('anchor_error'),
        max_peak_error=max(abs(r['before']-r['retained']) for r in present),
        max_active_error=max((abs(r['before']-r['active_min']) for r in active), default=None),
        active_pre_range=[min(r['before'] for r in active), max(r['before'] for r in active)] if active else None,
        pre_range=[min(r['before'] for r in rows), peak('before')],
        after_native_range=[min(r['native_floor'] for r in rows), peak('native_floor')],
        committed_range=[min(r['committed'] for r in rows), peak('committed')],
        improved_by_floor=sum(r['native_floor'] < r['before']-EPS for r in active),
        worsened_by_later_rows=sum(r['committed'] > r['native_floor']+EPS for r in active),
        improved_after_commit=sum(r['committed'] < r['before']-EPS for r in active),
        summed_floor_removal=removed, summed_later_return=returned,
        fraction_returned=returned/removed if removed else None,
        max_bound_error=max(abs(r['native_J']-r['bound_J']) for r in rows),
        max_block_penalty=max(r['block_floor']-r['native_floor'] for r in rows),
        max_block_translation_diff=peak('translation_diff'), max_block_rotation_diff=peak('rotation_diff'),
        native_J=total('native_J'), block_J=total('block_J'), lower_bound_J=total('bound_J'),
        max_work_diff=max(abs(r['block_J']-r['native_J']) for r in rows))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('records', type=Path, help='prior live_slip.py records directory')
    parser.add_argument('observer', type=Path, help='compiled floor_block.cpp')
    parser.add_argument('--csv', type=Path)
    args = parser.parse_args()
    report, detail = {}, []
    for name, digests in RECEIPTS.items():
        tables = defaultdict(list)
        prior = live.verify(args.records, name, tables)
        require((prior['trace_sha256'], prior['rows_sha256']) == digests, 'published inputs')
        _, records = live.split((args.records/f'{name}-1.rows').read_bytes())
        report[name] = {}
        for label, idx in [('stock', 1), ('slip', 3)]:
            keys, lines = zip(*sweeps(records[idx]))
            data = '\n'.join([str(len(lines)), *lines])+'\n'
            out = subprocess.check_output([args.observer.resolve()], input=data, text=True)
            rows = [{k: float(v) for k, v in row.items()} for row in csv.DictReader(io.StringIO(out))]
            require(len(rows) == len(keys), 'missing observation')
            detail.extend(dict(case=name, branch=label, tick=t, substep=s, sweep=i, **row)
                          for (t, s, i), row in zip(keys, rows))
            report[name][label] = summarize(rows, prior[label], tables, name, label)
    require(all(not five['pre_sweep_over_slop'] and not five['active'] and not five['block_J']
                for five in report['five'].values()), 'bottom-five control')
    test = report['stack']['slip']
    report['local_artifact'] = bool(test['stale'] or
        (test['native_J']-test['block_J'] > 1e-9 and test['max_block_penalty'] <= EPS))
    if args.csv:
        with args.csv.open('x', newline='') as handle:
            writer = csv.DictWriter(handle, fieldnames=detail[0].keys())
            writer.writeheader()
            writer.writerows(detail)
    print(json.dumps(report, indent=2, allow_nan=False))


if __name__ == '__main__':
    main()
