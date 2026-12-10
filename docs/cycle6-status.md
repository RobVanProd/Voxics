# Gate 1 Cycle 6 — performance and deterministic parallelism

**The four-substep implementation passes the user's provisional correctness floor
at 1, 2, 4 and 8 threads. The 4.5 ms performance gate still fails.** Narrowphase
throughput improves **7.55×** against a fresh frozen Cycle 5 run, with the same
geometry workload and exact physical trajectory. The best measured accepted
configuration, eight total threads, takes **8.196 / 32.693 / 44.227 ms**
median/P99/maximum. Its maximum remains **9.83×** the target.

All three authorized candidates are complete. The two-substep experiment is
**rejected**: overlap rises to 81.236 mm and only one of 216 bodies sleeps at five
seconds. Keep four substeps. There is no fourth repair in this cycle, and Gates
2 and 3 remain blocked. The repository is a headless research engine, not an
interactive demolition demo.

Retained engine source: `7c0a60e4c18e8c38d25c75f6fac8beb8d9594dfd`.
Candidate 1 source: `ab92efcc82e9f94a2f2f0eda8104c02172846229`.
Candidate 3 configuration freeze: `9b31c2810d7a2ffccf0a359a6069241abc04d9b4`;
it uses the same engine and executable as Candidate 2. Later commits archive
results, reviews, documentation and CI changes. The default remains **four
substeps and one total thread**; `--threads` selects the execution policy.

## Acceptance and preserved behavior

The explicit Cycle 6 instruction sets SAT <=27 mm, at least 97% sleeping at five
seconds (210/216), exact reset, complete 360-tick replay and cross-thread identity.
The original 25 mm/all-body-sleep gate remains recorded separately and still
fails. This report does not relabel historical results.

| Regression check | Four substeps, every tested thread count |
|---|---:|
| Completed ticks | 360/360; finite state; no motion-budget abort |
| Maximum independent occupied-voxel SAT | 26.870541008421 mm |
| Maximum independent floor intrusion | 6.022347430934 mm |
| Sleeping at 5 s / 6 s | 210/216 / 210/216, both 97.2222% |
| Actual warm matches / generated solver rows | 435,155 / 471,118 = 92.366456% |
| Initial state and forward hashes versus Cycle 5 | Exact initial state and 360/360 |
| Reset and within-run replay | Exact reset; 360/360 hashes |
| Cross-thread replay | All six pairings of 1/2/4/8 threads match 360/360 |
| Geometry discoveries | Four per tick, one per substep |
| Mid-solver/final geometry or candidate refreshes | Zero |
| Peak retained contacts | 875 |

The independent audit compares **107 physical and work-count CSV columns**, not
just hashes, across all four thread counts and Candidate 1. All 4,526 audit checks
pass. All four runs share the same executable SHA-256 and source hashes matching
the frozen Git objects. Read the [audit](../reports/cycle6-attempt2-audit.json),
[thread matrix](../reports/cycle6-attempt2-results.json) and
[complete machine-readable summary](../reports/cycle6-summary.json).

The existing infinite plane, 1.5 mm slop, 0.25 position relaxation, 5 mm correction
caps, contact limits, margins, friction, sleep conditions and motion guards remain
unchanged. No forced sleeping, extra geometry sweeps or collision substitutes
contribute to the result.

## Measured performance

Each row below is one sequential observation on the same shared AMD EPYC 9V74
host. The process had CPUs 0–8 available; that is nine logical CPU slots, not the
80 cores advertised in the model name. No compilation or competing physics run
executed during these measurements. The independent SAT/floor observers run
outside the physics timer; setup and reset are separate.

| Configuration | Total threads | Substeps | Median ms | P99 ms | Maximum ms | Narrowphase share |
|---|---:|---:|---:|---:|---:|---:|
| Frozen Cycle 5, fresh baseline | 1 | 4 | 43.466228 | 197.885571 | 236.734792 | 96.7083% |
| Candidate 1, scalar queries and projection pruning | 1 | 4 | 36.970508 | 141.705466 | 154.368992 | 95.8698% |
| Candidate 2, direct serial path | 1 | 4 | 35.012675 | 131.675195 | 148.175604 | 95.8238% |
| Candidate 2, parallel | 2 | 4 | 18.059477 | 78.713676 | 93.454421 | 92.3364% |
| Candidate 2, parallel | 4 | 4 | 12.502544 | 43.174859 | 46.404231 | 86.8170% |
| Candidate 2, parallel | 8 | 4 | **8.196379** | **32.692717** | **44.227276** | **79.1673%** |
| Candidate 3, rejected | 1 | 2 | 69.671113 | 89.606591 | 98.844866 | 96.3115% |
| Candidate 3, rejected | 8 | 2 | 13.939107 | 19.490902 | 21.434985 | 83.1363% |

