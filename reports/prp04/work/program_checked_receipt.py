#!/usr/bin/env python3
"""Reconstruct the separate sanitizer process console. Its times are unscored."""
import csv
from pathlib import Path
import hashlib
import json

root = Path(__file__).resolve().parent
checked = json.loads((root / 'program-sanity.json').read_bytes())
proof = json.loads((root / 'program-ready.json').read_bytes())['proof']
if (checked['code'] != 0 or checked['compared'] != 360 or checked['tapes'] != proof['tape']
        or checked['build']['reference'] != proof['build'] or checked['program'] != proof['program']
        or checked['counts'] != proof['runs']['X-raw']['capture']
        or '-fsanitize=address,undefined' not in checked['build']['flags']):
    raise ValueError('unexpected checked build, inputs or outcomes')
digest = hashlib.sha256()
with (root / 'program-work.csv').open() as work, (root / 'program-checked-times.csv').open() as elapsed:
    i = 0
    for i, (row, clock) in enumerate(zip(csv.DictReader(work), csv.DictReader(elapsed), strict=True), 1):
        if row['tick'] != clock['tick'] or row['tick'] != str(i) or row['form'] != 'X':
            raise ValueError('bad row')
        words = ['F', *list(row.values())[1:], clock['dynamic_ns'], clock['plane_ns']]
        digest.update((' '.join(words) + '\n').encode())
if i != 360 or digest.hexdigest() != checked['log']:
    raise ValueError('checked replay no longer matches exact X counters')
print('Checked replay console and charged work verified; no checked clocks enter the score.')
