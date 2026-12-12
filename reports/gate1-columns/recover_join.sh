#!/usr/bin/env bash
# Run from root in a clean R4B-based checkout with no prior build/
# or reports/prp02-r4b-block-* . No benchmark data is overwritten.
set -euo pipefail
if [[ -e build ]] || compgen -G 'reports/prp02-r4b-block-*' >/dev/null || \
   compgen -G 'reports/prp02-recovery-check*' >/dev/null; then
    echo "Use a fresh checkout for replay." >&2
    exit 2
fi
f=reports/gate1-columns
make -j2
make test
python3 scripts/run_cycle5_column.py --label prp02-recovery-check --research-load-horizon
mv reports/prp02-recovery-check* build/
d=build/prp02-r4b; mkdir "$d"
date -u
for n in 1 2 4 8;do
  p=prp02-r4b-block-$n
  rc=0;time python3 scripts/run_gate.py --label "$p" --threads "$n" --research-load-horizon > "build/$p.recovery.log" 2>&1 ||rc=$?
  test "$rc" -eq 1 || test "$rc" -eq 0
  mv reports/"$p"{.log,.json,.manifest.json,.csv,-peak-sat.json,-peak-floor.json} "$d/"
  python3 - "$d/$p.json" <<'PY'
import sys,json
r=json.load(open(sys.argv[1]))
if not (r['complete'] and r['replay_bit_identical'] and r['reset_exact'] and r['final_sleeping']==216 and abs(r['max_independent_voxel_overlap_m']-.0225100462827)<1e-12): raise RuntimeError('physical reference mismatch')
print(r['threads'],r['completed_ticks'],r['final_sleeping'],r['max_independent_voxel_overlap_m'])
PY
done
date -u
python3 "$f/pair_capture.py" export build/r5/export
c++ -std=c++20 -DNDEBUG -O3 -ffp-contract=off -Wall -Wextra -Wpedantic -Iinclude -Itests "$f/pair_replay.cpp" build/{brickmap,collision,manifold,plane,world,narrowphase_executor}.o -pthread -o build/r5/pair_replay
build/r5/pair_replay build/r5/export raw >build/r5/raw.out
sha256sum build/r5/export/{calls,witnesses}.bin
date -u
python3 "$f/pair_exact.py" build/r5h base base
python3 "$f/pair_exact.py" build/r5h all single axial compact
python3 "$f/reduce_variants.py" build/r5i3 prepare
python3 "$f/reduce_variants.py" build/r5i3 cg coarse groups --base build/r5h/all
python3 "$f/patch_variants.py" build/r5i3/cg build/r5j2/combo hoist scalar slope
python3 "$f/exit_variants.py" build/r5j2/combo build/r5l2/lookup lookup
sha256sum build/r5l2/lookup/{collision,manifold}.{cpp,o}
date -u
build/r5l2/lookup/run build/r5/export raw >build/r5l2/lookup/raw.out
python3 "$f/post_capture.py" build/r5p/export build/prp02-r4b
( cd build
  sha256sum -c - <<'SUMS'
bbb6f4ad6384a2eeb5d4821e4cbfcf87ab5ff8defad0a7a29d42446c79771bb8  r5/export/calls.bin
7b43bad43dd276a93120ca3bdaef55470a9aec01f2735707de5fafcfd7d01444  r5/export/witnesses.bin
5c226f1d644c839bc1514e69a9f98ade960872aa0c66795461656e385c43661d  r5p/export/post.bin
0d7a44b96a7f86444ce733d2d5a09261dc80b8d72aaff719e7315d52a7e6c52f  r5p/export/velocity.bin
5e16f62a02196b2b5a11a2e89a59a7cc1b5317140cf2ec07d7a834e5ed5f8f27  r5l2/lookup/collision.cpp
1a5ac1e6799faa1a1f1dd842fc5881017a9e369de321bc1717b01117542f237f  r5l2/lookup/manifold.cpp
SUMS
)
