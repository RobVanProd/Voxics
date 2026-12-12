#!/usr/bin/env bash
# Run inside the exact C5 build. Data folder contains C5 A runs plus c5-compare.json.
set -eu
test "$(git rev-parse HEAD^{tree})" = 1dfaa726ba1bf27f9a39e122b43edf47ff979dac
test -z "$(git status --porcelain)"
d="$1"
tools="$(cd -- "$(dirname -- "$0")" && pwd)"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONPATH="$PWD/reports/gate1-columns"
shift
if [ "$#" = 0 ]; then set -- compile run report; fi
for action in "$@";do
  extension=json; if [ "$action" = run ]; then extension=log; fi
  python3 "$tools/prp04_component.py" "$d/component" "$d/baseline" "$d/c5-compare.json" "$action" >"$d/c13-$action.$extension"
done
