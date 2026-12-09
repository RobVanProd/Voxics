# Voxics

Voxics is a voxel-native physics engine for **precision demolition and weaponized
gravity**. Its first deliverable is a deterministic, headless C++20 physics
baseline with reproducible tests and measured gate results.

**Status: Gate 1 FAILED its final bounded attempt.** Development is paused under
the user's three-fix rule. Gates 2 (structural equilibrium and failure) and 3
(interactive showcase and rendering) remain blocked. This is a headless research
baseline, with no playable demo yet.

Implementation branch: [`research/gate1-baseline`](https://github.com/RobVanProd/Voxics/tree/research/gate1-baseline).
Read the [full status and next decision](docs/status.md),
[final measured result](reports/fix3.json), and
[debugging ledger](reports/debug-ledger.md). The remaining collision failure has
a [standalone two-body reproduction](reports/repro_remaining_overlap.md).

| Final 216-body result | Measurement |
|---|---:|
| Sleeping by 5 seconds | 36 / 216 — fail |
| Complete physics tick, median / P99 | 29.66 / 56.05 ms — fail |
| Maximum independent voxel overlap | 38.72 mm against the frozen 25 mm tolerance — fail |
| Exact reset and replay | Pass, all 360 ticks bit-identical |
| Full scene reset | 0.046991 ms |
| Peak process memory | 17.62 MiB |

These are one-thread GCC/Linux sandbox measurements. No GPU or target-workstation
performance claim is made.

The supplied drafts are in [docs/specs](docs/specs/). The user's strict gate order,
test fixture, numerical limits and three-fix debugging bound are recorded in
[docs/gate1-plan.md](docs/gate1-plan.md). Research precedes implementation and is
recorded in [docs/research](docs/research/).

## Build

Only a C++20 compiler and the standard library are required. No package download,
graphics driver, API key or network connection is needed to build or run tests.

```sh
make -j2
make test
make repro
python3 scripts/run_gate.py --label local-gate1
```

Or use CMake 3.20 or later:

```sh
cmake -S . -B build/cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build/cmake --parallel 2
ctest --test-dir build/cmake --output-on-failure
./build/cmake/gate1_bench --output reports/gate1
```

The benchmark returns a nonzero exit code if the gate fails. It writes complete
per-tick metrics to CSV and an acceptance summary to JSON. Its default scene uses
216 irregular Tier-1 chunks; smaller `--count` or `--frames` values are diagnostic
reproductions and cannot qualify the gate.

The Make build and component tests were executed. CMake is supplied as an
alternate build path but was not installed in the execution sandbox. The CI
workflow intentionally enforces the unrelaxed gate and will fail while the
baseline is unqualified.

## Engineering rules

* The brickmap is the authoritative collision geometry. Tier-1 collisions use
  quantized local SDFs and bounded contact manifolds, with explicit diagnostics.
* Mass and full inertia update incrementally. Snapshot reset restores changed
  bricks and all replay-relevant world state.
* Fixed ticks, deterministic action ordering and canonical per-tick hashes make
  failures reproducible on the same build.
* No hidden damping, forced sleeping, bounding-box collision substitutes, fake
  stress failure or premature graphics work.
* Spec budgets are targets. Reports contain measurements and distinguish local
  test results from guarantees about other hardware or arbitrary geometry.

This research baseline implements its own algorithms from the cited primary
literature; it does not embed an external rigid-body engine.
