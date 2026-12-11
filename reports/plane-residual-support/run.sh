#!/usr/bin/env bash
# Scratch engine substitutions only. Existing sources and default build unchanged.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
here="$root/reports/plane-residual-support"
prior="$root/reports/slab-sleep-diagnosis"
out="${1:-$(mktemp -d)}"
mkdir -p "$out"
out="$(cd -- "$out" && pwd)"
lib="$out/build"
"${CMAKE:-cmake}" -S "$root" -B "$lib" -DCMAKE_BUILD_TYPE=Release -DVOXICS_LAB_GATE2_TOY=ON -DVOXICS_LAB_REPLAY=ON
"${CMAKE:-cmake}" --build "$lib" -j2 --target voxics_replay
python3 "$here/build.py" "$root" "$out"
python3 "$here/build-supplement.py" "$out"
python3 "$here/build-resolve.py" "$out"
python3 "$here/merge-workers.py" "$out"
for s in world-supplement world-resolve-workers; do python3 "$prior/instrument.py" "$out/$s.cpp" "$out/$s-probe.cpp"; done
flags=(-O3 -DNDEBUG -std=c++20 -ffp-contract=off "-I$root/include" "-I$root/tests" "-I$prior" -pthread)
libs=("$lib/libvoxics_lab_support_graph.a" "$lib/libvoxics_lab_live_split.a" "$lib/libvoxics_lab_fragments.a"
      "$lib/libvoxics_lab_connectivity.a" "$lib/libvoxics.a")
cxx="${CXX:-g++}"
"$cxx" "${flags[@]}" "$prior/observe.cpp" "$out/world-supplement-probe.cpp" "$out/plane.cpp" "${libs[@]}" -o "$out/supplement"
"$cxx" "${flags[@]}" "$prior/observe.cpp" "$out/world-resolve-workers-probe.cpp" "$out/plane-resolve.cpp" "${libs[@]}" -o "$out/resolve"
for mode in supplement resolve; do
    for c in both mixed compact origin offset shifted flat; do
        "$out/$mode" "$c" 1 reverse "$out/$mode-$c-t1" 2> "$out/$mode-$c-t1.log"
        if [[ "$mode" == resolve ]]; then
            "$out/$mode" "$c" 4 forward "$out/$mode-$c-t4" 2> "$out/$mode-$c-t4.log"
            for f in frames contacts sleep substeps; do
                cmp "$out/$mode-$c-t1/$f.csv" "$out/$mode-$c-t4/$f.csv"
            done
        fi
    done
done
"$cxx" "${flags[@]}" "$root/apps/gate1_bench.cpp" "$lib/libvoxics.a" -o "$out/gate-stock"
"$cxx" "${flags[@]}" "$root/apps/gate1_bench.cpp" "$out/world.cpp" "$out/plane.cpp" "$lib/libvoxics.a" -o "$out/gate-census"
"$cxx" "${flags[@]}" "$root/apps/gate1_bench.cpp" "$out/world-resolve-workers.cpp" "$out/plane-resolve.cpp" "$lib/libvoxics.a" -o "$out/gate-resolve"
for run in stock-4 census-1 resolve-1 resolve-4; do
    mode="${run%-*}"; workers="${run##*-}"; code=0
    "$out/gate-$mode" --output "$out/$run" --fixture infinite-plane-v2 --count 216 --frames 360 --seed 1448040521 --substeps 4 --threads "$workers" > "$out/$run.log" 2>&1 || code=$?
    if [[ "$code" -gt 1 ]]; then exit "$code"; fi
done
python3 - "$out" <<'PY'
import csv,sys
from pathlib import Path
root=Path(sys.argv[1])
files={name:[r['state_hash'] for r in csv.DictReader((root/(name+'.csv')).open())] for name in ('stock-4','census-1','resolve-1','resolve-4')}
for name,v in files.items():
    assert len(v)==360 and v==files['stock-4'],name
print('Exact 360-tick stock, census, and 1/4-worker candidate parity')
PY
