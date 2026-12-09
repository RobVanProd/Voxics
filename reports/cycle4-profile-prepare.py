#!/usr/bin/env python3
"""Create a frozen gprof copy; only benchmark observation hooks are changed."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import subprocess
import tarfile

p=argparse.ArgumentParser()
p.add_argument('--repo',type=Path,required=True)
p.add_argument('--destination',type=Path,required=True)
p.add_argument('--manifest',type=Path,required=True)
a=p.parse_args()
commit='9fd6f799d169abea537dab08078f99f4d43c4667'
if a.destination.exists() or a.manifest.exists():
    raise SystemExit('Refusing to overwrite an existing profile copy or manifest')
a.destination.mkdir(parents=True)
data=subprocess.check_output(['git','archive',commit,'include','src','tests','apps','Makefile'],cwd=a.repo)
with tarfile.open(fileobj=io.BytesIO(data)) as archive:
    archive.extractall(a.destination,filter='data')
source_hashes={str(f.relative_to(a.destination)):hashlib.sha256(f.read_bytes()).hexdigest()
               for root in ('include','src','tests','apps') for f in sorted((a.destination/root).rglob('*')) if f.is_file()}
bench=a.destination/'apps/gate1_bench.cpp'
original=bench.read_text()
changed=original.replace('using namespace voxics;','extern "C" void moncontrol(int);\n\nusing namespace voxics;',1)
changed=changed.replace('int main(int argc,char** argv) {','int main(int argc,char** argv) {\n    moncontrol(0);',1)
needle='                const auto metrics=world.step();'
assert changed.count(needle)==1
changed=changed.replace(needle,'                moncontrol(1);\n'+needle+'\n                moncontrol(0);',1)
needle='            } catch(const std::exception& e) { fault=e.what();break; }'
assert changed.count(needle)==1
changed=changed.replace(needle,'            } catch(const std::exception& e) { moncontrol(0);fault=e.what();break; }',1)
bench.write_text(changed)
manifest={'diagnostic_only':True,'frozen_engine_commit':commit,'destination':str(a.destination),
          'original_source_sha256':source_hashes,'instrumented_benchmark_sha256':hashlib.sha256(bench.read_bytes()).hexdigest(),
          'modifications':['Declare glibc moncontrol','Disable profiling at main entry','Enable only around each forward World::step','Disable immediately after step or its exception'],
          'physics_source_changed':False,'sampling_scope':'Forward physics only, excluding setup, observers, reset and replay.'}
a.manifest.write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps({'destination':str(a.destination),'source_files':len(source_hashes),'physics_source_changed':False}))
