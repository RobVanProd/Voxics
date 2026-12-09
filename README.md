# Voxics

Voxics is a voxel-native physics engine for **precision demolition and weaponized
gravity**. Its first deliverable is a deterministic, headless C++20 physics
baseline with reproducible tests and measured gate results.

**Status: Gate 1 FAILED Cycle 2.** All three authorized fixes are exhausted.
Physics development is paused pending direction. Gates 2 (structural equilibrium
and failure) and 3 (interactive showcase and rendering) remain blocked. This is
a headless research baseline, with no playable demo yet.

Implementation branch: `research/gate1-baseline`. Final measured engine source:
`95100aeb7142123f23e12d4de225908e1a2c4587`. Later commits preserve its evidence.
GitHub publication remains pending an explicit choice; these branch names identify
the prepared local history and do not assert that it has been published.

Read the [complete Cycle 2 result and next decision](docs/cycle2-status.md),
[raw gate result](reports/cycle2-attempt3-gate1.json), and
[debugging ledger](reports/debug-ledger.md). The remaining failure has a
[reproduction guide and exact state exports](reports/cycle2-remaining-failure.md).
The [Cycle 1 report](docs/status-cycle1.md) remains preserved.

| Final Cycle 2 result | Measurement |
|---|---:|
| Archived tick-329 pair, SAT after one response tick | 15.99 mm; six initial contacts; local test passes |
| Discovery schedule | Two passes per tick, one per substep |
| Frozen 216-body run | 40/360 ticks; motion-budget failure during tick 41 |
| Sleeping by 5 seconds | Not measured; simulation stopped at 0.667 s |
| Prefix physics median / P99 | 10.34 / 74.54 ms; incomplete-run statistics |
| Contact-bearing prefix ticks, median | 34.47 ms; all 22 exceed the 4.5 ms target |
| Maximum independent dynamic overlap | 48.54 mm against frozen 25 mm tolerance — fail |
| Maximum covered-floor intrusion | 37.15 mm — fail |
| Exact reset and replay | Reset passes; 40/40 completed hashes match; full replay unqualified |
| Full scene reset | 0.081603 ms |
| Peak process memory | 58.29 MiB |

These are one-thread GCC/Linux measurements on an AMD EPYC 7763 in a shared
sandbox. The prior host was an EPYC 9V74, so the two cycle medians do not establish
a controlled speedup. No GPU or target-workstation performance claim is made.

The supplied drafts are in [docs/specs](docs/specs/). The user's strict gate order,
test fixture, numerical limits and three-fix debugging bound are recorded in
[docs/gate1-plan.md](docs/gate1-plan.md). Research precedes implementation and is
recorded in [docs/research](docs/research/).

## Build

Only a C++20 compiler and the standard library are required. No package download,
graphics driver, API key or network connection is needed to build or run tests.
The evidence wrapper additionally uses Python 3 and a Git checkout. From a source
archive without Git metadata, run `./build/gate1_bench --output reports/local`
directly, or restore the supplied Git bundle for the complete evidence workflow.

```sh
make -j2
make test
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
