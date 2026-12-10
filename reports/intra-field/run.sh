#!/usr/bin/env bash
# Opt-in Linux diagnostic. No default or CI timing gates depend on this tool.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
src="$root/reports/intra-field"
out="${1:-$(mktemp -d)}"
mkdir -p -- "$out"
out="$(cd -- "$out" && pwd)"
cpus="${2:-$(python3 -c 'import os; a=sorted(os.sched_getaffinity(0)); assert len(a)>=4; print(*a[:4],sep=",")')}"
reps="${3:-12}"
build="$out/build"
"${CMAKE:-cmake}" -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DVOXICS_LAB_GATE2_TOY=ON
"${CMAKE:-cmake}" --build "$build" -j2 --target voxics_lab_support_graph
libs=("$build/libvoxics_lab_support_graph.a" "$build/libvoxics_lab_live_split.a"
      "$build/libvoxics_lab_fragments.a" "$build/libvoxics_lab_connectivity.a" "$build/libvoxics.a")
compiler="${CXX:-g++}"
common=(-O3 -DNDEBUG -std=c++20 -ffp-contract=off "-I$root/include" "-I$root" -pthread)
"$compiler" "${common[@]}" "$src/paired_driver.cpp" "${libs[@]}" -o "$out/paired-profile"
python3 "$src/instrument.py" "$root/src/collision.cpp" "$out/collision-probe.cpp"
"$compiler" "${common[@]}" -DINTRA_FIELD_PROBE "$src/paired_driver.cpp" "$out/collision-probe.cpp" \
  "${libs[@]}" -o "$out/paired-probe"
taskset -c "$cpus" python3 -c 'import os; a=sorted(os.sched_getaffinity(0)); assert len(a)==4; print("affinity:",a)' | tee "$out/affinity.log"
taskset -c "$cpus" "$out/paired-profile" "$reps" > "$out/paired.csv"
taskset -c "$cpus" "$out/paired-profile" verify > "$out/field-parity.log"
taskset -c "$cpus" "$out/paired-probe" counts > "$out/actual-work.log"
taskset -c "$cpus" "$out/paired-probe" fault > "$out/worker-failure.log"
python3 "$src/summarize.py" "$out/paired.csv" "$out/actual-work.log" | tee "$out/summary.csv"
