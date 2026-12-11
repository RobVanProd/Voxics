#!/usr/bin/env bash
# Build a separate instrumented work tree. No changes to checkout sources.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
here="$root/reports/plane-support-epoch"
old="$root/reports/plane-native-slot-shadow"
base="$root/reports/plane-residual-support"
out="${1:-$(mktemp -d)}"
mkdir -p "$out"
out="$(cd -- "$out" && pwd)"
mkdir -p "$out/"{source,archive,shadow,context,preflight,stage,invariant}
git -C "$root" archive HEAD | tar -x -C "$out/source"
python3 "$base/build.py" "$root" "$out/archive"
python3 "$base/build-resolve.py" "$out/archive"
python3 "$old/build.py" "$root" "$out/shadow" "$out/archive"
python3 "$here/add-context.py" "$out/shadow/world.cpp" "$out/context/world.cpp"
python3 "$here/activate.py" "$out/context/world.cpp" "$out/preflight/world.cpp"
cp "$out/shadow/"{plane.cpp,shadow.hpp} "$out/preflight/"
python3 "$root/reports/plane-load-preservation/relative-frame.py" "$root/src/plane.cpp" "$out/relative.cpp"
python3 "$here/add-epoch.py" "$out/source" "$out/stage" "$out/preflight" "$out/relative.cpp"
cp "$out/stage/"{plane.cpp,world.cpp,shadow.hpp} "$out/source/src/"
if [[ "${VOXICS_ALSO_STOCK_TRIGGER:-0}" != 1 ]]; then
    python3 "$here/canonical-entry.py" "$out/source/src" "$out/invariant"
    python3 "$here/canonical-endpoints.py" "$out/invariant/plane.cpp" "$out/source/src/plane.cpp"
    cp "$out/invariant/world.cpp" "$out/source/src/world.cpp"
fi
sed -i 's/            std::cerr<<std::setprecision(17)<<"PREFLIGHT,"/            if(std::getenv("VOXICS_SUPPORT_EPOCH_TRACE"))std::cerr<<std::setprecision(17)<<"PREFLIGHT,"/' "$out/source/src/world.cpp"
sed -i '/#include <tuple>/a #include <cstdlib>' "$out/source/src/world.cpp"

sed -i '/#include <tuple>/a #include <utility>' "$out/source/src/world.cpp"
src="$out/source"
obs="$src/reports/slab-sleep-diagnosis"
lib="$out/build"
cxx="${CXX:-g++}"
flags=(-O3 -std=c++20 -DNDEBUG -ffp-contract=off "-I$src/include" "-I$src/src" "-I$src/tests" "-I$obs" -pthread)
"${CMAKE:-cmake}" -S "$src" -B "$lib" -DCMAKE_BUILD_TYPE=Release -DVOXICS_LAB_GATE2_TOY=ON -DVOXICS_LAB_REPLAY=ON
"${CMAKE:-cmake}" --build "$lib" -j3
"${CTEST:-ctest}" --test-dir "$lib" --output-on-failure -j2
for test in epoch-lifecycle translation-matrix translation-matrix-expanded dynamic-exit; do
    "$cxx" "${flags[@]}" "$here/$test.cpp" "$lib/libvoxics.a" -o "$out/$test"
    VOXICS_SUPPORT_EPOCH_TRACE=1 "$out/$test" > "$out/$test.out" 2> "$out/$test.log"
done
python3 "$obs/instrument.py" "$src/src/world.cpp" "$out/probe.cpp"
libs=("$lib/libvoxics_lab_support_graph.a" "$lib/libvoxics_lab_live_split.a" "$lib/libvoxics_lab_fragments.a"
      "$lib/libvoxics_lab_connectivity.a" "$lib/libvoxics.a")
"$cxx" "${flags[@]}" "$obs/observe.cpp" "$out/probe.cpp" "${libs[@]}" -o "$out/toys"
for c in both mixed compact origin offset shifted flat; do
    for t in 1 4; do
        VOXICS_SUPPORT_EPOCH_TRACE=1 "$out/toys" "$c" "$t" forward "$out/$c-$t" > "$out/$c-$t.stdout" 2> "$out/$c-$t.log"
    done
    for f in frames contacts sleep substeps; do cmp "$out/$c-1/$f.csv" "$out/$c-4/$f.csv"; done
done
for workers in 1 4; do
    code=0
    VOXICS_SUPPORT_EPOCH_TRACE=1 "$lib/gate1_bench" --output "$out/gate-$workers" --fixture infinite-plane-v2 --count 216 --frames 360 --seed 1448040521 --substeps 4 --threads "$workers" > "$out/gate-$workers.log" 2>&1 || code=$?
    [[ "$code" -le 1 ]]
done
if [[ "${VOXICS_ALSO_STOCK_TRIGGER:-0}" != 1 ]]; then
    python3 "$here/final-summary.py" "$out" "$here/frozen-stock-hashes.csv" \
        "$out/translation-matrix-expanded.out" > "$out/final-summary.json"
fi
