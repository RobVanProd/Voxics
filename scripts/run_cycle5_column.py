#!/usr/bin/env python3
"""Run the frozen six-cube prerequisite and archive exact build/source evidence."""
import argparse
import hashlib
import json
from pathlib import Path
import platform
import re
import subprocess
import sys
import time

import work_policy

ROOT = Path(__file__).resolve().parents[1]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def git(*args):
    return subprocess.check_output(['git', *args], cwd=ROOT, text=True).strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--label', required=True)
    parser.add_argument('--research-contact-blocks', action='store_true')
    parser.add_argument('--research-load-horizon', action='store_true')
    parser.add_argument('--research-fixed-work', action='store_true',
                        help='select the separately compiled make research-fixed executables')
    parser.add_argument('--research-impact-front', action='store_true',
                        help='select the isolated R9 + impact frontier build (make research-front)')
    parser.add_argument('--research-stencil-atlas', action='store_true',
                        help='select the isolated impact front + stencil atlas build (make research-atlas)')
    args = parser.parse_args()
    if not re.fullmatch('[a-z0-9_-]+', args.label):
        parser.error('use a lowercase evidence label without path separators')
    prefix = ROOT / 'reports' / args.label
    paths = [Path(str(prefix) + suffix) for suffix in
             ('.json', '.log', '.manifest.json', '-ticks.csv', '-bodies.csv')]
    if any(path.exists() for path in paths):
        parser.error('evidence already exists; choose a new label')
    try:
        binary, build = work_policy.select(ROOT, 'cycle5_column_check', args.research_fixed_work, args.research_impact_front, args.research_stencil_atlas)
    except ValueError as error:
        parser.error(str(error))
    source_paths = [p for dirname in ('include', 'src', 'tests', 'apps', 'scripts')
                    for p in sorted((ROOT / dirname).rglob('*')) if p.is_file() and '__pycache__' not in p.parts]
    source_paths.append(ROOT / 'reports/cycle5-column-check.cpp')
    source = {str(p.relative_to(ROOT)): sha(p) for p in source_paths}
    engine = {k: v for k, v in source.items() if k.startswith(('include/', 'src/'))}
    command = [str(binary), str(prefix)]
    if args.research_load_horizon:
        command.append("--research-load-horizon")
    elif args.research_contact_blocks:
        command.append('--research-contact-blocks')
    manifest = dict(
        label=args.label, source_commit=git('rev-parse', 'HEAD'),
        branch=git('branch', '--show-current'), worktree_status_before=git('status', '--porcelain'),
        source_sha256=source, platform=platform.platform(), **build,
        command=command,
        compiler=subprocess.check_output(['g++', '--version'], text=True).splitlines()[0],
        start_utc=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()))
    start = time.monotonic()
    with Path(str(prefix) + '.log').open('w') as log:
        process = subprocess.Popen(command, cwd=ROOT, stdout=subprocess.PIPE,
                                   stderr=subprocess.STDOUT, text=True)
        for line in process.stdout:
            log.write(line)
            log.flush()
            print(line, end='', flush=True)
        manifest['exit_code'] = process.wait()
    manifest['wall_s'] = time.monotonic() - start
    manifest['end_utc'] = time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())
    manifest['engine_source_unchanged_during_run'] = all(sha(ROOT / k) == v for k, v in engine.items())
    verified = work_policy.check(manifest, prefix.with_suffix('.json'), ROOT)
    manifest['worktree_status_after'] = git('status', '--porcelain')
    manifest['output_sha256'] = {str(p.relative_to(ROOT)): sha(p) for p in paths
                                 if p.is_file() and not str(p).endswith('.manifest.json')}
    Path(str(prefix) + '.manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print('Evidence:', str(prefix.relative_to(ROOT)) + '.{json,log,manifest.json}', flush=True)
    if not manifest['engine_source_unchanged_during_run'] or not verified:
        print('ERROR: incomplete or inconsistent build evidence', file=sys.stderr)
        return 2
    return manifest['exit_code']


if __name__ == '__main__':
    sys.exit(main())
