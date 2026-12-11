# Gate 1: late live fork of the two isolated columns

**The six fell asleep, but the full step still gained energy.** Changing
only the contact velocity solve after tick 132 was enough for all six to
sleep at 140 and stay asleep at 141. Stock slept none in this window.
Both bottom-five runs first slept at 141. The unchanged position stage
lifted the six against gravity by more energy than the velocity stage
removed. This is a diagnostic, not a physical fix or a Gate 1 pass.

## What changed, and what did not

Start from the [original reduced fixtures](gate1-column-repro.md) at
`5ba27e0`, not poses fitted from a trace. Run stock through 132 and
capture a native World baseline, including maps, inertia, cache, links,
events, velocities, sleep flags and timers. Continue stock through 141.
Restore that same baseline for a second stock run and two test runs.
Repeat at one and four narrowphase workers. The comparison is **only**
ticks 133–141; the test did not run from the initial drop.

In the generated test copy only, the warm start and four native sweeps
on **each newly discovered** set of rows supply a seed. A separate
process checks the native seed bit-for-bit, runs the unchanged
[terminal slip calculation](gate1-coupled-slip.md) and returns only
feature IDs and total reaction impulses. The copy restores post-gravity
velocities and applies those impulses **once** via native endpoints.
Native cache writeback, integration, position correction, discovery,
guards and sleep decisions then run normally. No future rows are read.
Step size remains 1/240 s, friction 0.7. The live system uses the
discovered targets; all were zero. The offline zero-target check is
still enforced on its original frozen comparison.

The first inputs and all 22 shared first-substep result fields matched
the prior offline capture for each stock/test pair. The geometry blocks
then differed from stock on 35/35 remaining substeps in each fixture
(including four empty blocks for the asleep six). This is why the
test's tick-133 tip speed differs from the stateless prediction.

## Sleep and geometry

| Fixture | End-132 native hash | End-141 stock hash | End-141 test hash |
|---|---:|---:|---:|
| Six | 14299352530433496493 | 4407044815274165293 | 2756263268445629141 |
| Five | 8768091029361477739 | 195070288247218051 | 8467248983347611590 |

Stock body 205 failed only the speed test at 133–137. At 133 it ran at
0.058807 m/s versus 0.011516 in the test. At 134 the test speed was
4.56e−14 m/s **before** sleep. The timer started at 0.283333 s, reached
0.39999999999999997 s at 139 and 0.41666666666666663 s at 140. The
original island minimum of 0.4 s triggered sleep. Only one subsequent
tick was observed.

All 198 body-ticks were checked against the native predicate: speeds
and correction rates below 0.05 (m/s and rad/s), retained and discovery
depths at most 3 mm, valid envelope and supported island. No test
predicate failed. Four discoveries per tick, no CCD or envelope failures,
no island correction scaling. Peak depths over 133–141 in mm:

| Fixture | Independent tick-end SAT, stock → test | Floor, stock → test | Solver, stock → test |
|---|---:|---:|---:|
| Six | 1.746506 → 1.681571 | 1.744801 → 1.562458 | 1.746507 → 1.566920 |
| Five | 1.536410 → 1.425288 | 1.334730 → 1.170922 | 1.463163 → 1.359620 |

These are sampled checks, not a swept guarantee. No threshold changed.
The separate 216-body SAT breach was not revisited.

## Why the energy result is negative

All 68 active coupled solves (1,488 contact rows) passed the prior
unilateral, terminal-slip, cone and velocity-energy checks. Worst
normal and slip errors were 3.12e−14 and 3.79e−13 m/s or less,
cone/tangency error below 1.78e−15 N·s and positive tangent work per
row below 9.24e−13 J. The longest solve took 37 search attempts;
this is not a timing candidate.

For each substep check the [velocity ledger](gate1-column-work.md)
D = N + T − quadratic increment cost, then include rotation remap,
position correction (potential and spin), and actual kinetic energy
removed on sleep. Compare against direct change in kinetic plus
gravitational potential energy. Worst discrepancy was below 1.33e−12 J.

| Fixture | D (J) | Position (J) | Sleep (J) | Total ΔE (J) | Positive total substeps (>1e−9 J) |
|---|---:|---:|---:|---:|---:|
| Six stock | −1.706134 | +2.443120 | 0 | +0.736986 | 27/36 |
| Six test | −0.110303 | +0.561829 | ≈0 | **+0.451526** | **32/32 active** |
| Five stock | −1.941232 | 0 | −0.100640 | −2.041872 | 11/36 |
| Five test | −0.060564 | 0 | ≈0 | −0.060564 | 0/36 |

Summed rotation remap was below 8e−12 J in magnitude in every branch.
The six test lost less than 7e−26 J on sleep. The unchanged position
stage made 64 floor corrections. Independently summing mass × 9.81 ×
vertical shift from just those rows gives **+0.561829221700 J**,
matching the potential change from all position corrections to within
1e−9 J per substep. Internal mass-weighted shifts cancel. The five
had no such floor corrections. Thus, despite a smaller gain than stock,
the six gained energy on every active test substep. An audit of positional
lift, not more velocity iterations, is the outstanding issue in this fork.

## Reproduce outside the engine build

From the repository root, use a fresh directory. Only throwaway source
copies are generated. No new runtime option or CMake target is involved.

```sh
d=build/live
cmake -S . -B "$d" -DCMAKE_BUILD_TYPE=Release
cmake --build "$d" --target voxics -j2
python3 reports/gate1-columns/live_copy.py world > "$d/live_world.cpp"
python3 reports/gate1-columns/live_copy.py observer > "$d/live_observer.cpp"
c++ -I. -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  "$d/live_world.cpp" "$d/live_observer.cpp" "$d/libvoxics.a" -pthread -o "$d/live_probe"
OPENBLAS_NUM_THREADS=1 python3 reports/gate1-columns/live_slip.py "$d/records" \
  --capture "$d/live_probe" --tables "$d/tables"
# Recheck existing recordings without running any World:
OPENBLAS_NUM_THREADS=1 python3 reports/gate1-columns/live_slip.py "$d/records"
```

GCC 14.2, Python 3.12, NumPy 2.3.5, OpenBLAS 0.3.30. Expect
`sleep_velocity_geometry_pass: true` and `full_energy_nonincreasing: false`.
A successful process exit means the observations verified, **not** that
energy passed. JSON SHA-256 on the measured setup:
`20a6a242d92a687d9cc7022c782842c78ac7a861a59d0480723c3165d995f6fb`.
The optional CSVs contain 144 substeps and 198 body-ticks.

Stock through 141 matched the original observer, including each World
hash. Stock rows 133–136 matched the previous observer. Reset replays
and 1/4-worker records matched byte-for-byte, including substep details.
The 4-worker ASan/UBSan copy also matched (leak detection disabled).
The existing four analytical checks passed and the 168-input offline
comparison reproduced its prior JSON byte-for-byte. Strict Gate 1
remains failed. No 216-body rerun or production change.