The historical Cycle 5 delivery measured 41.033283/180.709089/198.809268 ms. It
remains in its original report. Use the fresh uninstrumented baseline above for
this cycle's comparison; instrumented profile timings are not speedup baselines.
These are single runs with host variation, not confidence intervals or guarantees
for another machine.

Four-substep runs execute exactly **129,980 pair queries**, partitioned into
108,202 SDF pairs and 21,778 plane pairs. Their sleeping trajectory, query counts
and generated work are identical, so the throughput comparison is not explained
by different settling behavior.

| Configuration | Narrowphase wall total, ms | Wall time / actual pair call, us |
|---|---:|---:|
| Fresh Cycle 5 | 22,509.923348 | 173.179900 |
| Candidate 1, one thread | 17,051.640568 | 131.186648 |
| Candidate 2, one thread | 16,457.312704 | 126.614192 |
| Candidate 2, two threads | 8,675.037194 | 66.741323 |
| Candidate 2, four threads | 5,090.640554 | 39.164799 |
| Candidate 2, eight threads | 2,981.361905 | 22.937082 |

The eight-thread result gives **7.550× narrowphase throughput**, **6.181× lower
total physics wall time**, **6.053× lower P99** and **5.353× lower maximum** than
the fresh Cycle 5 run. Within Candidate 2, eight threads give **5.520× narrowphase
throughput** over its one-thread path.

Wall time divided by calls measures batch throughput. It is not individual query
latency: summed per-task elapsed time averages 125.230 us at one thread and
147.032 us at eight. Those elapsed durations include scheduling/contention and
are not CPU-time measurements. Candidate 3 changes the physical workload and
fails correctness; its lower maximum is not a qualifying optimization.

## What profiling changed about the implementation plan

The [frozen profile](research/cycle6-profile.md) established these three disjoint
narrowphase regions before implementation:

| Region | Instrumented time | Narrowphase share |
|---|---:|---:|
| Surface-patch minimization | 11,774.484 ms | 50.496% |
| Surface sample queries | 7,369.708 ms | 31.606% |
| Manifold reduction and history matching | 3,655.992 ms | 15.679% |

A separate CPU-sampling view attributes 47.493% to field evaluation and 23.334%
to projection/exit work excluding field evaluation. These categories overlap the
coarse regions above and must not be added to them. The sampler's requested
1 ms interval was approximately 4.013 ms in practice; its limitations are in the
profile report. Cache hydration was only 0.577%, and the analytical plane 1.290%.

All 216 chunks are 5x5x5 voxels and occupy one 8x8x8 brick each. Existing surface
groups already perform brick-bound and point-to-target-bound culling. An occupancy
summary alone cannot safely reject the exterior phi/gradient distance contract.
Adding another occupancy test was therefore not assumed to deliver the required
savings. The [culling audit](research/cycle6-culling.md) records that reasoning.

### Candidate 1: remove unnecessary field work and preserve query order

The full field evaluator remains byte-identical to Cycle 5. Scalar-only probes
serve search steps that do not need a normal. Selected optimization points and
emitted witnesses still materialize the full query at the required point. Near
the field clamp, the implementation falls back to the original evaluator so
availability and explicit error behavior remain unchanged.

Ordered projection rows skip planes and rows using conservative squared-distance
bounds. The calculation preserves the existing floating-point summation and tie
order. Reusing an exactly identical rotated patch axis removes redundant work.
The implementation does not change source-normal admission or manifold policy.

Projection face tests fall from **264,026,567 to 38,937,481**. Candidate 1 executes
125,036,458 scalar probes and 45,999,872 full probes. Those are actual dispatches:
a selected scalar point may need a subsequent full query, so their sum is not
presented as a decrease in all probe counts. Narrowphase wall time falls 24.248%
against the fresh frozen baseline, while all 360 physical hashes remain identical.

### Candidate 2: parallel queries with serial physical ordering

`DeterministicPairExecutor` owns persistent workers. N means the calling thread
plus N-1 background workers. Each selected pair reads frozen body/shape/history
state and writes one presized result slot. An atomic index chooses work; it never
controls a floating-point reduction or the order of solver constraints.

Each task performs its own validity checks. After all tasks drain, the lowest
failing pair index determines any exception. Successful results merge in sorted
body-pair order. Query sets, wake closure, cache hydration, contact sorting and
solving remain serial. The one-thread path stays direct.

Copied Worlds can share the executor because it serializes whole dispatches.
Their physical state remains independent. The worker configuration stays outside
the physical state hash. Existing active-component query closure is preserved:
a sleeping support cannot be skipped merely because a later pair has not yet
woken it. See the [source review](research/cycle6-parallel-review.md).

At eight threads, peak engine-accounted capacity is **59,284,116 bytes** and
process peak RSS is **62,210,048 bytes**. Named parallel additions include
2,208 bytes of executor capacity, 256,736 bytes of result-slot capacity and a
134,080-byte history-workspace concurrency bound. The latter is an observed
per-pair maximum multiplied by possible concurrency, not a sampled simultaneous
allocation. OS stacks, allocator/control-block overhead and other untracked
collision temporaries remain outside the named capacity accounting; RSS is
reported separately. Eight-thread reset is exact in **0.095033 ms**.

