# Gate 1 Cycle 6 — narrowphase performance and deterministic parallelism

## Authorization and acceptance

The user redirected Cycle 6 from correctness repair to performance, with at most
three candidates. Frozen baseline engine: `2b21edcf97fcdddf23c7404e686efdb93a9fd7fd`;
complete checkpoint: `88acb26afc6ffe3b39745894c3c186e9fce307fe`. Publication is authorized.

The user provisionally accepts the current correctness for this performance
cycle and explicitly defines a new regression floor:

| Check | Cycle 6 requirement |
|---|---|
| Fixture | Unchanged 216 irregular bodies, infinite-plane-v2, seed 1448040521 |
| Completion | 360/360 ticks, finite state, no motion-budget abort |
| Independent occupied-voxel SAT | <=0.027 m |
| Sleeping at five seconds | >=97%, therefore at least 210/216 |
| Reset/replay | Exact initial reset and 360/360 runtime hashes |
| Cross-worker determinism | Identical initial and all 360 state hashes for the same substep setting |
| Floor and contact validity | Preserve original 25 mm floor/anchor checks and no complete floor crossing |
| Architecture | One discovery per substep; zero in-solver/final geometry refreshes |
| Timing goal | Maximum physics step <4.5 ms; report median/P99/maximum and active workload |

The original strict 25 mm SAT/all-216-asleep criterion remains recorded separately.
The 27 mm/97% floor is an explicit user revision, not a retrospective change to
Cycle 5 evidence. Doc 03's >95% sleeping criterion belongs to Benchmark A eight
seconds after its last blast; its earlier Phase 2 gate says complete rest in
five seconds. The explicit Cycle 6 instruction governs this work regardless.

Report floor intrusion against the 6.022347 mm baseline and warm matches against
92.3665%; neither may be hidden by an aggregate pass. Exact-output optimizations
should preserve the entire baseline trajectory, including these values. The
user's explicit Cycle 6 floor governs the separate two-substep experiment.

## Frozen physical controls

Four substeps remain the initial reference. Keep fixed_dt=1/60, gravity 9.81,
friction 0.7, restitution 0, four velocity/two position sweeps per substep,
1.5 mm slop, 0.25 relaxation, both 5 mm correction caps, 5 mm base margin at
100 mm voxels, two-voxel motion guard and existing sleep thresholds. Pair
culling remains conservative and supplies no response normals. Preserve
quantized SDF response, source-cone checks, deepest contacts and 4/8 contact caps.

Do not skip sleeping supports that can wake through an active query component.
The current query-graph closure protects that case; inactive whole components
are already skipped. No velocity damping, forced sleeping or bounding-box
response is authorized.

## Research and profile before implementation

Independent agents audit measured costs, conservative culling/query work, and
threading/data ownership. The profile uses an isolated frozen export and must
match all 360 official hashes and non-timing observations. Instrumented timings
are diagnostic; fresh uninstrumented timings provide the comparison baseline.
No parallel compilation or competing physics measurements during timing runs.

All benchmark chunks fit in one 8^3 brick. Existing sample groups already cull
against transformed bounds. A proposed occupied-summary rejection must account
for the actual phi/gradient contact contract; occupancy overlap alone cannot
justify discarding SDF samples. Select changes from the measured profile.

## Candidate sequence

1. Conservative single-thread reduction of measured redundant query work and/or
   safe spatial culling. Preserve current floating-point value/order semantics
   where possible; certify full-trajectory identity to Cycle 5. Run components,
   the existing column and the full 216-body benchmark.
2. Parallel independent pair discovery into indexed result slots. Preserve
   sorted pair order for stats, errors, wake closure, cache hydration and solve.
   A fixed execution pool uses N total threads including the caller; shape and
   history reads are immutable. Verify 1/2/4/8 threads without concurrent runs,
   exact cross-worker hashes, and the same regression checks. Handle World copy,
   snapshot/reset and deterministic failure reporting explicitly.
3. Evaluate two substeps as a separate physical configuration after the above
   measurements. Compare within-configuration replay and cross-worker hashes;
   do not demand identical trajectories between two and four substeps. Reject
   it if any Cycle 6 regression check fails; retain the qualified four-substep
   implementation without inventing a fourth repair.

The sequence may change only within the three-candidate budget if a measured
candidate fails. Freeze each complete candidate in Git before its first measured
execution. Any subsequent physical/algorithmic repair consumes the next slot.

## Reporting and stop

Use actual summed geometry-call counts, not `candidate_pairs` (a per-tick maximum),
for per-pair costs. Distinguish the sum of individual task elapsed times from
parallel batch wall time; the latter per-pair value describes throughput. Split
plane/SDF calls where possible. Report setup, engine capacities and process RSS
separately; worker scheduling resources are execution-only and excluded from
physical hashes, while their memory remains visible.

Record source/binary hashes, compiler/CPU and available affinity, thread count,
substeps, full CSVs, reset/replay, independent SAT/floor, five/six-second sleeping,
median/P99/maximum, narrowphase share and before/after per-pair cost. After three
candidates stop, preserve evidence and publish the checkpoint. No Gate 2/3 work
or additional performance candidate is implied by this authorization.
