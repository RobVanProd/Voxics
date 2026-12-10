#!/usr/bin/env bash
# Explicit local Linux diagnostic; never run by CMake defaults or CI.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
script="$root/reports/parallel-field-prep"
out="${1:-$(mktemp -d)}"
mkdir -p -- "$out"
out="$(cd -- "$out" && pwd)"
cpus="${2:-$(python3 -c 'import os; a=sorted(os.sched_getaffinity(0)); assert len(a)>=4; print(*a[:4],sep=",")')}"
reps="${3:-12}"
build="$out/build"
"${CMAKE:-cmake}" -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DVOXICS_LAB_GATE2_TOY=ON
"${CMAKE:-cmake}" --build "$build" -j2 --target voxics_lab_support_graph
lib=("$build/libvoxics_lab_support_graph.a" "$build/libvoxics_lab_live_split.a"
     "$build/libvoxics_lab_fragments.a" "$build/libvoxics_lab_connectivity.a" "$build/libvoxics.a")
compiler="${CXX:-g++}"
common=(-O3 -DNDEBUG -std=c++20 -ffp-contract=off "-I$root/include" "-I$root" -pthread)
"$compiler" "${common[@]}" "$script/paired_driver.cpp" "${lib[@]}" -o "$out/paired-profile"
python3 "$script/instrument_shadow.py" "$root/src/lab/live_split.cpp" "$out/live_split_shadow.cpp"
"$compiler" "${common[@]}" -DFIELD_PREP_SHADOW "$script/paired_driver.cpp" "$out/live_split_shadow.cpp" \
   "${lib[@]}" -o "$out/paired-shadow"
taskset -c "$cpus" python3 -c 'import os; a=sorted(os.sched_getaffinity(0)); assert len(a)==4; print("affinity:",a)' | tee "$out/affinity.log"
taskset -c "$cpus" "$out/paired-profile" "$reps" > "$out/paired.csv"
taskset -c "$cpus" "$out/paired-profile" verify > "$out/corpus-exact.log"
taskset -c "$cpus" "$out/paired-shadow" "$reps" > "$out/dispatch-only.csv"
taskset -c "$cpus" "$out/paired-shadow" fault > "$out/worker-injection.log"
python3 "$script/summarize.py" "$out/paired.csv" "$out/dispatch-only.csv" | tee "$out/summary.csv"
