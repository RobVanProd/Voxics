#!/usr/bin/env bash
# Replay R9's prerequisites in clean, distinct builds. No full 216-body benchmark.
set -euo pipefail
cd "$(dirname -- "${BASH_SOURCE[0]}")/../.."
old=$(cd -- "${1:?supply a clean R7H checkout}" && pwd)
test "$(git -C "$old" rev-parse HEAD)" = 530ae797759b47872b5cb9b6b9953b3d67354b69
test -z "$(git -C "$old" status --porcelain)"
test -z "$(git status --porcelain)"
make -C "$old" -j2 build/cycle5_column_check build/gate1_bench
d=build/r9
mkdir -p build
mkdir "$d"
date -u >"$d"/start
git rev-parse HEAD HEAD^{tree} > "$d"/source.ids
test -z "$(git status --porcelain)"
cmake --version|head -n1
( time ( make -j2 && make test && make research-policy-check ) ) > "$d"/make.log 2> "$d"/make.err & w=$!
( time VOXICS_PRP02_FIXED_WORK=OFF bash scripts/run_research_correctness.sh "$d"/ordinary > "$d"/ordinary.log 2>&1 ) 2>"$d"/ordinary.time & a=$!
( time VOXICS_PRP02_FIXED_WORK=ON bash scripts/run_research_correctness.sh "$d"/fixed > "$d"/fixed.log 2>&1 ) 2>"$d"/fixed.time & b=$!
for job in "$w" "$a" "$b";do code=0; wait "$job"||code=$?;echo "$job $code" | tee -a "$d"/tests.exits;done
tail -n 7 "$d"/{make.log,ordinary.log,fixed.log,make.err,ordinary.time,fixed.time}
date -u
test "$(awk '$2==0{n++}END{print n}' "$d/tests.exits")" = 3
root=$PWD
d=$root/build/r9
mkdir "$d"/column
for build in old ordinary fixed;do
  here=$root;args=()
  test "$build" != 'old' || here=$old
  test "$build" != 'fixed' || args+=(--research-fixed-work)
  for mode in stock block;do
    test "$mode" != block || args+=(--research-load-horizon)
    p=prp02-r9-$build-column-$mode
    (cd "$here"; test -z "$(git status --porcelain)";time python3 scripts/run_cycle5_column.py --label "$p" "${args[@]}") >"$d/$p.stdout" 2>"$d/$p.time"
    mv "$here"/reports/"$p"* "$d/column/"
  done
done

f=reports/gate1-columns
d=build/r9
for mode in ordinary fixed;do
  flags=()
  lib=build
  if test "$mode" = fixed;then flags=(-DVOXICS_PRP02_FIXED_WORK=1);lib=build/fixed-work;fi
  ( time ( c++ -std=c++20 -DNDEBUG -O3 -ffp-contract=off -Wall -Wextra -Wpedantic -Iinclude -Itests "${flags[@]}" "$f/observe.cpp" "$lib"/{brickmap,collision,manifold,plane,world,narrowphase_executor}.o -pthread -o "$d/observe-$mode" && python3 "$f/live_reduced.py" "$d/reduced-$mode" --run "$d/observe-$mode" --horizon >"$d/reduced-$mode.json" ) ) 2>"$d/reduced-$mode.err"
  tail -n 5 "$d/reduced-$mode.err"
done

python3 "$f/control_corpus.py" "$d/control" --run --fixed --horizon > "$d/control.json"
for mode in ordinary fixed;do
  python3 "$f/fixed_prereq.py" "$mode" "$d"
done
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=1
d=build/r9/san
mkdir "$d"
items=(floor_support_edits floor_support_impact floor_support_translations floor_support_overflow floor_support_slabs floor_support_native_debris rubble_repeat contact_blocks cycle4_wake cycle6_parallel fixed_history candidate_pool)
targets=();for t in "${items[@]}";do targets+=("test_$t");done
(
time (
cmake -S . -B "$d" -DCMAKE_BUILD_TYPE=Release -DVOXICS_SANITIZERS=ON -DVOXICS_LAB_REPLAY=ON -DVOXICS_LAB_GATE2_TOY=ON -DVOXICS_PRP02_FIXED_WORK=ON '-DCMAKE_CXX_FLAGS_RELEASE=-O1 -DNDEBUG -g1 -D_GLIBCXX_ASSERTIONS -fno-sanitize-recover=all' '-DCMAKE_EXE_LINKER_FLAGS=-no-pie' &&
cmake --build "$d" --config Release --parallel 2 --target "${targets[@]}" &&
ctest --test-dir "$d" -C Release -j2 --output-on-failure -R "^($(IFS='|'; echo "${items[*]}"))$" --no-tests=error
) > "$d/check.log" 2>&1
) 2>"$d/check.time"
tail -n 16 "$d/check.log"
tail -n 3 "$d/check.time"
f=reports/gate1-columns
d=build/r9
flags=(-std=c++20 -O1 -g1 -ffp-contract=off -fno-omit-frame-pointer -fno-sanitize-recover=all -no-pie -DNDEBUG -D_GLIBCXX_ASSERTIONS -DVOXICS_PRP02_FIXED_WORK=1 -Iinclude -Itests -pthread)
c++ "${flags[@]}" -fsanitize=address,undefined "$f/observe.cpp" "$d/san/libvoxics.a" -o "$d/observe-asan" &
pid=$!
c++ "${flags[@]}" -fsanitize=thread "$f/observe.cpp" src/{brickmap,collision,manifold,plane,world,narrowphase_executor}.cpp -o "$d/observe-tsan"
wait "$pid"
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=1
export TSAN_OPTIONS=halt_on_error=1
for tool in asan tsan; do
  for c in peak stack peer; do
    "$d/observe-$tool" "$c" 4 --research-load-horizon > "$d/$tool-$c.trace" 2> "$d/$tool-$c.err"
    cmp "$d/$tool-$c.trace" "$d/reduced-fixed/$c-4.trace"
    sha256sum "$d/$tool-$c.trace"
  done
done
python3 "$f/fixed_prereq.py" report "$d" > "$d/proof.json"
sha256sum "$d/proof.json"
