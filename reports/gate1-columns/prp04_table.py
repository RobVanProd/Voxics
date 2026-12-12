"""Check only the published C01 clock packet, without builds or third-party packages."""
import csv
from hashlib import sha256
import json
from math import ceil, isclose, isfinite
from pathlib import Path
from statistics import fmean, median
import sys


def check(p, what):
    if not p:
        raise SystemExit('invalid clock packet: ' + str(what))


def stat(xs):
    check(all(isfinite(x) and x >= 0 for x in xs), 'negative or nonfinite')
    seq = sorted(xs)
    n = len(xs)
    return dict(mean=fmean(xs), median=median(xs), maximum=max(xs),
                p95=seq[ceil(n * 95 / 100) - 1], p99=seq[ceil(n * 99 / 100) - 1],
                misses=sum(x >= 4.5 for x in xs), n=n)


def compare(xs, expected):
    value = stat(xs)
    check(value.keys() == expected.keys(), 'columns')
    for k, v in value.items():
        check(isclose(v, expected[k], rel_tol=1e-14, abs_tol=1e-14), (k, v, expected[k]))
    return value


def audit(root):
    packet = json.loads((root / 'clocks.json').read_text())
    summary = json.loads((root / 'summary.json').read_text())
    check(packet['timing_threshold_ms'] == 4.5 and packet['crowded_ticks'] == [36,65]
          and len(packet['pairs']) == 8 and summary['processes'] == 16, 'selection')
    columns = ('step_return_ms', 'physics_ms', 'solver_ms', 'narrowphase_ms', 'broadphase_ms')
    counts = ('narrowphase_pair_calls', 'sdf_queries', 'total_contact_rows', 'memory_bytes', 'active', 'sleeping')
    windows = dict(all=range(1,361), crowded=range(36,66), tick34=[34])
    runs = dict(rub=[], cov=[])
    stamps = []
    for i in range(1,9):
        path = root / f'pair{i}.csv'
        pair = packet['pairs'][str(i)]
        check(sha256(path.read_bytes()).hexdigest() == pair['raw'], path)
        order = ['rub','cov'] if i % 2 else ['cov','rub']
        check(pair['order'] == order, 'interleave')
        with path.open() as f:
            raw = list(csv.DictReader(f))
        check(len(raw) == 720, 'row count')
        for half, arm in enumerate(order):
            run = raw[360*half:360*(half+1)]
            rec = pair[arm]
            stamps.append(rec['utc'])
            check(rec['label'] == f'prp04clock{i}-{arm}-mandatory-8-sleep-f', arm)
            for tick, r in enumerate(run, 1):
                check(r['mode'] == arm and int(r['tick']) == tick
                      and int(r['active']) + int(r['sleeping']) == 216
                      and float(r['step_return_ms']) >= float(r['physics_ms']), tick)
            for col in columns:
                check(float(run[33][col]) == rec['tick34'][col], col)
                for key in ('all','crowded'):
                    compare([float(run[t-1][col]) for t in windows[key]], rec[key][col])
            check(rec['max_caller_tick'] == max(windows['all'], key=lambda t: float(run[t-1]['step_return_ms'])),
                  'max caller')
            runs[arm].append(run)
    check(stamps == sorted(set(stamps)), 'duplicate or reversed time')
    for arm in runs:
        check(len({v[arm]['states'] for v in packet['pairs'].values()}) == 1, 'unsteady history')
        for window, ticks in windows.items():
            observed = [run[t-1] for run in runs[arm] for t in ticks]
            ref = summary[arm][window]
            for count in counts:
                ys = [int(x[count]) for x in observed]
                want = ref['work'][count]
                check(median(ys) == want['median'] and max(ys) == want['maximum']
                      and (want['total'] is None or sum(ys) == want['total']), count)
            for k in columns:
                s = compare([float(x[k]) for x in observed], ref[k])
                if k == 'step_return_ms' or (window == 'tick34' and k in ('solver_ms','narrowphase_ms')):
                    print(f"| {arm} | {window} | {k} | {s['mean']:.3f} | {s['median']:.3f} | "
                          f"{s['p95']:.3f} | {s['p99']:.3f} | {s['maximum']:.3f} | {s['misses']}/{s['n']} |")
    for k in columns:
        for key in ('tick34','crowded'):
            def average(run):
                return fmean(float(run[t-1][k]) for t in windows[key])
            diffs = [average(c) - average(a) for a,c in zip(runs['rub'], runs['cov'])]
            p = summary['paired_c_minus_a'][k][key]
            check(diffs == p['values_ms'] and p['median_ms'] == median(diffs)
                  and p['first_order_median_ms'] == median(diffs[::2])
                  and p['reverse_order_median_ms'] == median(diffs[1::2])
                  and p['negative'] == sum(v < 0 for v in diffs), 'paired ' + k)


if __name__ == '__main__':
    audit(Path(sys.argv[1]) if len(sys.argv) > 1 else Path('reports/prp04/coverage/c01/clock'))
