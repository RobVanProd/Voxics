#!/usr/bin/env bash
# Passive-only C01 observer sequence. First finish all known live controls.
set -euo pipefail
tools="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
f=reports/gate1-columns
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONPATH="$PWD/$f"
d="${1:-build/coverage-c01}"
test "$(git rev-parse HEAD^{tree})" = fd7a4dd5bcb868ea61b8d104d6483a6998429b08
python3 "$tools/prp04_tip_tape.py" "$d" compile h6 h7 i5 h2
python3 "$tools/prp04_tip_tape.py" "$d" h6 h7 i5 --mode rub
python3 "$tools/prp04_tip_read.py" "$d" h6 h7 i5 h2 >"$d/tip.json"
python3 "$tools/prp04_floor_tape.py" "$d" compile h6 h7 i5
python3 "$tools/prp04_floor_tape.py" "$d" --awake h6 h7 i5
python3 "$tools/prp04_floor_tape.py" "$d" --mode rub i5
python3 "$tools/prp04_floor_tape.py" "$d" --mode rub --awake i5
python3 "$tools/prp04_floor_read.py" "$d" h6 h7 i5 i5-A >"$d/floor.json"
python3 "$tools/prp04_isolation.py" "$d" --run >"$d/isolation.json"
