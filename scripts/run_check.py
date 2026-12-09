#!/usr/bin/env python3
"""Archive one local diagnostic/check with exact code and executable provenance."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--label', required=True)
    parser.add_argument('--program', default='build/test_cycle2_geometry')
    args = parser.parse_args()
    if not args.label or any(c not in 'abcdefghijklmnopqrstuvwxyz0123456789-_' for c in args.label):
        parser.error('use a lowercase evidence label without path separators')
    prefix = ROOT / 'reports' / args.label
    if any(prefix.parent.glob(prefix.name + '.*')):
        parser.error('evidence label already exists; refusing to overwrite')
    binary = (ROOT / args.program).resolve()
    if not binary.is_file() or ROOT not in binary.parents:
        parser.error('program must be an existing executable within this checkout')
    source = {}
    for directory in ('include', 'src', 'tests', 'apps', 'scripts'):
        for p in sorted((ROOT / directory).rglob('*')):
            if p.is_file():
                source[str(p.relative_to(ROOT))] = hashlib.sha256(p.read_bytes()).hexdigest()
    git = lambda *a: subprocess.check_output(['git', *a], cwd=ROOT, text=True).strip()
    manifest = dict(label=args.label, source_commit=git('rev-parse', 'HEAD'),
                    worktree_status=git('status', '--porcelain'), source_sha256=source,
                    binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),
                    command=[str(binary)], start_utc=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()))
    start = time.monotonic()
    with prefix.with_suffix('.log').open('w') as log:
        process = subprocess.Popen([str(binary)], cwd=ROOT, stdout=subprocess.PIPE,
                                   stderr=subprocess.STDOUT, text=True)
        for line in process.stdout:
            log.write(line)
            log.flush()
            print(line, end='', flush=True)
        manifest['exit_code'] = process.wait()
    manifest['wall_s'] = time.monotonic() - start
    manifest['end_utc'] = time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())
    prefix.with_suffix('.manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    return manifest['exit_code']


if __name__ == '__main__':
    sys.exit(main())