## Candidate 3: why two substeps are rejected

Both one- and eight-thread runs complete 360 ticks, reset exactly, replay exactly,
and agree on all 360 hashes within the two-substep configuration. They still fail
the regression floor:

| Check | Four substeps | Two substeps |
|---|---:|---:|
| Maximum SAT overlap | 26.870541 mm | **81.236104 mm** |
| Maximum floor intrusion | 6.022347 mm | **17.123801 mm** |
| Maximum retained contact penetration | 10.687298 mm | **54.734559 mm** |
| Sleeping at 5 s | 210/216 | **1/216** |
| Sleeping at 6 s | 210/216 | **15/216** |
| Actual warm reuse | 92.366456% | **83.962844%** |
| Actual pair-query count | 129,980 | **269,420** |

Halving the substeps does not halve the whole benchmark's query count: the pile
stays awake and generates more work. The data reject this configuration; they do
not prove that warm-start reuse alone explains the failure. No relaxation,
margin, timer, iteration or geometry repair was added after observing it.

The archived [two-body peak repro](../reports/cycle6-attempt3-peak-repro.cpp)
reconstructs exact grid-transform bits without calling World::step:

- At tick 47, bodies 153/189 reproduce **81.236104193241 mm** independent SAT
  exactly. A fresh base-margin query returns **one contact**, only
  **2.664111827423 mm** deep. This exposes poor geometric coverage at that deeply
  interlocked pose and prevents claiming the failed run is merely a sleep-timer
  issue.
- At tick 38, floor/body 26 reproduce **17.123801197488 mm** floor intrusion
  exactly. The analytical floor manifold retains four contacts and the same
  deepest depth.

The [repro log](../reports/cycle6-attempt3-peak-geometry.log) explicitly records
zero world steps. It omits historical impulse/cache state, travel-expanded
speculative margin and surrounding bodies. It is a minimal static geometric
reproduction, not a causal reconstruction of the dynamic failure. The full raw
CSVs, sidecars and reset/replay runs preserve that broader evidence.

## Tests, reproduction and next decision

All **24 C++ component executables** and **10 Python assessment tests** pass on
the retained engine. The unchanged six-cube prerequisite has 7.340305 mm SAT,
4.421018 mm floor intrusion, 91.7354% warm reuse, persistent 6/6 sleep at
**1.866667 s**, exact reset and 360/360 replay. The concurrency component also
covers reversed exception arrival, shared-pool contention, warm copied Worlds
stepping concurrently through queued cut/impulse events, reset/replay and impact
on sleeping support. The full four-thread-count matrix supplies the larger
cross-thread evidence.

The forced Make build succeeds with `-O3 -ffp-contract=off -pthread`. Its existing
12 GCC manifold bounds warnings remain visible in the build log; no new sanitizer
pass or CMake execution is claimed. Existing prior-cycle sanitizer evidence stays
in its own report. CI now retains historical strict results, checks the explicit
Cycle 6 floor and serial-vs-parallel replay, and still enforces the 4.5 ms target.
A red timing gate is expected until that target qualifies on its runner.

```sh
make -j2
make test
python3 tests/test_cycle6_assessment.py
python3 scripts/run_cycle5_column.py --label local-column
python3 scripts/run_gate.py --label local-t1 --threads 1 --substeps 4
python3 scripts/assess_cycle6.py --label local-t1
python3 scripts/run_gate.py --label local-t8 --threads 8 --substeps 4
python3 scripts/assess_cycle6.py --label local-t8 --reference reports/local-t1.csv --require-performance
```

Run these as separate commands: `run_gate.py` intentionally returns nonzero for
the unchanged historical strict gate. The separate assessor distinguishes the
user-authorized floor from performance. Evidence labels cannot be reused.

The three-candidate limit is exhausted. Publication is authorized and includes
both retained improvements and rejected experiments. Further engine work requires
another bounded direction. A proposed next performance cycle would retain four
substeps, profile the remaining optimized field-query and reduction work, and
reduce redundant per-pair work before adding more threads. The 79.167% remaining
narrowphase share supports investigating it, but no further speedup is claimed
without measurement. A separate two-substep correctness investigation would need
explicit scope because the observed deep-contact failure is substantial.

The [saved phase breakdown](../reports/cycle6-phase-breakdown.json) also prevents
calling the remaining gap purely a threading problem. At the eight-thread peak
tick 62, narrowphase takes 39.939 of 44.227 ms. Across the run, time outside
narrowphase reaches 7.031 ms at tick 51, including 6.252 ms in the serial solver.
Those are observed wall times on a shared host, not isolated CPU costs or a fixed
lower bound for another implementation. A next performance profile should measure
that serial tail as well as the remaining query work; more workers alone do not
establish compliance with the maximum-step target.
