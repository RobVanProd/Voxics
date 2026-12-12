#!/usr/bin/env bash
# Requires the C1 baseline directory and unmodified Physics A engine.
set -euo pipefail
cd "$(dirname -- "${BASH_SOURCE[0]}")/../.."
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
d=build/prp04-c1
f=reports/gate1-columns
python3 "$f/prp04_projection.py" "$d/project" "$d/baseline" compile h6 h2 h3 i5 i1
python3 "$f/prp04_projection_report.py" "$d/project" "$d/baseline" >"$d/c3-projection.json"
