#!/usr/bin/env bash
# Test support-row augmentation in scratch without changing engine sources.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
old="$root/reports/slab-sleep-diagnosis"
here="$root/reports/plane-load-preservation"
prior="$root/reports/plane-support-coverage"
out="${1:-$(mktemp -d)}"
mkdir -p "$out"
out="$(cd -- "$out" && pwd)"
build="$out/build"
cpus="${2:-$(python3 -c 'import os; a=sorted(os.sched_getaffinity(0)); assert len(a)>=4; print(*a[:4],sep=",")')}"
"${CMAKE:-cmake}" -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DVOXICS_LAB_GATE2_TOY=ON -DVOXICS_LAB_REPLAY=ON
"${CMAKE:-cmake}" --build "$build" -j2 --target voxics_replay
python3 "$old/instrument.py" "$root/src/world.cpp" "$out/world-probe.cpp"
python3 "$prior/build_shadows.py" "$root" "$out"
compiler="${CXX:-g++}"
flags=(-O3 -DNDEBUG -std=c++20 -ffp-contract=off "-I$root/include" "-I$old" "-I$here" "-I$prior" -pthread)
libs=("$build/libvoxics_lab_support_graph.a" "$build/libvoxics_lab_live_split.a" "$build/libvoxics_lab_fragments.a"
      "$build/libvoxics_lab_connectivity.a" "$build/libvoxics.a")
"$compiler" "${flags[@]}" "$old/observe.cpp" "$out/world-probe.cpp" "${libs[@]}" -o "$out/observe-stock"
"$compiler" "${flags[@]}" "$old/observe.cpp" "$out/world-audit.cpp" "$out/plane-audit.cpp" "${libs[@]}" -o "$out/observe-audit"
"$compiler" "${flags[@]}" "$old/observe.cpp" "$out/world-probe.cpp" "$out/plane-coverage.cpp" "${libs[@]}" -o "$out/observe-coverage"
"$compiler" "${flags[@]}" "-I$root/tests" "$root/apps/gate1_bench.cpp" "$build/libvoxics.a" -o "$out/gate-stock"
"$compiler" "${flags[@]}" "-I$root/tests" "$root/apps/gate1_bench.cpp" "$out/plane-coverage.cpp" "$build/libvoxics.a" -o "$out/gate-coverage"
taskset -c "$cpus" python3 -c 'import os; a=sorted(os.sched_getaffinity(0)); assert len(a)==4; print("affinity:",a)' > "$out/affinity.log"
for c in both mixed compact origin offset shifted flat; do
    taskset -c "$cpus" "$out/observe-stock" "$c" 4 forward "$out/stock-$c"
    taskset -c "$cpus" env VOXICS_TRIAL_PLANE_COVERAGE=0 "$out/observe-coverage" "$c" 4 forward "$out/off-$c-t4"
    taskset -c "$cpus" env VOXICS_TRIAL_PLANE_COVERAGE=1 "$out/observe-coverage" "$c" 1 reverse "$out/on-$c-t1"
    taskset -c "$cpus" env VOXICS_TRIAL_PLANE_COVERAGE=1 "$out/observe-coverage" "$c" 4 forward "$out/on-$c-t4"
    for k in contacts frames sleep substeps; do
        cmp "$out/off-$c-t4/$k.csv" "$out/stock-$c/$k.csv"
        cmp "$out/on-$c-t1/$k.csv" "$out/on-$c-t4/$k.csv"
    done
done
for c in origin offset; do
    printf '%s\n' 'tick,sub,a,b,feature,slot,separation,class,discovery_margin,base_margin,lx,ly,lz,px,py,pz,qw,qx,qy,qz,row_count' > "$out/$c-selection.csv"
    taskset -c "$cpus" "$out/observe-audit" "$c" 1 forward "$out/audit-$c" 2>> "$out/$c-selection.csv"
    for k in contacts frames sleep substeps; do cmp "$out/audit-$c/$k.csv" "$out/stock-$c/$k.csv"; done
done
for name in stock-t4 on-t4 on-t1 off-t4; do
    code=0; enable=0; threads=4; binary="$out/gate-coverage"
    case "$name" in on-*) enable=1;; stock-*) binary="$out/gate-stock";; esac
    case "$name" in *-t1) threads=1;; esac
    taskset -c "$cpus" env VOXICS_TRIAL_PLANE_COVERAGE="$enable" "$binary" --output "$out/gate-$name" \
        --fixture infinite-plane-v2 --count 216 --frames 360 --seed 1448040521 --substeps 4 --threads "$threads" \
        > "$out/gate-$name.log" 2>&1 || code=$?
    printf '%s\n' "$code" > "$out/gate-$name.exit"
done
python3 "$prior/assess.py" "$out" > "$out/summary.json"
echo "Wrote observed evidence and explicit acceptance result: $out/summary.json"
