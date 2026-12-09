#!/usr/bin/env python3
"""Instrument only a separate frozen-source copy for Attempt 1 overflow tracing.

The shared replay driver is owned by the persistence trace. This script never
builds or runs physics and refuses the production source directory.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
REV = '6d853fe6ba78482283ff48c4901c1ab885fd6423'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def replace_once(source, old, new):
    if source.count(old) != 1:
        raise RuntimeError('Diagnostic marker not unique: ' + old[:100])
    return source.replace(old, new, 1)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('copy_root', type=Path)
    args = parser.parse_args()
    copy = args.copy_root.resolve()
    if copy == ROOT or ROOT in copy.parents:
        raise RuntimeError('Refusing to edit production checkout or anything inside it')
    production_paths = sorted((ROOT/'src').glob('*.cpp')) + sorted((ROOT/'include/voxics').glob('*.hpp'))
    before = {str(p.relative_to(ROOT)): sha(p.read_bytes()) for p in production_paths}
    provenance = {'diagnostic_only': True, 'engine_source_commit': REV,
                  'copy_root': str(copy), 'world_runs': 0, 'physical_method_changed': False,
                  'files': {}, 'script_sha256': sha(Path(__file__).read_bytes()),
                  'hook_header_sha256': sha((ROOT/'reports/cycle3-attempt1-overflow-hooks.hpp').read_bytes())}
    changes = {}
    for relative in ('src/collision.cpp', 'src/manifold.cpp'):
        path = copy/relative
        frozen = subprocess.check_output(['git', 'show', REV+':'+relative], cwd=ROOT)
        if path.read_bytes() != frozen:
            raise RuntimeError('Copy does not match frozen source: ' + relative)
        source = frozen.decode()
        source = replace_once(source, '#include "voxics/collision.hpp"',
                              '#include "voxics/collision.hpp"\n#include "cycle3-attempt1-overflow-hooks.hpp"')
        if relative.endswith('collision.cpp'):
            source = replace_once(source,
                '    if(a.shape->surfaceSamples().empty()||b.shape->surfaceSamples().empty()) return {};',
                '    overflow_trace::begin(a,b,margin,priority_margin);\n'
                '    if(a.shape->surfaceSamples().empty()||b.shape->surfaceSamples().empty()) return {};')
            source = replace_once(source, '            candidates.push_back(contact);',
                '            candidates.push_back(contact);\n'
                '            overflow_trace::candidate(candidates.size()-1,sample,target_point,raw,q,\n'
                '                                      contact,source,target,reverse);')
        else:
            source = replace_once(source, '    if(penetrating_buckets>8) {',
                '    overflow_trace::reduction(candidates,priority_margin,penetrating_buckets);\n'
                '    if(penetrating_buckets>8) {')
            source = replace_once(source, '    stats.reduced_contacts+=out.count;',
                '    overflow_trace::retained(out);\n    stats.reduced_contacts+=out.count;')
        changes[path] = source.encode()
        provenance['files'][relative] = {'frozen_sha256': sha(frozen),
                                          'instrumented_sha256': sha(source.encode())}
    for path, data in changes.items():
        path.write_bytes(data)
    after = {str(p.relative_to(ROOT)): sha(p.read_bytes()) for p in production_paths}
    if before != after:
        raise RuntimeError('Production sources changed concurrently; provenance needs review')
    provenance['production_source_before'] = before
    provenance['production_source_unchanged'] = True
    manifest = ROOT/'reports/cycle3-attempt1-overflow-instrument.manifest.json'
    if manifest.exists():
        raise RuntimeError('Refusing to overwrite instrumentation provenance')
    manifest.write_text(json.dumps(provenance, indent=2)+'\n')
    print('Instrumented isolated collision/manifold copies; production source unchanged; zero physics runs.')
    print('Compile with -I'+str(ROOT/'reports'))


if __name__ == '__main__':
    main()
