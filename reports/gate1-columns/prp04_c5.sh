#!/usr/bin/env bash
# Run from the diagnostic C5 revision, after C1 and C4.
set -euo pipefail
cd "$(dirname -- "${BASH_SOURCE[0]}")/../.."
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
d=build/prp04-c1
f=reports/gate1-columns
mkdir "$d/other"
"$d/lead/project" 1549424321 34 129 165 > "$d/other/h6-34-lead.csv"
"$d/early/project" 1549424321 34 129 165 > "$d/other/h6-34-early.csv"
env P4_SEED=1549424321 P4_LO=129 P4_HI=165 P4_T=34 P4_TIP=0 "$d/probe/observe" full 4 --research-load-horizon >"$d/other/h6-extra.csv"
cases=(h6 h2 h3 i5 i1 mandatory i4 i7 h7 i0 i2 i3 i6 h0 h1 h4 h5)
python3 "$f/prp04_patch.py" "$d/patch" "$d/baseline" compile "${cases[@]}"
python3 "$f/prp04_patch.py" "$d/patch" "$d/baseline" report > "$d/c5-patch.json"
python3 "$f/prp04_transfer.py" "$d/transfer" "$d/baseline" compile "${cases[@]}"
while read -r name frame; do
  python3 "$f/prp04_transfer.py" "$d/transfer" "$d/baseline" "$name" --at "$frame"
done < <(python3 - "$d/c5-patch.json" <<'PY'
import json,sys
for k,v in json.load(open(sys.argv[1])).items():
    for t in sorted({x[0] for x in v["triggers"]}|({36} if k=='h6' else set())):
        if t!=34:print(k,t)
PY
)
python3 "$f/prp04_patch_report.py" "$d" >"$d/c5-compare.json"
