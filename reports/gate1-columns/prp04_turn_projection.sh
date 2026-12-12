#!/usr/bin/env bash
# Run in the C5 tree. Inputs are absolute or relative to that checkout.
set -eu
test "$(git rev-parse HEAD^{tree})" = 1dfaa726ba1bf27f9a39e122b43edf47ff979dac
test -z "$(git status --porcelain)"
d="$1"
tools="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONPATH="$PWD/reports/gate1-columns"
for action in compile run report;do
  python3 "$tools/prp04_turn_projection.py" "$d/turn-projection" "$d/baseline" "$d/c5-compare.json" "$action" >"$d/c6-$action.json"
done
