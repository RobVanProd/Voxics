#!/usr/bin/env bash
# Same untouched Physics A source and reference histories as C1.
set -euo pipefail
cd "$(dirname -- "${BASH_SOURCE[0]}")/../.."
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
d=build/prp04-c1
f=reports/gate1-columns
python3 "$f/prp04_lead.py" "$d/lead" "$d/baseline" compile h2 h3 i5 i1
python3 "$f/prp04_projection_report.py" "$d/lead" "$d/baseline" >"$d/c4-lead.json"
cases=(h2 h3 i5 i1 h6 mandatory i4 i7 h7 i0 i2 i3 i6 h0 h1 h4 h5)
python3 "$f/prp04_rock.py" "$d/rock" "$d/baseline" compile "${cases[@]}"
python3 "$f/prp04_rock.py" "$d/rock" "$d/baseline" report >"$d/c4-rock.json"
python3 "$f/prp04_early.py" "$d/early" "$d/baseline" compile "${cases[@]}"
python3 "$f/prp04_early.py" "$d/early" "$d/baseline" h6 --at 36
while read -r name frame; do
    python3 "$f/prp04_early.py" "$d/early" "$d/baseline" "$name" --at "$frame"
done < <(python3 - "$d/c4-rock.json" <<'PY'
import json,sys
for k,data in json.load(open(sys.argv[1])).items():
    for t in sorted({x[0] for x in data["arrivals"] if x[4] and x[7]>=-.0015 and x[11]>0} - {34}):
        print(k,t)
PY
)
python3 "$f/prp04_panel.py" "$d" >"$d/c4-panel.json"
