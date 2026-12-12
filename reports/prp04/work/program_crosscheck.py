#!/usr/bin/env python3
"""Independent W3 ledger check and block sensitivity. No native build or imports from the harness."""
import csv
import hashlib
import json
import statistics
from pathlib import Path

P = Path(__file__).resolve().parent
ORDERS = ('AX', 'XA', 'XA', 'AX', 'XA', 'AX', 'AX', 'XA')


def require(equal, msg):
    if not equal:
        raise ValueError(msg)


def load(name):
    return json.loads((P / name).read_text())


def read(name, arm=None):
    with (P / name).open(newline='') as f:
        rows = list(csv.DictReader(f))
    return rows if not arm else [row for row in rows if row['form'] == arm]


def digest(x):
    return hashlib.sha256(x).hexdigest()


def quantize(xs, pct):
    return sorted(xs)[(pct * len(xs) + 99) // 100 - 1]


def recompute(a, x):
    totals = [[sum(window) for window in arm] for arm in (a, x)]
    shares = [b / c for b, c in zip(totals[1], totals[0], strict=True)]
    kept = []
    for i in range(len(ORDERS)):
        trimmed = [shares[j] for j in range(len(ORDERS)) if i != j]
        drop = [[t for j, row in enumerate(arm) if i != j for t in row] for arm in (a, x)]
        kept.append(dict(omitted=i, median=statistics.median(trimmed),
                         p99_ratio=quantize(drop[1], 99) / quantize(drop[0], 99)))
    pooled = [[t for row in arm for t in row] for arm in (a, x)]
    return dict(by_block=shares, median=statistics.median(shares),
                eligible=sum(q <= .45 for q in shares),
                p99_ratio=quantize(pooled[1], 99) / quantize(pooled[0], 99),
                leave_one_out=kept, by_order={order: statistics.median(q for q, b in zip(shares, ORDERS)
                                                                       if b == order) for order in set(ORDERS)})


def main():
    history = load('program-runs.json')
    score = load('program-score.json')
    expected = load('program-ready.json')
    source = {a: read(n, a) for a, n in [('X', 'program-work.csv'), ('A', 'receiver-work.csv')]}
    for key, name in (('time', 'program-time.csv'), ('work', 'program-work.csv'),
                      ('receipt', 'program-ready.json'), ('baseline', 'receiver-work.csv')):
        require(digest((P / name).read_bytes()) == history[key], 'bad reference: ' + key)
    require(tuple(history['order']) == ORDERS == tuple(expected['orders']), 'order drift')
    require(len(history['runs']) == 16 and len(history['locks']) == 8, 'inventory')
    images = dict(A=expected['base']['image'], X=expected['proof']['build']['X']['image'])
    times = read('program-time.csv')
    require(len(times) == 5760 and all(len(v) == 360 for v in source.values()), 'incomplete input')
    block = {tag: [] for tag in images}
    cursor = 0
    for i, sequence in enumerate(ORDERS):
        require(sequence == history['locks'][i]['order'], 'wrong lock')
        for tag in sequence:
            key = f'{i}{tag}'
            receipt = history['runs'][key]
            require(receipt['image'] == images[tag] and receipt['code'] == 0, 'bad process')
            buf = hashlib.sha256()
            span = times[cursor:cursor + 360]
            block[tag].append(span)
            cursor += 360
            for j, (counts, row) in enumerate(zip(source[tag], span, strict=True), 1):
                require(str(j) == counts['tick'] == row['tick'] and key == row['id'], 'wrong trace')
                buf.update(('F ' + ' '.join(list(counts.values())[1:]) +
                            ' ' + row['dynamic_ns'] + ' ' + row['plane_ns'] + '\n').encode())
            require(buf.hexdigest() == receipt['log'], 'failed native stream reconstruction')
    result = dict(clock_rows=cursor, processes=16)
    for name, (first, last) in dict(tick34=(34, 34), crowded=(36, 65), full=(1, 360)).items():
        data = {}
        for k in ('dynamic_ns', 'plane_ns'):
            windows = {tag: [[int(v[k]) for v in rows if first <= int(v['tick']) <= last]
                             for rows in block[tag]] for tag in images}
            match = score[k][name]
            contrast = recompute(windows['A'], windows['X'])
            require(contrast['by_block'] == match['paired']['values'] and
                    contrast['median'] == match['paired']['summary']['median'], 'paired mismatch')
            for tag, rows in windows.items():
                flat = sum(rows, [])
                avg = statistics.median(statistics.mean(x) for x in rows)
                require(avg == match['average'][tag]['median'] and max(flat) == match['pooled'][tag]['max']
                        and all(quantize(flat, h) == match['pooled'][tag][f'p{h}'] for h in (95, 99)),
                        'tail mismatch')
            data[k] = contrast
        data['median_divided_by_plane_ratio'] = statistics.median(
            a / b for a, b in zip(data['dynamic_ns']['by_block'], data['plane_ns']['by_block'], strict=True))
        result[name] = data
    v = result['crowded']['dynamic_ns']
    require((v['median'] <= .45 and v['p99_ratio'] <= .45) == score['screen']['within_both'], 'screen changed')
    print(json.dumps(result, indent=2, sort_keys=True))


if __name__ == '__main__':
    main()
