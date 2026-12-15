#!/usr/bin/env bash
# Builds and runs the pre-registered glass sweep. Usage, from the repository
# root after `make build/test_mill`:  reports/mill-glass/run_sweep.sh OUT
set -euo pipefail
out=${1:?output file}
bin=$(mktemp -d)/sweep
g++ -Iinclude -Itests -Iapps/mill -O3 -DNDEBUG -std=c++20 -ffp-contract=off -pthread \
    reports/mill-glass/sweep.cpp build/mill/{site,skin,support,rigid,grains,world,render,game,overlay}.o \
    build/collapse/contact.o build/narrowphase_executor.o -o "$bin"
: > "$out"
for T in 1 2 3 4 5 6; do
  for D in -1.5 -0.5 0.5 1.5; do
    for mode in off on; do "$bin" "$T" "$D" "$mode" >> "$out"; done
  done
done
