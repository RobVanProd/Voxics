#!/usr/bin/env bash
set -euo pipefail
g="${1:-build/coverage-c01/guard}"
date -u
test -z "$(git status --porcelain)"
git rev-parse HEAD^{tree}
cmake --version
cmake -S . -B "$g" -DVOXICS_SANITIZERS=ON -DVOXICS_PRP02_FIXED_WORK=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXE_LINKER_FLAGS=-no-pie '-DCMAKE_CXX_FLAGS_RELEASE=-O1 -DNDEBUG -fno-pie -D_GLIBCXX_ASSERTIONS'
cmake --build "$g" --parallel 1 --target test_coverage test_contact_blocks test_linked_support test_floor_support_impact test_floor_support_translations test_floor_support_overflow
ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 ctest --test-dir "$g" --no-tests=error --output-on-failure -R '^(coverage|contact_blocks|linked_support|floor_support_(impact|translations|overflow))$'
sha256sum "$g"/test_*
date -u
