#!/usr/bin/env python3
"""Insert observation-only sleep logging into an isolated frozen export."""
import hashlib
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
EXPORT = ROOT / 'build/cycle5-attempt1-sleep-observer'
ENGINE = '530bad5fd1c7a5635b86a953eef522477921d9f2'
source = EXPORT / 'src/world.cpp'
original = subprocess.check_output(['git', 'show', ENGINE + ':src/world.cpp'], cwd=ROOT).decode()
assert source.read_text() == original, 'export must contain exact frozen world.cpp'
marker = '        if(!quiet || !config_.sleep_enabled)b.sleep_timer=0;'
assert original.count(marker) == 1
trace_path = ROOT / 'reports/cycle5-attempt1-sleep-predicates.csv'
assert not trace_path.exists(), 'refusing to overwrite sleep evidence'
insertion = '''        // Observation only: values below do not feed any simulation computation.
        // Read the union-find parent chain without path compression or mutation.
        {
            std::size_t observed_root=b.id;
            while(sleep_uf.parent[observed_root]!=observed_root)
                observed_root=sleep_uf.parent[observed_root];
            static std::ofstream observed_sleep_trace(TRACE_PATH);
            static std::uint64_t observed_sleep_row=0;
            if(observed_sleep_row==0)
                observed_sleep_trace<<"row,tick,body,island,speed,angular_speed,correction_speed,correction_angular_speed,body_penetration,discovery_penetration,envelope_valid,supported,gravity_zero,quiet,sleep_timer_before,sleeping_before\\n";
            observed_sleep_trace<<std::setprecision(17)<<observed_sleep_row++<<','<<tick_+1<<','<<b.id<<','
                <<observed_root<<','<<speed<<','<<angular<<','<<correction_speed<<','<<correction_angular<<','
                <<body_penetration[b.id]<<','<<discovery_penetration[b.id]<<','<<envelope_valid_tick[b.id]<<','
                <<supported[observed_root]<<','<<(lengthSquared(config_.gravity)==0)<<','<<quiet<<','
                <<b.sleep_timer<<','<<b.sleeping<<'\\n';
        }
'''.replace('TRACE_PATH', json.dumps(str(trace_path)))
changed = original.replace('#include <limits>', '#include <limits>\n#include <fstream>\n#include <iomanip>', 1)
changed = changed.replace(marker, insertion + marker, 1)
source.write_text(changed)
sha = lambda b: hashlib.sha256(b).hexdigest()
record = dict(engine_commit=ENGINE, export=str(EXPORT), original_world_sha256=sha(original.encode()),
              instrumented_world_sha256=sha(changed.encode()), insertion=insertion,
              trace_path=str(trace_path), physical_edits=False,
              observation='After quiet predicate evaluation; read existing scalar values and nonmutating union-find root; no response or configuration changes.')
(ROOT / 'reports/cycle5-attempt1-sleep-instrument.manifest.json').write_text(json.dumps(record, indent=2) + '\n')
print(json.dumps({k: v for k, v in record.items() if k != 'insertion'}, indent=2))
