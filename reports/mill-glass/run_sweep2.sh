#!/usr/bin/env bash
# Pre-registered glass sweep 2 (docs/research/mill-glass-sweep2-protocol.md).
# From the repository root after `make build/test_mill`:  run_sweep2.sh OUT
set -euo pipefail
out=${1:?output file}
bin=$(mktemp -d)/sweep
g++ -Iinclude -Itests -Iapps/mill -O3 -DNDEBUG -std=c++20 -ffp-contract=off -pthread \
    reports/mill-glass/sweep.cpp build/mill/{site,skin,support,rigid,grains,world,render,game,overlay}.o \
    build/collapse/contact.o build/narrowphase_executor.o -o "$bin"
: > "$out"
for D in -4.75 -4.25 -4 -3.75 -3.25 -3 -2.75 -2.25 -2 -1.75 -1.25 -1 -0.75 -0.25 \
         0.25 0.75 1.25 1.75 2.25 2.75 3.25 3.75 4.25 4.75; do
  for mode in off on; do "$bin" 0 "$D" "$mode" >> "$out"; done
done
