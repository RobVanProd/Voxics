#!/bin/sh
# Run from the source tree or the extracted Linux player directory.
set -eu
if [ "$#" -gt 1 ]; then
    echo 'Usage: measure_mill.sh [take.mill]' >&2
    exit 2
fi
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
exe="$here/Voxics-Mill"
if [ ! -x "$exe" ]; then exe="$here/../build/voxics_mill"; fi
if [ ! -x "$exe" ]; then
    echo 'Build the SDL player with make build/voxics_mill first.' >&2
    exit 1
fi
if [ "$#" -eq 1 ]; then set -- --plan "$1"; fi
out=$(mktemp -d "$PWD/Mill-measure.XXXXXXXX")
echo "Recording 2,700 steps in $out"
status=0
"$exe" --bench --paced --frames 2700 --csv "$out/frames.csv" "$@" >"$out/report.txt" 2>&1 || status=$?
cat "$out/report.txt"
exit "$status"
