#!/usr/bin/env bash
# Run on the C2 tree after prp04_c1.sh; each capture is read-only.
set -euo pipefail
cd "$(dirname -- "${BASH_SOURCE[0]}")/../.."
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
d=build/prp04-c1
f=reports/gate1-columns
cases=(h6 h2 h3 i5 i1 h7 mandatory i0 i2 i3 i4 i6 i7 h0 h1 h4 h5)
python3 "$f/prp04_census.py" "$d/census" "$d/baseline" compile "${cases[@]}"
python3 "$f/prp04_edges.py" "$d/census" "${cases[@]}" >"$d/c2-cases.json"
g++ -O3 -std=c++20 -ffp-contract=off -DNDEBUG -DVOXICS_PRP02_FIXED_WORK=1 -pthread -Iinclude -Isrc -Itests \
   "$f/prp04_compare.cpp" build/fixed-work/*.o -o "$d/compare"
python3 "$f/prp04_agreement.py" "$d/census" "$d/probe" "$d/compare" "$d/c2-cases.json" >"$d/c2-mask.json"
