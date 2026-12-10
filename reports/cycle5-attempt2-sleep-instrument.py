#!/usr/bin/env python3
"""Export, instrument, and replay frozen Attempt 2 without physical changes."""
import hashlib
import io
import json
from pathlib import Path
import platform
import subprocess
import tarfile
import time

ROOT = Path(__file__).resolve().parents[1]
ENGINE = '7726c0f39c82afab04daab132de6cce87c437824'
EXPORT = ROOT / 'build/cycle5-attempt2-sleep-observer'
PREFIX = ROOT / 'reports/cycle5-attempt2-sleep-observation'
TRACE = ROOT / 'reports/cycle5-attempt2-sleep-predicates.csv'
MANIFEST = ROOT / 'reports/cycle5-attempt2-sleep-observation.manifest.json'
PREP = ROOT / 'reports/cycle5-attempt2-sleep-instrument.manifest.json'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


assert not EXPORT.exists(), 'refusing to replace an existing isolated export'
assert not TRACE.exists() and not MANIFEST.exists() and not PREP.exists()
assert not any(Path(str(PREFIX) + suffix).exists() for suffix in
               ('.json', '.log', '-ticks.csv', '-bodies.csv'))
paths = ['include', 'src', 'tests/overlap_oracle.hpp', 'reports/cycle5-column-check.cpp']
archive = subprocess.check_output(['git', 'archive', ENGINE, *paths], cwd=ROOT)
EXPORT.mkdir(parents=True)
with tarfile.open(fileobj=io.BytesIO(archive)) as stream:
    stream.extractall(EXPORT, filter='data')
frozen = {str(p.relative_to(EXPORT)): sha(p)
          for p in sorted(EXPORT.rglob('*')) if p.is_file()}
reference = json.loads((ROOT / 'reports/cycle5-attempt2-column.manifest.json').read_text())
assert all(reference['source_sha256'][name] == value for name, value in frozen.items()), \
    'isolated source must match the measured frozen candidate'

source = EXPORT / 'src/world.cpp'
original = source.read_text()
marker = '        if(!quiet || !config_.sleep_enabled)b.sleep_timer=0;'
assert original.count(marker) == 1
insertion = '''        // Observation only: no value below feeds the simulation.
        // Inspect the existing union-find without invoking path compression.
        {
            std::size_t observed_root=b.id;
            while(sleep_uf.parent[observed_root]!=observed_root)
                observed_root=sleep_uf.parent[observed_root];
            static std::ofstream observed_sleep_trace(TRACE_PATH);
            static std::uint64_t observed_sleep_row=0;
            if(observed_sleep_row==0)
                observed_sleep_trace<<"row,tick,body,island,speed,angular_speed,correction_speed,correction_angular_speed,body_penetration,discovery_penetration,envelope_valid,supported,gravity_zero,quiet,sleep_timer_before,sleeping_before,virtual_correction_speed,virtual_correction_angular_speed\\n";
            observed_sleep_trace<<std::setprecision(17)<<observed_sleep_row++<<','<<tick_+1<<','<<b.id<<','
                <<observed_root<<','<<speed<<','<<angular<<','<<correction_speed<<','<<correction_angular<<','
                <<body_penetration[b.id]<<','<<discovery_penetration[b.id]<<','<<envelope_valid_tick[b.id]<<','
                <<supported[observed_root]<<','<<(lengthSquared(config_.gravity)==0)<<','<<quiet<<','
                <<b.sleep_timer<<','<<b.sleeping<<','<<position_virtual_translation[b.id]/dt<<','
                <<position_virtual_rotation[b.id]/dt<<'\\n';
        }
'''.replace('TRACE_PATH', json.dumps(str(TRACE)))
changed = original.replace('#include <limits>', '#include <limits>\n#include <fstream>\n#include <iomanip>', 1)
changed = changed.replace(marker, insertion + marker, 1)
source.write_text(changed)
prep = dict(engine_commit=ENGINE, export=str(EXPORT),
            original_world_sha256=hashlib.sha256(original.encode()).hexdigest(),
            instrumented_world_sha256=sha(source),
            frozen_source_sha256=frozen, insertion=insertion,
            trace_path=str(TRACE), physical_edits=False,
            observation='After the unchanged quiet predicate, before timer update; read-only values and nonmutating island root.')
PREP.write_text(json.dumps(prep, indent=2) + '\n')
flags = ['-Iinclude', '-Itests', '-O3', '-DNDEBUG', '-std=c++20',
         '-Wall', '-Wextra', '-Wpedantic', '-ffp-contract=off']
binary = EXPORT / 'cycle5_sleep_observer'
compile_command = ['g++', *flags, 'reports/cycle5-column-check.cpp',
                   'src/brickmap.cpp', 'src/collision.cpp', 'src/manifold.cpp',
                   'src/plane.cpp', 'src/world.cpp', '-o', str(binary)]
build_log = ROOT / 'reports/cycle5-attempt2-sleep-build.log'
with build_log.open('w') as log:
    subprocess.run(compile_command, cwd=EXPORT, stdout=log, stderr=subprocess.STDOUT, check=True)
print('Compiled isolated observation-only frozen export.', flush=True)
source_hashes = {name: sha(EXPORT / name) for name in frozen}
production_hashes = {name: sha(ROOT / name) for name in frozen}
command = [str(binary), str(PREFIX)]
manifest = dict(engine_commit=ENGINE,
                scope='isolated observation-only sleep logging; no production source or physical settings changed',
                export_source_sha256=source_hashes, production_source_sha256=production_hashes,
                binary_sha256=sha(binary), flags=' '.join(flags),
                compile_command=compile_command, command=command,
                compiler=subprocess.check_output(['g++', '--version'], text=True).splitlines()[0],
                platform=platform.platform(), timings_are_instrumented_do_not_compare=True,
                start_utc=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()))
start = time.monotonic()
with Path(str(PREFIX) + '.log').open('w') as log:
    process = subprocess.Popen(command, cwd=EXPORT, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT, text=True)
    for line in process.stdout:
        log.write(line)
        log.flush()
        print(line, end='', flush=True)
    manifest['exit_code'] = process.wait()
manifest['wall_s'] = time.monotonic() - start
manifest['export_sources_unchanged_during_run'] = all(sha(EXPORT / p) == h for p, h in source_hashes.items())
manifest['production_sources_unchanged_during_run'] = all(sha(ROOT / p) == h for p, h in production_hashes.items())
manifest['binary_unchanged_during_run'] = sha(binary) == manifest['binary_sha256']
outputs = [Path(str(PREFIX) + suffix) for suffix in ('.json', '.log', '-ticks.csv', '-bodies.csv')]
outputs.extend([TRACE, build_log, PREP])
manifest['output_sha256'] = {str(p.relative_to(ROOT)): sha(p) for p in outputs}
MANIFEST.write_text(json.dumps(manifest, indent=2) + '\n')
assert manifest['export_sources_unchanged_during_run']
assert manifest['production_sources_unchanged_during_run']
assert manifest['binary_unchanged_during_run']
print('Frozen observation finished; compare state and non-timing data before interpreting it.', flush=True)
