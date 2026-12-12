#!/usr/bin/env bash
# The exact lightweight research CI command, also runnable offline.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd -- "$root"
build="${1:-build/research-correctness}"
cmake_bin="${CMAKE:-cmake}"
ctest_bin="${CTEST:-ctest}"

"$cmake_bin" -S . -B "$build" -DCMAKE_BUILD_TYPE=Release \
  -DVOXICS_LAB_REPLAY=ON -DVOXICS_LAB_GATE2_TOY=ON \
  -DVOXICS_PRP03_IMPACT_FRONT="${VOXICS_PRP03_IMPACT_FRONT:-OFF}" \
  -DVOXICS_PRP03_STENCIL_ATLAS="${VOXICS_PRP03_STENCIL_ATLAS:-OFF}" \
  -DVOXICS_PRP02_FIXED_WORK="${VOXICS_PRP02_FIXED_WORK:-OFF}"
"$cmake_bin" --build "$build" --config Release --parallel 2

# Fail if opt-in checks were accidentally omitted, or if the intentionally
# rejected late-impact fixture was mislabeled as a passing regression.
"$ctest_bin" --test-dir "$build" -C Release --show-only=json-v1 | python3 -c '
import json
import sys

tests = json.load(sys.stdin)["tests"]
names = {test["name"] for test in tests}
required = {
    "math", "brickmap", "world", "cycle6_parallel", "contact_blocks", "fixed_history",
    "live_split", "staged_wall", "rubble_contact", "rubble_chain", "rubble_spread",
    "replay_cli", "gate2_gravity_toy", "gate2_bending_toy",
    "gate2_support_graph", "support_replay_cli", "gate2_support_cascade", "structural_debris",
    "multimodule_isolation", "gate2_support_batch", "field_reuse_corpus", "batch_checkpoint_cli",
    "toy_building", "toy_building_replay_cli", "toy_building_airborne",
}
missing = required - names
if missing:
    sys.exit("Missing research correctness tests: " + ", ".join(sorted(missing)))
for test in tests:
    identity = " ".join([test["name"], *test.get("command", [])])
    if "settled_pile" in identity.lower().replace("-", "_"):
        sys.exit("Rejected settled-pile diagnostic must not be in the test suite.")
print("Research inventory: {} tests, required opt-ins present; rejected pile excluded.".format(len(tests)))
'
"$ctest_bin" --test-dir "$build" -C Release --parallel 2 --output-on-failure --no-tests=error
python3 tests/test_cycle6_assessment.py
