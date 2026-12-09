# Voxics

Voxics is a voxel-native physics engine for **precision demolition and weaponized
gravity**. Its first deliverable is a deterministic, headless C++20 physics
baseline with reproducible tests and measured gate results.

**Status: Gate 1 FAILED Cycle 3.** All three authorized physical fixes are
exhausted. The component suite passes, but the 216-body acceptance scene remains
unqualified. Physics development is stopped pending direction. Gates 2
(structural equilibrium/failure) and 3 (interactive showcase/rendering) remain
blocked; there is no playable demo yet.

Implementation branch: `research/gate1-baseline`. Final measured engine:
`9fd6f79`. Later commits preserve its evidence. Work remains LOCAL/PRIVATE:
no Cycle 3 code or reports were pushed to GitHub.

Read the [complete Cycle 3 result](docs/cycle3-status.md),
[raw gate result](reports/cycle3-attempt3-gate1.json),
[component suite](reports/cycle3-attempt3-suite.log), and
[debugging ledger](reports/debug-ledger.md). The [Cycle 2 report](docs/cycle2-status.md)
and [Cycle 1 report](docs/status-cycle1.md) remain preserved as historical evidence.

| Final Cycle 3 result | Measurement |
|---|---:|
| Body 26 isolated floor response | 37.147 mm initial intrusion becomes 12.500 mm after one tick; 60/60 exact replay |
| Original tick-37 cold pair | 0.585 mm maximum SAT over 60 ticks; 60/60 exact replay |
| New pairs 55/91 and 72/108 | 2.101 / 15.094 mm maximum SAT over 60 ticks; exact replay |
| Four-body column | 14.191 mm maximum SAT over 60 ticks; exact replay |
| Geometry work per tick | Two full discoveries plus five separately counted stored-witness refresh sweeps |
| Frozen 216-body run | 260/360 ticks; predicted-travel guard for Body 185 during tick 261 |
| Maximum dynamic SAT overlap / covered-floor intrusion | 40.640 / 28.852 mm against frozen 25 mm limits — fail |
| Sleeping by five seconds | Not measured; zero asleep at 4.333 seconds when the run ends |
| Physics midpoint median / nearest-rank P99 | 675.372 / 929.219 ms, completed-prefix statistics — fail |
| Narrowphase share of physics time | 99.200% |
| Exact reset / replay | 0.079239 ms; 260/260 completed hashes match; full replay unqualified |
| Peak process memory | 61.570 MiB |

These are one-thread GCC/Linux measurements on an AMD EPYC 9V74 in a shared
sandbox. The archived benchmark reports nearest-rank P50 as 674.062 ms; the
midpoint median above uses the same raw samples. Independent SAT validation
runs outside the physics timer. No GPU or target-workstation performance claim
is made. Correctness and sleeping still block Gate 1 as well as timing.

The supplied drafts are in [docs/specs](docs/specs/). The gate order, frozen
fixture and numerical limits are recorded in [docs/gate1-plan.md](docs/gate1-plan.md)
and [the Cycle 3 plan](docs/cycle3-plan.md). Research precedes implementation and
is recorded in [docs/research](docs/research/).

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
