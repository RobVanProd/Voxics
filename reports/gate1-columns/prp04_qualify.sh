#!/usr/bin/env bash
# Extend prp04_initial.sh in the same clean checkout with post-freeze
# diagnostics stored in this external folder. Do not overwrite observations.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
tools="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
f=reports/gate1-columns
export PYTHONPATH="$PWD/$f"
d="${1:-build/coverage-c01}"
test -z "$(git status --porcelain)"
test "$(git rev-parse HEAD^{tree})" = fd7a4dd5bcb868ea61b8d104d6483a6998429b08
known=(mandatory h6 i5 h2 h3 h7 i1 i4 i7 i0 i2 i3 i6 h0 h1 h4 h5)
for n in 1 2 4 8; do
    if [ "$n" != 4 ]; then
        python3 "$f/prp04_live.py" "$d" "${known[@]}" --workers "$n" --mode cov
    fi
    python3 "$f/prp04_live.py" "$d" "${known[@]}" --workers "$n" --mode rub
done
for mode in cov rub; do
    for section in nine transfer; do
        python3 "$f/prp04_controls.py" "$d" "$section" --mode "$mode" >"$d/$mode-$section.json"
    done
done
python3 "$tools/prp04_effect.py" "$d" >"$d/effect.json"
python3 "$f/prp04_corpus.py" "$d/corpus" --fixed --horizon --linked --run >"$d/corpus.json"
c++ -Iinclude -Iapps -Itests -std=c++20 -O3 -DNDEBUG -ffp-contract=off -DVOXICS_PRP02_FIXED_WORK=1 "$f/prp04_wake.cpp" "$d/ci/libvoxics.a" -pthread -o "$d/wake"
mkdir "$d/probes"
probe(){
    for n in 4 1 2 8; do
        "$d/wake" "$2" "$3" "$n" > "$d/probes/$1-$n.seq" 2> "$d/probes/$1-$n.log"
    done
}
probe i5 2069160437 209
probe mandatory 1448040521 205
probe i4 3099365970 208
probe i7 3198647345 187
python3 "$f/prp04_controls.py" "$d" wake >"$d/wakes.json"
python3 "$tools/prp04_origin.py" "$d" i5 h6 h7 h2 h3 --mode rub
python3 "$tools/prp04_origin_report.py" "$d" i5 h6 h7 h2 h3 >"$d/origin.json"
python3 "$tools/prp04_link.py" "$d" compile i5 h6 h7
python3 "$tools/prp04_link_report.py" "$d" >"$d/link.json"
python3 "$tools/prp04_neighbor.py" "$d" --run >"$d/neighbor.json"
