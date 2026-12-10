#!/usr/bin/env bash
# Explicit scratch diagnostics, never called by a default build or CI.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
src="$root/reports/retained-fragment"
out="${1:-$(mktemp -d)}"
mkdir -p -- "$out"
out="$(cd -- "$out" && pwd)"
cpu="${2:-$(python3 -c 'import os; print(min(os.sched_getaffinity(0)))')}"
rounds="${3:-12}"
build="$out/build"
"${CMAKE:-cmake}" -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release
"${CMAKE:-cmake}" --build "$build" -j2 --target voxics_lab_live_split
libs=("$build/libvoxics_lab_live_split.a" "$build/libvoxics_lab_fragments.a"
      "$build/libvoxics_lab_connectivity.a" "$build/libvoxics.a")
compiler="${CXX:-g++}"
common=(-O3 -DNDEBUG -std=c++20 -ffp-contract=off "-I$root/include" "-I$root" "-I$src" -pthread)
"$compiler" "${common[@]}" "$src/profile.cpp" "${libs[@]}" -o "$out/plain"
python3 "$src/instrument.py" "$root" "$out/instrumented"
"$compiler" "${common[@]}" "$src/profile.cpp" "$out/instrumented/"{live_split,fragments,world}.cpp \
  "${libs[@]}" -o "$out/phases"
taskset -c "$cpu" python3 -c 'import os; a=sorted(os.sched_getaffinity(0)); assert len(a)==1; print("affinity:",a)' | tee "$out/affinity.log"
taskset -c "$cpu" "$out/plain" "$rounds" > "$out/paired-plain.csv"
taskset -c "$cpu" "$out/phases" "$rounds" > "$out/paired-phases.csv"
"$out/plain" verify > "$out/exact-guard.log"
python3 "$src/summarize.py" "$out/paired-plain.csv" "$out/paired-phases.csv" | tee "$out/summary.csv"
