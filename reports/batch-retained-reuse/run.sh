#!/usr/bin/env bash
# Independent local native diagnostic; never runs in default or timing-gate builds.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
src="$root/reports/batch-retained-reuse"
out="${1:-$(mktemp -d)}"
mkdir -p -- "$out"
out="$(cd -- "$out" && pwd)"
cpus="${2:-$(python3 -c 'import os; a=sorted(os.sched_getaffinity(0)); assert len(a)>=4; print(*a[:4],sep=",")')}"
rounds="${3:-12}"
build="$out/build"
"${CMAKE:-cmake}" -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DVOXICS_LAB_GATE2_TOY=ON
"${CMAKE:-cmake}" --build "$build" -j2 --target voxics_lab_support_graph
libs=("$build/libvoxics_lab_support_graph.a" "$build/libvoxics_lab_live_split.a" "$build/libvoxics_lab_fragments.a"
      "$build/libvoxics_lab_connectivity.a" "$build/libvoxics.a")
compiler="${CXX:-g++}"
common=(-O3 -DNDEBUG -std=c++20 -ffp-contract=off "-I$root/include" "-I$root" "-I$src" -pthread)
"$compiler" "${common[@]}" "$src/batch_profile.cpp" "${libs[@]}" -o "$out/paired"
python3 "$src/instrument.py" "$root" "$out/instrumented"
"$compiler" "${common[@]}" "$src/batch_profile.cpp" "$out/instrumented/"{live_split,collision}.cpp \
  "${libs[@]}" -o "$out/paired-probe"
taskset -c "$cpus" python3 -c 'import os; a=sorted(os.sched_getaffinity(0)); assert len(a)==4; print("affinity:",a)' | tee "$out/affinity.log"
taskset -c "$cpus" "$out/paired" "$rounds" > "$out/paired.csv"
taskset -c "$cpus" "$out/paired-probe" "$rounds" > "$out/paired-work.csv"
taskset -c "$cpus" "$out/paired" verify > "$out/exact.log"
python3 "$src/summarize.py" "$out/paired.csv" "$out/paired-work.csv" | tee "$out/summary.csv"
