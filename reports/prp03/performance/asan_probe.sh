#!/usr/bin/env bash
set -euo pipefail
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
d=build/prp03-asan
extra=()
if [[ ${1:-} == --atlas ]]; then
    d=build/prp03-asan-atlas
    extra+=(-DVOXICS_PRP03_STENCIL_ATLAS=ON)
fi
items=(floor_support_edits floor_support_impact floor_support_translations floor_support_overflow floor_support_slabs floor_support_native_debris rubble_repeat contact_blocks cycle4_wake cycle6_parallel fixed_history candidate_pool)
targets=(); for t in "${items[@]}";do targets+=("test_$t");done
date -u
cmake -S . -B "$d" "${extra[@]}" -DCMAKE_BUILD_TYPE=Release -DVOXICS_SANITIZERS=ON -DVOXICS_LAB_REPLAY=ON -DVOXICS_LAB_GATE2_TOY=ON -DVOXICS_PRP02_FIXED_WORK=ON -DVOXICS_PRP03_IMPACT_FRONT=ON '-DCMAKE_CXX_FLAGS_RELEASE=-O1 -DNDEBUG -g1 -D_GLIBCXX_ASSERTIONS -fno-sanitize-recover=all' '-DCMAKE_EXE_LINKER_FLAGS=-no-pie'
cmake --build "$d" --config Release --parallel 2 --target "${targets[@]}" gate1_bench
date -u
ctest --test-dir "$d" -C Release -j2 --output-on-failure -R "^($(IFS='|'; echo "${items[*]}"))$" --no-tests=error
date -u
out=$d/checked
mkdir "$out"
date -u > "$out/start"
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
"$d/gate1_bench" --execution-policy --check-only > "$out/policy"
sha256sum "$d/gate1_bench" > "$out/exe.sha"
ret=0
"$d/gate1_bench" --output "$out/checked" --count 216 --frames 360 --seed 1448040521 --fixture infinite-plane-v2 --threads 4 --substeps 4 --research-load-horizon > "$out/checked.log" 2>"$out/checked.err" || ret=$?
echo "$ret" > "$out/exit"
date -u > "$out/end"
sha256sum -c "$out/exe.sha"
test "$ret" = 1
test ! -s "$out/checked.err"
tail -n1 "$out/checked.log"
