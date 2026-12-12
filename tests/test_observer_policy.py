#!/usr/bin/env python3
"""Guard against stale/misnamed observer binaries without invoking a World step."""
import json
from pathlib import Path
from shutil import copy2
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from work_policy import OBJECTS, check, select


def require(condition, reason):
    if not condition:
        raise RuntimeError(reason)


def check_one(executable, fixed, front=False, atlas=False):
    binary, build = select(ROOT, executable, fixed, front, atlas)
    command = [str(binary)]
    payload = dict(fixture='synthetic', completed_ticks=0)
    if atlas:
        payload['research_stencil_atlas']=dict(enabled=True)
    if front or atlas:
        payload['research_impact_front']=dict(enabled=True)
    if fixed or front or atlas:
        payload['research_fixed_work'] = dict(enabled=True)
    with TemporaryDirectory(dir=ROOT/'build') as location:
        fake = Path(location)
        summary = fake / 'input.json'
        summary.write_text(json.dumps(payload))
        require(check(dict(build, command=command), summary, ROOT), 'valid declaration rejected')
        for label in ('ordinary', 'fixed', 'impact-front', 'stencil-atlas', 'unknown'):
            if label == build['execution_policy']:
                continue
            wrong = dict(build, command=command, execution_policy=label)
            require(not check(wrong, summary, ROOT) and not wrong['reported_policy_matches'], 'mode mismatch')
        broken = dict(build, command=command, binary_sha256='00' * 32)
        require(not check(broken, summary, ROOT) and not broken['binary_unchanged_during_run'], 'binary mismatch')
        for name in build['object_sha256']:
            copy = dict(build['object_sha256'])
            copy[name] = '00' * 32
            broken = dict(build, command=command, object_sha256=copy)
            require(not check(broken, summary, ROOT) and not broken['objects_unchanged_during_run'], 'object mismatch')
        for invalid in ('{', '[]', '{}', 'null'):
            summary.write_text(invalid)
            bad = dict(build, command=command)
            require(not check(bad, summary, ROOT) and not bad['reported_policy_matches'], 'invalid result')
        # Put intact files under the wrong mode's folder. Selection should reject
        # before emitting any files. Copies, rather than symlinks, work on Windows.
        target = fake / 'build'
        if not fixed:
            target /= 'fixed-work'
        target.mkdir(parents=True)
        for p in [binary, *[binary.parent / (s + '.o') for s in OBJECTS]]:
            copy2(p, target / p.name)
        try:
            select(fake, executable, not fixed)
        except ValueError as exc:
            require('wrong or stale' in str(exc), 'failed for the wrong reason')
        else:
            raise RuntimeError('renamed observer accepted')
        require(len(list(target.iterdir())) == len(OBJECTS)+1, 'unexpected output')
    print(executable, build['execution_policy'], 'valid 1 negatives 16')


if __name__ == '__main__':
    include_front = '--front' in sys.argv
    for exe in ('gate1_bench', 'cycle5_column_check'):
        for policy in (False, True):
            check_one(exe, policy)
        if include_front:
            check_one(exe, False, True)
            try:
                select(ROOT,exe,True,True)
            except ValueError:
                pass
            else:
                raise RuntimeError('ambiguous build options accepted')
        if '--atlas' in sys.argv:
            check_one(exe, False, False, True)
            for flags in ((False,True,True),(True,False,True),(True,True,True)):
                try:
                    select(ROOT,exe,*flags)
                except ValueError:
                    pass
                else:
                    raise RuntimeError('ambiguous atlas options accepted')
