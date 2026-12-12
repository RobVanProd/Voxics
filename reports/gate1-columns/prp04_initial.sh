#!/usr/bin/env bash
# Diagnostic scripts can be copied into reports/gate1-columns or run with
# PYTHONPATH pointing there. Run the native commands on the clean C01 tree.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
tools="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
f=reports/gate1-columns
export PYTHONPATH="$PWD/$f"
d=build/coverage-c01
test -z "$(git status --porcelain)"
make -j2
make test
make -j2 research-fixed
make research-policy-check
mkdir "$d"
python3 scripts/run_cycle5_column.py --label prp04-c01-column --research-fixed-work --research-collision-coverage
mv reports/prp04-c01-column.{json,manifest.json,log} reports/prp04-c01-column-{bodies,ticks}.csv "$d/"
python3 "$f/prp04_live.py" "$d" mandatory h6 i5 h2 h3 h7 i1 i4 i7 i0 i2 i3 i6 h0 h1 h4 h5 --workers 4
for section in nine transfer; do
    python3 "$f/prp04_controls.py" "$d" "$section" --workers 4 > "$d/c01-first-$section.json"
done
VOXICS_PRP02_FIXED_WORK=ON bash scripts/run_research_correctness.sh "$d/ci"
python3 "$f/prp04_repeat.py" "$d/repeat" "$d/ci" > "$d/repeat.json"
python3 "$tools/prp04_origin.py" "$d" compile i5 h6 h7 h2 h3
python3 "$tools/prp04_initial.py" "$d" >"$d/first.json"
python3 "$tools/prp04_quiet_clock.py" "$d" >"$d/quiet-clock.json"
