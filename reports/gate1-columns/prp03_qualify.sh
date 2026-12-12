#!/usr/bin/env bash
# Reproduce PRP-03 Physics A. Use a clean checkout and a new ignored
# folder: never overwrite a failed test, trim a trace, or select a rerun.
set -euo pipefail
cd "$(dirname -- "${BASH_SOURCE[0]}")/../.."
f=reports/gate1-columns
d=build/prp03-qualify
mkdir -p build
mkdir "$d"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
test -z "$(git status --porcelain)"
make -j2
make test
make -j2 research-fixed
make research-policy-check
python3 scripts/run_cycle5_column.py --label prp03-a-column --research-fixed-work --research-linked-rubble
mv reports/prp03-a-column.{json,manifest.json,log} reports/prp03-a-column-{bodies,ticks}.csv "$d/"
test -z "$(git status --porcelain)"
VOXICS_PRP02_FIXED_WORK=ON bash scripts/run_research_correctness.sh "$d/ci"
python3 "$f/control_corpus.py" "$d/corpus" --fixed --horizon --linked --run > "$d/corpus.json"
python3 "$f/prp03_repeat.py" "$d/repeat" "$d/ci" > "$d/repeat.json"
c++ -Iinclude -Iapps -Itests -std=c++20 -O3 -DNDEBUG -ffp-contract=off -DVOXICS_PRP02_FIXED_WORK=1 \
    "$f/prp03_wake.cpp" "$d/ci/libvoxics.a" -pthread -o "$d/wake"
nine=(mandatory i1 i5 i4 i7 i0 i2 i3 i6)
blind=(h0 h1 h2 h3 h4 h5 h6 h7)
python3 "$f/prp03_live.py" "$d" "${nine[@]}" --workers 8 1 2 4
python3 "$f/prp03_controls.py" "$d" nine > "$d/nine.json"
python3 "$f/prp03_live.py" "$d" "${nine[@]}" --workers 4 8 2 1 --awake
python3 "$f/prp03_controls.py" "$d" awake > "$d/awake.json"
mkdir "$d/probes"
probe(){
  for n in 4 8 1 2; do
    "$d/wake" "$2" "$3" "$n" > "$d/probes/$1-$n.seq" 2> "$d/probes/$1-$n.log"
  done
}
probe mandatory 1448040521 205
probe i4 3099365970 208
probe i7 3198647345 187
probe i5 2069160437 209
python3 "$f/prp03_controls.py" "$d" wake > "$d/probes.json"
python3 "$f/prp03_tape.py" "$d/post" compile i1 i5 i4 i7 i4-awake i7-awake --linked "$d"
python3 "$f/prp03_dynamics.py" "$d/post" "$d" > "$d/post.json"
python3 "$f/prp03_live.py" "$d" "${blind[@]}" --workers 8 1 2 4
python3 "$f/prp03_live.py" "$d" "${blind[@]}" "${nine[@]}" --workers 4 --mode ref
python3 "$f/prp03_live.py" "$d" "${blind[@]}" --workers 8 2 1 --mode ref
python3 "$f/prp03_controls.py" "$d" transfer > "$d/transfer.json"
python3 "$f/prp03_controls.py" "$d" prior > "$d/prior.json"
python3 "$f/prp03_controls.py" "$d" prior-all > "$d/prior-all.json"
python3 "$f/prp03_controls.py" "$d" disabled > "$d/disabled.json"
# Post hoc sealed-case observations, never solver inputs.
for key in h2 h3 h6 h7;do
    python3 "$f/prp03_blind.py" "$d/post" "$d" --capture "$key"
done
python3 "$f/prp03_blind.py" "$d/post" "$d" > "$d/challenge.json"
for a in compile ref rub;do
    python3 "$f/prp03_coverage.py" "$d/coverage" "$d" "$a"
done
python3 "$f/prp03_coverage.py" "$d/coverage" "$d" read > "$d/coverage-read.json"
test -z "$(git status --porcelain)"
python3 "$f/prp03_closeout.py" "$d" > "$d/closeout.json"
# Print the grades without recoding exploratory failures as accepted.
python3 - "$d" <<'PY'
import json, sys
from pathlib import Path
ok=True
for name in ("nine","awake","transfer","prior-all","disabled"):
    r=json.loads((Path(sys.argv[1])/(name+".json")).read_text())
    print(name, r["passed"], "/", r["total"], "timing passes:", r["timing_passes"])
    if name in ("nine","awake"):
        ok &= r["passed"]==r["total"]==9
if not ok:
    raise SystemExit("physics regression")
print("Physics-only checks; see unfiltered native exit, timing and held-out criteria in the records.")
PY
