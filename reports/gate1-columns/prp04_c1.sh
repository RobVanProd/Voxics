#!/usr/bin/env bash
# On the C1 tree, GCC 14.2, Python 3 with NumPy. No changes to engine sources.
set -euo pipefail
cd "$(dirname -- "${BASH_SOURCE[0]}")/../.."
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
d=build/prp04-c1
f=reports/gate1-columns
test -z "$(git status --porcelain)"
make -j2 research-fixed
mkdir "$d"
python3 "$f/prp03_live.py" "$d/baseline" h6 h2 h3 i5 h7 mandatory i1 i4 i7 h0 h1 h4 h5 i0 i2 i3 i6 --workers 4
python3 "$f/prp04_capture.py" "$d/probe" "$d/baseline" compile h6 i5 h2 h3 i1 h7
python3 "$f/prp04_reproduce.py" "$d/baseline" > "$d/c1-base.json"
python3 "$f/prp04_reproduce.py" "$d/baseline" --probes "$d/probe" > "$d/c1-probe.json"
g++ -O3 -std=c++20 -ffp-contract=off -DNDEBUG -DVOXICS_PRP02_FIXED_WORK=1 -pthread -Iinclude \
  "$f/prp04_field.cpp" build/fixed-work/{brickmap,collision,manifold,narrowphase_executor}.o -o "$d/field"
python3 "$f/prp04_field.py" "$d/probe" "$d/field" > "$d/c1-field.json"
test -z "$(git status --porcelain)"
