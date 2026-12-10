#!/usr/bin/env bash
# Linux scratch-only paired diagnostic; not invoked by the default build or CI.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
out="${1:-$(mktemp -d)}"
mkdir -p -- "$out"
out="$(cd -- "$out" && pwd)"
cpu="${2:-$(python3 -c 'import os; print(min(os.sched_getaffinity(0)))')}"
compiler="${CXX:-g++}"
source_dir="$root/reports/fracture-profile"
build="$out/build"
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DVOXICS_LAB_GATE2_TOY=ON
cmake --build "$build" -j2 --target voxics_lab_support_graph
python3 "$source_dir/instrument.py" "$root" "$out/instrumented"
taskset -c "$cpu" python3 -c 'import os; print("pinned execution CPU:",os.sched_getaffinity(0))'
lib=("$build/libvoxics_lab_support_graph.a" "$build/libvoxics_lab_live_split.a"
     "$build/libvoxics_lab_fragments.a" "$build/libvoxics_lab_connectivity.a" "$build/libvoxics.a")
flags=(-O3 -DNDEBUG -std=c++20 -ffp-contract=off "-I$root/include" "-I$source_dir" -pthread)
"$compiler" "${flags[@]}" "$source_dir/profile.cpp" "${lib[@]}" -o "$out/profile-plain"
"$compiler" "${flags[@]}" "$source_dir/profile.cpp" "$out/instrumented/"{support_graph,live_split,collision}.cpp \
  "${lib[@]}" -o "$out/profile-phases"
taskset -c "$cpu" "$out/profile-plain" > "$out/paired-plain.csv"
taskset -c "$cpu" "$out/profile-phases" > "$out/paired-phases.csv"
python3 "$source_dir/summarize.py" "$out/paired-plain.csv" "$out/paired-phases.csv" | tee "$out/summary.csv"
printf 'Paired diagnostic receipts: %s\n' "$out"
