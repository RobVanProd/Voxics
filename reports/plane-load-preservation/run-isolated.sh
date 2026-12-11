#!/usr/bin/env bash
# Small-fixture falsification only; no production sources or thresholds change.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
here="$root/reports/plane-load-preservation"
old="$root/reports/slab-sleep-diagnosis"
out="${1:-$(mktemp -d)}"
mkdir -p "$out"
out="$(cd -- "$out" && pwd)"
lib="$out/build"
"${CMAKE:-cmake}" -S "$root" -B "$lib" -DCMAKE_BUILD_TYPE=Release -DVOXICS_LAB_GATE2_TOY=ON -DVOXICS_LAB_REPLAY=ON
"${CMAKE:-cmake}" --build "$lib" -j2 --target voxics_replay
python3 "$here/velocity-polish.py" "$root/src/world.cpp" "$out/world-polish.cpp"
python3 "$old/instrument.py" "$out/world-polish.cpp" "$out/world-polish-probe.cpp"
python3 "$old/instrument.py" "$root/src/world.cpp" "$out/world-stock-probe.cpp"
python3 "$here/relative-frame.py" "$root/src/plane.cpp" "$out/plane-relative.cpp"
flags=(-O3 -DNDEBUG -std=c++20 -ffp-contract=off "-I$root/include" "-I$old" -pthread)
libs=("$lib/libvoxics_lab_support_graph.a" "$lib/libvoxics_lab_live_split.a"
      "$lib/libvoxics_lab_fragments.a" "$lib/libvoxics_lab_connectivity.a" "$lib/libvoxics.a")
"${CXX:-g++}" "${flags[@]}" "$old/observe.cpp" "$out/world-polish-probe.cpp" "${libs[@]}" -o "$out/polish"
"${CXX:-g++}" "${flags[@]}" "$old/observe.cpp" "$out/world-stock-probe.cpp" "$out/plane-relative.cpp" "${libs[@]}" -o "$out/relative"
for mode in polish relative; do
    for c in both mixed compact origin offset shifted flat; do
        "$out/$mode" "$c" 4 forward "$out/$mode-$c"
    done
done
