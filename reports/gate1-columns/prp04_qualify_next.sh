#!/usr/bin/env bash
# Runs after native known panel; keep all input/output outside tracked source.
set -euo pipefail
tools="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
d="${1:-build/coverage-c01}"
f=reports/gate1-columns
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONPATH="$PWD/$f"
test -z "$(git status --porcelain)"
test "$(git rev-parse HEAD^{tree})" = fd7a4dd5bcb868ea61b8d104d6483a6998429b08
case "${2:-controls}" in
controls)
    for n in 4 2 8 1; do
        for k in h6 h7 i5 i1 i4 i7 mandatory h2 h3 i0 i2 i3 i6 h0 h1 h4 h5;do
            for mode in cov rub;do
                python3 "$f/prp04_live.py" "$d" "$k" --mode "$mode" --workers "$n" --awake
            done
        done
    done
    ;&
controls-read)
    for mode in cov rub; do
        for section in nine transfer; do
            python3 "$tools/prp04_controls.py" "$d" "$section" --mode "$mode" --awake >"$d/$mode-awake-$section.json"
        done
    done
    python3 "$tools/prp04_effect.py" "$d" --awake >"$d/effect-awake.json"
    ;;
fresh)
    test -s "$d/effect-awake.json" && test -s "$d/wakes.json" && test -s "$d/repeat.json" || exit 1
    for n in 4 2 1 8;do
        for k in c{0..7};do
            for mode in cov rub;do
                python3 "$f/prp04_live.py" "$d" "$k" --mode "$mode" --workers "$n"
            done
        done
    done
    ;&
fresh-read)
    for mode in cov rub;do
        python3 "$tools/prp04_controls.py" "$d" fresh --mode "$mode" >"$d/$mode-fresh.json"
    done
    python3 "$tools/prp04_effect.py" "$d" --fresh >"$d/effect-fresh.json"
    ;;
challenge)
    test -s "$d/effect-fresh.json" || exit 1
    for n in 4 2 1 8;do
        for k in c6 c5 c0 c7 c1 c2 c3 c4;do
            for mode in cov rub;do
                python3 "$f/prp04_live.py" "$d" "$k" --mode "$mode" --workers "$n" --awake
            done
        done
    done
    ;&
challenge-read)
    for mode in cov rub;do
        python3 "$tools/prp04_controls.py" "$d" fresh --mode "$mode" --awake >"$d/$mode-awake-fresh.json"
    done
    python3 "$tools/prp04_effect.py" "$d" --fresh --awake >"$d/effect-awake-fresh.json"
    python3 "$tools/prp04_motion.py" "$d" >"$d/motion.json"
    ;;
clocks)
    python3 "$tools/prp04_clocks.py" "$d" --run
    ;&
clocks-read)
    python3 "$tools/prp04_clocks.py" "$d"
    python3 "$tools/prp04_clock_audit.py" "$d" >"$d/clock/summary.json"
    ;;
*) echo 'choose controls, fresh, challenge, clocks, or suffix -read' >&2;exit 1;;
esac
