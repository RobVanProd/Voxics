#!/usr/bin/env bash
set -eu
d="${1:-build/coverage-c01}"
tools="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
export PYTHONPATH="$PWD/reports/gate1-columns" OPENBLAS_NUM_THREADS=1
for task in compile i5 h2 h3 h6 h7 mandatory i0 i1 i2 i3 i4 i6 i7 h0 h1 h4 h5;do
  python3 "$tools/prp04_finite_turn.py" "$d" "$task"
done
python3 "$tools/prp04_finite_turn.py" "$d" report >"$d/turn.json"
