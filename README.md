# Voxics

Voxics is a voxel-native physics engine for **precision demolition and weaponized
gravity**. Its first deliverable is a deterministic, headless C++20 physics
baseline with reproducible tests and measured gate results.

**Status: Gate 1 FAILED Cycle 5; the six-cube prerequisite passes.** All three
authorized candidates are exhausted. All **22 component executables pass**, and
the 216-body fixture completes 360 ticks with exact reset/replay. Independent
overlap, five-second sleeping and physics time still fail. Engine changes are
stopped pending direction. Gates 2 and 3 remain blocked; there is no playable demo.

Implementation branch: `research/gate1-baseline`. Final measured engine:
`2b21edcf97fcdddf23c7404e686efdb93a9fd7fd`. Later commits preserve evidence and
documentation. This repository contains the research baseline and its complete
measured failure record.

Read the [complete Cycle 5 result](docs/cycle5-status.md),
[raw gate result](reports/cycle5-attempt3-gate1.json),
[component summary](reports/cycle5-attempt3-suite.json),
[six-cube prerequisite](reports/cycle5-attempt3-column.json), and
[debugging ledger](reports/debug-ledger.md).
[Cycle 4](docs/cycle4-status.md), [Cycle 3](docs/cycle3-status.md),
[Cycle 2](docs/cycle2-status.md) and [Cycle 1](docs/status-cycle1.md) remain preserved.

| Final Cycle 5 full-gate result | Measurement |
|---|---:|
| Fixture | 216 unchanged irregular chunks over an explicit infinite plane |
| Completed ticks | **360/360**, no exception, finite state |
| Geometry work | Four substeps; one discovery per substep; zero in-solver/final geometry refreshes |
| Correction settings | 1.5 mm slop; 0.25 strength; both 5 mm caps |
| Maximum SAT overlap / floor intrusion | **26.870541 / 6.022347 mm**, against 25 mm limits |
| Sleeping at five / six seconds | **210/216 / 210/216 (97.2222%)** |
| Actual warm matches / all generated rows | **435,155 / 471,118 (92.3665%)** |
| Physics median / P99 / maximum | **41.033283 / 180.709089 / 198.809268 ms**; maximum-step target <4.5 ms |
| Narrowphase share | **96.757236%** |
| Exact reset / replay | **0.042514 ms; 360/360 matching hashes** |
| Engine peak / process RSS | **57,851,494 / 60,387,328 bytes** |

The unchanged six-cube falling column now sleeps persistently at **1.866667 s**,
with **7.340305 mm** maximum SAT and **91.7354%** actual warm matches. Cycle 5
repairs contact admission, guarded cache matching, support persistence and row
order. Bounded coherent position increments replace sequential per-row shoves.
No physical settings, sleep thresholds, gate limits or discovery counts changed.

More sleeping bodies reduce the full-pile median from Cycle 4's 162.671625 ms;
this does not isolate per-pair collision speed. The column's overall median is
also dominated by sleeping ticks; its contact-active median/P99 is
4.096922 / 6.648452 ms. No general performance work or threading was done.

These are single-thread GCC/Linux measurements on an AMD EPYC 9V74 in a shared
environment. Independent observers run outside physics timing. The named
`infinite-plane-v2` fixture deliberately differs from historical finite-pad runs.
No forced sleeping, velocity damping, changed acceptance limit or general CCD
guarantee is used to qualify the baseline.

Specifications are in [docs/specs](docs/specs/), the bounded plan in
[docs/cycle5-plan.md](docs/cycle5-plan.md), and research in [docs/research](docs/research/).
The engine lives in `include/voxics/` and `src/`; benchmarks in `apps/`; component
tests and independent SAT in `tests/`; evidence runners in `scripts/`; raw
measurements and minimal reproductions in `reports/`.

## Build

Only a C++20 compiler and the standard library are required. No package download,
graphics driver, API key or network connection is needed to build or run tests.
The evidence wrapper additionally uses Python 3 and a Git checkout. From a source
archive without Git metadata, run `./build/gate1_bench --output reports/local`
directly, or restore the supplied Git bundle for the complete evidence workflow.

```sh
make -j2
make test
python3 scripts/run_cycle5_column.py --label local-column
python3 scripts/run_gate.py --label local-gate1
```

Or use CMake 3.20 or later:

```sh
cmake -S . -B build/cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build/cmake --parallel 2
ctest --test-dir build/cmake --output-on-failure
./build/cmake/gate1_bench --output reports/gate1
```

Run the full gate only after components and the column prerequisite pass.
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
