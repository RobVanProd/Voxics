#!/usr/bin/env python3
"""Fresh, disposable 1 ns mutation; both independent readers must catch it."""
from pathlib import Path
from tempfile import TemporaryDirectory
import csv
import hashlib
import json
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent


def execute(args, failure=None):
    result = subprocess.run([sys.executable, *args], capture_output=True, text=True)
    if failure is None:
        if result.returncode:
            raise RuntimeError(result.stderr)
    elif not result.returncode or failure not in result.stderr:
        raise RuntimeError('negative control did not fail as expected: ' + result.stderr)


with TemporaryDirectory() as tmp:
    root = Path(tmp)
    for name in ('program-time.csv', 'program-work.csv', 'program-runs.json', 'program-ready.json',
                 'program-score.json', 'receiver-work.csv', 'program_crosscheck.py'):
        shutil.copyfile(HERE / name, root / name)
    readers = [([HERE / 'program_score.py', '--dst', root], 'output digest'),
               ([root / 'program_crosscheck.py'], 'failed native stream reconstruction')]
    for cmd, _ in readers:
        execute(cmd)
    time = root / 'program-time.csv'
    with time.open(newline='') as f:
        rows = list(csv.reader(f))
    if rows[34][:2] != ['0A', '34']:
        raise RuntimeError('unexpected sample')
    rows[34][2] = str(int(rows[34][2]) + 1)
    with time.open('w', newline='') as f:
        csv.writer(f, lineterminator='\n').writerows(rows)
    index = root / 'program-runs.json'
    history = json.loads(index.read_text())
    history['time'] = hashlib.sha256(time.read_bytes()).hexdigest()
    index.write_text(json.dumps(history))
    for cmd, error in readers:
        execute(cmd, error)
    print('Both positive controls passed. Both readers rejected +1 ns at 0A/34 after CSV digest refresh.')
