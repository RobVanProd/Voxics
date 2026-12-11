#!/usr/bin/env bash
# This reproduces scratch diagnostic interventions. It is not an engine switch.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
report="$root/reports/plane-single-slot-audit"
p="$root/reports/slab-sleep-diagnosis"
out="${1:-$(mktemp -d)}"
mkdir -p "$out"
out="$(cd -- "$out" && pwd)"
lib="$out/build"
"${CMAKE:-cmake}" -S "$root" -B "$lib" -DCMAKE_BUILD_TYPE=Release -DVOXICS_LAB_GATE2_TOY=ON -DVOXICS_LAB_REPLAY=ON
"${CMAKE:-cmake}" --build "$lib" -j2 --target voxics_replay
python3 "$report/build.py" "$root" "$out"
python3 "$p/instrument.py" "$out/world.cpp" "$out/probe.cpp"
flags=(-O3 -DNDEBUG -std=c++20 -ffp-contract=off "-I$root/include" "-I$p" -pthread)
libs=("$lib/libvoxics_lab_support_graph.a" "$lib/libvoxics_lab_live_split.a" "$lib/libvoxics_lab_fragments.a"
      "$lib/libvoxics_lab_connectivity.a" "$lib/libvoxics.a")
"${CXX:-g++}" "${flags[@]}" "$p/observe.cpp" "$out/probe.cpp" "$out/plane.cpp" "${libs[@]}" -o "$out/observe"
for c in origin offset shifted; do
    "$out/observe" "$c" 1 forward "$out/$c-stock"
    for slot in 0 2 54 108 162 999999; do
        VOXICS_AUDIT_FEATURE="$slot" "$out/observe" "$c" 1 forward "$out/$c-$slot"
    done
done
python3 "$report/assess.py" "$out" > "$out/summary.json"
python3 "$root/reports/plane-load-preservation/relative-frame.py" "$root/src/plane.cpp" "$out/relative-only.cpp"
python3 "$report/combine.py" "$out" "$out/relative-only.cpp"
python3 "$p/instrument.py" "$out/world-combine.cpp" "$out/probe-combine.cpp"
"${CXX:-g++}" "${flags[@]}" "$p/observe.cpp" "$out/probe-combine.cpp" "$out/plane-combine.cpp" "${libs[@]}" -o "$out/observe-combine"
for c in origin offset shifted; do
    for slot in 0 54 162; do
        VOXICS_AUDIT_FEATURE="$slot" "$out/observe-combine" "$c" 1 forward "$out/combined-$c-$slot"
    done
done
python3 "$report/assess-combined.py" "$out" > "$out/combined.json"
