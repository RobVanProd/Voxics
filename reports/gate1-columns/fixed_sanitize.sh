#!/usr/bin/env bash
# Extended R9 correctness check ONLY: retained sanitizer build, not a timing claim.
set -euo pipefail
d=build/r9/san
out=$d/checked
test ! -e "$out"
mkdir "$out"
date -u > "$out/start"
git rev-parse HEAD HEAD^{tree} > "$out/source.ids"
sha256sum src/{brickmap,collision,manifold,plane,world,narrowphase_executor}.cpp include/voxics/world.hpp \
  apps/gate1_bench.cpp apps/gate1_block_report.hpp tests/overlap_oracle.hpp "$d/libvoxics.a" > "$out/sources.sha256"
grep -Fxq VOXICS_PRP02_FIXED_WORK:BOOL=ON "$d/CMakeCache.txt"
grep -Fxq VOXICS_SANITIZERS:BOOL=ON "$d/CMakeCache.txt"
cmake --build "$d" --target gate1_bench -j2 > "$out/make.log" 2>&1
sha256sum "$d/gate1_bench" > "$out/exe.sha256"
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=1
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
test "$("$d/gate1_bench" --execution-policy --check-only)" = fixed
ret=0
"$d/gate1_bench" --output "$out/checked" --count 216 --frames 360 --seed 1448040521 \
  --fixture infinite-plane-v2 --threads 4 --substeps 4 --research-load-horizon \
  >"$out/checked.log" 2>"$out/checked.err" || ret=$?
echo "$ret" > "$out/exit"
sha256sum --check "$out"/{sources,exe}.sha256
test "$ret" = 1
test ! -s "$out/checked.err"
date -u > "$out/end"
tail -n1 "$out/checked.log"
