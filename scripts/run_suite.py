#!/usr/bin/env python3
"""Run every Makefile component executable and retain per-check provenance."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--label', required=True)
    args = parser.parse_args()
    if not re.fullmatch('[a-z0-9_-]+', args.label):
        parser.error('use a lowercase evidence label without path separators')
    prefix = ROOT / 'reports' / (args.label + '-suite')
    if any(prefix.parent.glob(prefix.name + '.*')):
        parser.error('suite evidence already exists; choose a new label')
    match = re.search(r'^TESTS := (.+)$', (ROOT / 'Makefile').read_text(), re.MULTILINE)
    if not match:
        parser.error('could not locate the explicit Makefile test executable list')
    programs = match.group(1).split()
    checks = []
    for program in programs:
        name = Path(program).name.removeprefix('test_').replace('_', '-')
        label = args.label + '-check-' + name
        if any((ROOT / 'reports').glob(label + '.*')):
            parser.error('check evidence already exists: ' + label)
        if not (ROOT / program).is_file():
            parser.error('missing built executable: ' + program)
        checks.append((program, label))
    result = dict(source_commit=subprocess.check_output(
        ['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip(), tests=[])
    with prefix.with_suffix('.log').open('w') as log:
        for program, label in checks:
            start = time.monotonic()
            process = subprocess.Popen([sys.executable, 'scripts/run_check.py', '--label', label,
                                        '--program', program], cwd=ROOT, stdout=subprocess.PIPE,
                                       stderr=subprocess.STDOUT, text=True)
            for line in process.stdout:
                log.write(line)
                log.flush()
                print(line, end='', flush=True)
            code = process.wait()
            result['tests'].append(dict(program=program, exit_code=code,
                wrapper_wall_ms=(time.monotonic() - start) * 1000,
                manifest='reports/' + label + '.manifest.json'))
    result['passed'] = sum(test['exit_code'] == 0 for test in result['tests'])
    result['total'] = len(result['tests'])
    result['pass'] = result['passed'] == result['total']
    prefix.with_suffix('.json').write_text(json.dumps(result, indent=2) + '\n')
    print('component suite:', result['passed'], '/', result['total'])
    return 0 if result['pass'] else 1


if __name__ == '__main__':
    sys.exit(main())
