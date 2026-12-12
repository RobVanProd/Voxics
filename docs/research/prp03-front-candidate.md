# PRP‑03 Performance A1: opt-in source freeze (not a result)

First live architectural attempt, frozen before running a full world. The [preflight](prp03-front-preflight.md) declares the hypothesis, order, scoring rules and stop conditions. Scope: avoid generating, multiplying and eliminating known-zero Jacobian regions of turnover solves. Keep R4B force laws, graph membership, contact ordering, capacity, pivots, floating-point accumulation order, fallbacks, and cadence. No physics-track changes. It does not target the crowded window directly. No frame or acceptance claim.

The new build policy requires fixed-work, with a separate binary and independent observer contract. The horizon remains a distinct physics flag. Ordinary and R9 fixed-work binaries refuse the new label and vice versa. Both entry points passed valid policy checks and 15 negative probes per binary before any full run. Measured reference R9 is the separate pristine checkout at `af4761390c554d762aaf88cfa59a3102229af4cf` (unchanged PRP-02 source, binary SHA-256 `23fa243d4a9696b82fa81a5e8477878eb462d5b36aa5f705b3ee000439a4c3c0`).

Use two clean trees and a fresh output directory. The independent driver locks each timed pair exclusively on the shared host and releases before the next pair; controls acquire a shared lock. No timing exclusions. Fresh processes perform all 360 ticks, reset and replay. A nonzero benchmark result for a completed but out-of-budget run is retained. Output and source identities, state, work and memory invariants are checked separately from timing.

```sh
make -j2 research-policy-check
python3 tests/test_observer_policy.py --front
make -C "$R" -j2 research-fixed
make -C "$F" -j2 research-front
p=reports/prp03/performance/qualification.py
python3 "$p" build/a1-raw --reference "$R" --candidate "$F" --pair 0 1 2 3
python3 "$p" build/a1-raw --reference "$R" --candidate "$F" --pair 4 5 6 7
python3 "$p" build/a1-raw --list
python3 "$p" build/a1-raw --candidate "$F" --control $(seq 0 25)
python3 "$p" build/a1-raw --pack build/a1-results >build/a1-summary.json
VOXICS_PRP03_IMPACT_FRONT=ON VOXICS_PRP02_FIXED_WORK=ON bash scripts/run_research_correctness.sh build/check-a1
```

The separate correctness suite is only for regression detection, not for timing or advancement of other gates. Ordered contact/impulse audits and repeated-hit controls are required before drawing conclusions.
