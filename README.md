# Voxics

Voxics is a voxel-native physics engine for **precision demolition and weaponized
gravity**. Its first deliverable is a deterministic, headless C++20 physics
baseline with reproducible tests and measured gate results.

**Status: Gate 1 FAILED Cycle 4.** All three authorized candidates are exhausted.
All **18 component executables pass**, and the 216-body fixture completes all
360 ticks with exact reset/replay. Independent overlap, five-second sleeping and
the physics-time budget still fail. Engine changes are stopped pending direction.
Gates 2 (structural equilibrium/failure) and 3 (interactive showcase/rendering)
remain blocked; there is no playable demo yet.

Implementation branch: `research/gate1-baseline`. Final measured engine:
`b7853470860729a88fc20f7ca617a00122eb5614`. Later commits preserve evidence and
documentation. This repository contains the research baseline and its complete
measured failure record.

Read the [complete Cycle 4 result](docs/cycle4-status.md),
[raw gate result](reports/cycle4-attempt3-gate1.json),
[component summary](reports/cycle4-attempt3-suite.json),
[small dynamic reproduction](reports/cycle4-final-regular-report.md), and
[debugging ledger](reports/debug-ledger.md).
[Cycle 3](docs/cycle3-status.md), [Cycle 2](docs/cycle2-status.md), and
[Cycle 1](docs/status-cycle1.md) remain preserved as historical evidence.

| Final Cycle 4 result | Measurement |
|---|---:|
| Versioned fixture | 216 unchanged irregular chunks over an explicit infinite plane |
| Completed ticks | **360/360**, no exception, finite state |
| Geometry work | Four substeps; one discovery per substep; zero in-solver/final geometry refreshes |
| Solver correction | 1.5 mm slop; 0.25 strength; 5 mm scalar and per-body surface-motion caps |
| Max independent SAT overlap / floor intrusion | **33.039355 / 14.447890 mm**, against 25 mm limits |
| Sleeping at five / six seconds | **4/216 / 5/216** |
| Physics median / P99 / maximum | **162.671625 / 228.444351 / 252.143781 ms**, target <4.5 ms |
| Narrowphase share of total physics | **95.944361%** |
| Exact reset / runtime replay comparisons | **0.067241 ms; 360/360 matching hashes** |
| Engine-accounted peak / process RSS | **57,604,892 / 60,395,520 bytes** |

The projection cache preserves the previous candidate's entire trajectory and
reduces its median from 411.24 to 160.02 ms. The final candidate repairs a proven
false-wake policy defect. It does not repair the remaining physical settling
failure: a six-cube reproduction still exceeds 25 mm overlap and sleeps at 5.85 s.

These are single-thread GCC/Linux measurements on an AMD EPYC 9V74 in a shared
environment. Independent observers run outside physics timing. The named
`infinite-plane-v2` fixture differs deliberately from historical finite-pad runs;
their timing prefixes are not identical-workload comparisons. No forced sleeping,
velocity damping, changed acceptance limit or general continuous-collision claim
is used to qualify the baseline.

Specifications are in [docs/specs](docs/specs/), the active stop and bounded plan
in [the Cycle 4 plan](docs/cycle4-plan.md), and research in [docs/research](docs/research/).
The engine lives in `include/voxics/` and `src/`; benchmark apps in `apps/`;
component tests and the independent SAT oracle in `tests/`; evidence runners and
repro exporters in `scripts/`; raw measurements and minimal cases in `reports/`.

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
