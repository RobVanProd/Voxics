#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
p="$root/reports/slab-sleep-diagnosis"
prior="$root/reports/plane-residual-support"
here="$root/reports/plane-native-slot-shadow"
out="${1:-$(mktemp -d)}"
mkdir -p "$out"
out="$(cd -- "$out" && pwd)"
lib="$out/build"
mkdir -p "$out/"{archive,shadow,projected}
"${CMAKE:-cmake}" -S "$root" -B "$lib" -DCMAKE_BUILD_TYPE=Release -DVOXICS_LAB_GATE2_TOY=ON -DVOXICS_LAB_REPLAY=ON
"${CMAKE:-cmake}" --build "$lib" -j2 --target voxics_replay
python3 "$prior/build.py" "$root" "$out/archive"
python3 "$prior/build-resolve.py" "$out/archive"
python3 "$here/build.py" "$root" "$out/shadow" "$out/archive"
python3 "$here/add-projection.py" "$out/shadow" "$out/projected"
cp "$out/shadow/"{shadow.hpp,plane.cpp} "$out/projected/"
flags=(-O3 -DNDEBUG -std=c++20 -ffp-contract=off "-I$root/include" "-I$root/tests" "-I$p" -pthread)
libs=("$lib/libvoxics_lab_support_graph.a" "$lib/libvoxics_lab_live_split.a" "$lib/libvoxics_lab_fragments.a"
      "$lib/libvoxics_lab_connectivity.a" "$lib/libvoxics.a")
cxx="${CXX:-g++}"
python3 "$p/instrument.py" "$root/src/world.cpp" "$out/stock-probe.cpp"
"$cxx" "${flags[@]}" "$p/observe.cpp" "$out/stock-probe.cpp" "${libs[@]}" -o "$out/stock-toys"
"$cxx" "${flags[@]}" "$root/apps/gate1_bench.cpp" "$lib/libvoxics.a" -o "$out/stock-bench"
for mode in shadow projected; do
    d="$out/$mode"
    python3 "$p/instrument.py" "$d/world.cpp" "$d/probe.cpp"
    "$cxx" "${flags[@]}" "$p/observe.cpp" "$d/probe.cpp" "$d/plane.cpp" "${libs[@]}" -o "$d/toys"
    "$cxx" "${flags[@]}" "$root/apps/gate1_bench.cpp" "$d/world.cpp" "$d/plane.cpp" "$lib/libvoxics.a" -o "$d/gate"
    for c in both mixed compact origin offset shifted flat; do
        if [[ "$mode" == shadow ]]; then "$out/stock-toys" "$c" 1 forward "$out/stock-$c"; fi
        for workers in 1 4; do
            "$d/toys" "$c" "$workers" forward "$d/$c-$workers" > "$d/$c-$workers.stdout" 2> "$d/$c-$workers.log"
            for f in frames sleep contacts substeps; do cmp "$d/$c-$workers/$f.csv" "$out/stock-$c/$f.csv"; done
        done
    done
done
run_gate() {
    local executable="$1" destination="$2" workers="$3" code=0
    "$executable" --output "$destination" --fixture infinite-plane-v2 --count 216 --frames 360 --seed 1448040521 --substeps 4 --threads "$workers" > "$destination.log" 2>&1 || code=$?
    [[ "$code" -le 1 ]]
}
run_gate "$out/stock-bench" "$out/stock-gate" 4
run_gate "$out/shadow/gate" "$out/shadow/gate-1" 1
run_gate "$out/shadow/gate" "$out/shadow/gate-4" 4
run_gate "$out/projected/gate" "$out/projected/gate-4" 4
python3 "$here/summarize.py" "$out/shadow" "$out/projected" "$out/stock-gate" > "$out/summary.json"
