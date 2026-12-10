#!/usr/bin/env bash
# Scratch instrumentation and an intentionally rejected ranking trial.
# Nothing here alters the engine translation units or default build.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
src="$root/reports/slab-sleep-diagnosis"
out="${1:-$(mktemp -d)}"
mkdir -p -- "$out"
out="$(cd -- "$out" && pwd)"
cpus="${2:-$(python3 -c 'import os; a=sorted(os.sched_getaffinity(0)); assert len(a)>=4; print(*a[:4],sep=",")')}"
build="$out/build"
"${CMAKE:-cmake}" -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DVOXICS_LAB_GATE2_TOY=ON -DVOXICS_LAB_REPLAY=ON
"${CMAKE:-cmake}" --build "$build" -j2 --target voxics_replay
libs=("$build/libvoxics_lab_support_graph.a" "$build/libvoxics_lab_live_split.a"
      "$build/libvoxics_lab_fragments.a" "$build/libvoxics_lab_connectivity.a" "$build/libvoxics.a")
compiler="${CXX:-g++}"
common=(-O3 -DNDEBUG -std=c++20 -ffp-contract=off "-I$root/include" "-I$src" -pthread)
python3 "$src/instrument.py" "$root/src/world.cpp" "$out/world-probe.cpp"
python3 "$src/rank_trial.py" "$root" "$out/rank-shadow"
"$compiler" "${common[@]}" "$src/observe.cpp" "$out/world-probe.cpp" "${libs[@]}" -o "$out/observe"
"$compiler" "${common[@]}" "$src/observe.cpp" "$out/world-probe.cpp" "$out/rank-shadow/"{plane,manifold}.cpp \
    "${libs[@]}" -o "$out/observe-rank"
taskset -c "$cpus" python3 -c 'import os; a=sorted(os.sched_getaffinity(0)); assert len(a)==4; print("affinity:",a)' | tee "$out/affinity.log"
for case in both mixed settled; do
    code=0
    taskset -c "$cpus" "$build/voxics_replay" --batch-checkpoint "$case" reuse --threads 4 \
        > "$out/$case-reuse-t4.jsonl" || code=$?
    if [ "$case" = settled ]; then test "$code" = 0; else test "$code" = 3; fi
done
for case in both mixed compact origin offset shifted flat; do
    taskset -c "$cpus" "$out/observe" "$case" 4 forward "$out/$case"
    taskset -c "$cpus" "$out/observe-rank" "$case" 4 forward "$out/rank-$case"
done
for case in both mixed compact; do
    taskset -c "$cpus" "$out/observe" "$case" 1 reverse "$out/$case-serial"
    taskset -c "$cpus" "$out/observe-rank" "$case" 1 reverse "$out/rank-$case-serial"
done
python3 "$src/analyze.py" "$out" > "$out/summary.json"
printf 'Verified native sleep and contact receipts: %s\n' "$out/summary.json"
