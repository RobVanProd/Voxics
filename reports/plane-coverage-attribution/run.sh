#!/usr/bin/env bash
# Replay the two existing policies from exact legacy tapes; never compile into defaults.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
here="$root/reports/plane-coverage-attribution"
prior="$root/reports/plane-support-coverage"
out="${1:-$(mktemp -d)}"
archive="${2:?the original opposite-edge run directory (or its evidence ZIP gate directory) is required}"
cpus="${3:-$(python3 -c 'import os; a=sorted(os.sched_getaffinity(0)); assert len(a)>0; print(*a[:4],sep=",")')}"
mkdir -p "$out/a" "$out/b"
out="$(cd -- "$out" && pwd)"
"${CMAKE:-cmake}" -S "$root" -B "$out/build" -DCMAKE_BUILD_TYPE=Release
"${CMAKE:-cmake}" --build "$out/build" -j2 --target voxics
python3 "$here/build_observer.py" "$root" "$out"
"${CXX:-g++}" -O3 -DNDEBUG -std=c++20 -ffp-contract=off "-I$root/include" "-I$root/tests" "-I$here" "-I$prior" -pthread \
    "$out/"{bench,world,plane}.cpp "$out/build/libvoxics.a" -o "$out/observe-gate"
for mode in a b; do
    n=0; [ "$mode" = a ] || n=1
    code=0
    taskset -c "$cpus" env VOXICS_CONTACT_ATTRIBUTION_DIR="$out/$mode" VOXICS_TRIAL_PLANE_COVERAGE="$n" "$out/observe-gate" \
      --output "$out/$mode/bench" --fixture infinite-plane-v2 --count 216 --frames 360 --seed 1448040521 --substeps 4 \
      --threads 1 > "$out/$mode/run.log" 2>&1 || code=$?
    echo "$code" > "$out/$mode/exit"
    test "$code" = 1
done
python3 "$here/analyze.py" "$out" "$archive" > "$out/summary.json"
echo "Verified parity and wrote attribution summary: $out/summary.json"
