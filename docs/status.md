# Voxics research status

## Gate 2 structural solver (2026-12-14)

**Not qualified: 72 of 73 frozen criteria pass.** `voxics::structure` is a
read-only rigid-body-spring equilibrium analysis over a BrickMap, preregistered
in [the protocol](gate2-structure-protocol.md). The cantilever, fixed-fixed,
column, shear, tilted-friction and two-story undercut cases all pass. The B1
edge-4 control fails at 5.7e-3: a section split into node layers has a root
stress that is not determinate, so the preregistered exactness claim was
wrong for it. Gate 1 timing remains failed and is not relabelled.
Decision (2026-12-14): Gate 2 stays failed on this case set. The criterion
is not amended after the fact. Any retest would be a new case set,
written and frozen before running, as Gate 2b.
[Result and diagnosis](gate2-structure-result.md)

**Gate 2 release wiring (S-series, 2026-12-14): passes, attempt 1.** An
opt-in lab call, `lab::releaseStructure`, analyses a static World body and
moves each detached component into a new dynamic body, atomically. Against
pre-registered expected sets:
* the 940-voxel B1 beam and the 2,048-voxel F1 left bay detach exactly;
* mass and pose are exact to 1e-14;
* the bay falls freely with 3.6e-16 m overlap;
* 42 hashes match across repeats and 1 or 4 threads.

The solve takes about 1 ms, but the World side does not: each `cutVoxel`
on the frame costs 645 ms and each split 0.1–0.6 s, all in collision-field
rebuilds. This is not a Gate 2 qualification.
[Result](gate2-release-result.md)

## PRP-05 interactive experiment

**Mill brittle glass (opt-in, `--glass`, 2026-12-14).** Panes now fail whole
and break into glass-only shards. The default Mill is unchanged bit for bit.
Glass stays opt-in (decided 2026-12-14).

A pre-registered sweep of 24 distinct x shifts finds glass neutral for the
demonstration collapse:
* 23 shifts collapse in both modes;
* none collapses only with glass off;
* at one shift the *default* misses its own check;
* the median drop difference is +0.0124.

The exact take's glass miss (drop 0.1827) is attributed to a fragile
collapse check, which is inferred. The first sweep was degenerate (only 4
distinct trajectories) and is not used as evidence.
[Details](research/mill-glass.md)

**Mill support-solve cost (measured for the UGE exchange, 2026-12-14).**
The Mill solves one scalar unknown per patch: 1,554 free patches and
4,161 springs at the start. Each solve is a warm-started CG taking about
1 ms (1.6–2.0 ms P99), at most once per tick and only after a
structural change: 325 solves in 2,700 ticks. Bending enters through a
heuristic pass, not the solve. The Gate 2 6-DOF solver costs 237 ms on
1,908 nodes, so this cheapness is partly the scalar model.
[Details](research/mill-support-cost.md)

The opt-in four-story Yard 04 game runs with `make -j2 play` on
`research/prp05-multistory-playable`. It uses a dedicated modular collision
path. [PRP-05 measurements, controls and limits](research/prp05-multistory.md)
apply to this building only. Earlier World and Gate 1 results below stand.

## PRP-02

**Required pile physics passes with the research switches. Gate 1 still
fails timing.** On `research/prp02-voxics-20261212`, the optional R4B
response and R9 build preserve exact 1/2/4/8-worker replay, with
216/216 asleep from tick 140 and 22.510 mm maximum tick-end SAT.
All 120 crowded measurements exceeded 4.5 ms. Additional layout
checks: 5/8 physical passes. All three candidates used, no fourth
attempt, no promotion. [Results, limits and next decision](research/prp02-outcome.md)
· [Full reproduction](research/prp02-r9.md#reproduce)
· [Reopen saved failures](research/prp02-r9-controls.md)

## Historical Cycle 6 status (different acceptance floor)

This section records the older Cycle 6 scope and its default engine,
not the PRP-02 opt-in result above.

**Four-substep regression correctness passes. Gate 1 performance still fails.**
All three authorized Cycle 6 candidates are complete, and engine changes are
stopped pending the next bounded direction. Publication is authorized. Gates 2
and 3 remain blocked.

Retained measured engine: `7c0a60e4c18e8c38d25c75f6fac8beb8d9594dfd`, branch
`research/gate1-baseline`. Later commits archive evidence, documentation and CI.
The default remains four substeps and one total thread; select `--threads`
explicitly. Eight threads was the best measured accepted configuration on this
host, with nine logical CPU slots available.

| Check | Retained four-substep implementation |
|---|---:|
| C++ component executables | **24/24 pass** |
| Python assessment contract tests | **10/10 pass** |
| Full fixture | **216 irregular bodies, 360/360 ticks** |
| Maximum SAT / floor intrusion | **26.870541 / 6.022347 mm** |
| Sleeping at 5 s / 6 s | **210/216 / 210/216 (97.2222%)** |
| Actual warm matches | **435,155 / 471,118 (92.3665%)** |
| Reset / within-run replay | Exact / **360/360** |
| Cross-thread replay | Exact initial state and **360/360**, all 1/2/4/8 pairings |
| Trajectory versus frozen Cycle 5 | Initial state and all **360 hashes identical** |
| Eight-thread physics median / P99 / maximum | **8.196379 / 32.692717 / 44.227276 ms** |
| Eight-thread narrowphase share | **79.1673%** |
| Narrowphase wall time per actual pair | **22.937 us**, versus frozen baseline **173.180 us** |
| Peak contacts | **875** |
| Eight-thread peak engine capacity / process RSS | **59,284,116 / 62,210,048 bytes** |

The user's explicit Cycle 6 floor is SAT <=27 mm, >=97% sleeping at five seconds,
exact reset and complete deterministic replay. It passes. The historical strict
25 mm/all-body-sleep gate remains a failure. The unchanged maximum physics target
is **<4.5 ms**; the best accepted maximum is **9.83 times** that budget.

Narrowphase throughput improves **7.55 times** against a fresh frozen Cycle 5
run while physical/query work is identical. Scalar-only field probes and ordered
projection pruning provide single-thread savings. A persistent pool discovers
pairs independently; sorted merging preserves serial wake/cache/solver order.
No physical tuning, extra geometry sweeps or forced sleeping is included.

The six-cube prerequisite remains qualified: **7.340305 mm SAT**, **4.421018 mm
floor intrusion**, **91.7354% warm reuse**, persistent sleep at **1.866667 s**,
exact reset and 360/360 replay.

## Rejected two-substep experiment

One and eight threads both complete 360 ticks and agree exactly, but the physical
configuration fails: **81.236104 mm SAT**, **17.123801 mm floor intrusion**,
**54.734559 mm retained contact penetration**, **1/216 sleeping at five seconds**,
and **15/216 at six seconds**. Warm reuse drops to **83.9628%**. Eight-thread
timing is 13.939107/19.490902/21.434985 ms; this is a different, failing workload
and does not qualify as a speedup.

The minimal static peak repro verifies tick-47 bodies 153/189 at 81.236104 mm SAT.
A fresh base-margin query returns one contact at 2.664112 mm. It records zero
world steps and excludes prior cache, travel-expanded margin and surrounding
bodies; it is geometry evidence, not a causal replay. Four substeps remain in use.

## Evidence and next boundary

Read the [complete Cycle 6 report](cycle6-status.md),
[summary](../reports/cycle6-summary.json),
[thread matrix](../reports/cycle6-attempt2-results.json),
[independent audit](../reports/cycle6-attempt2-audit.json),
[rejected candidate](../reports/cycle6-attempt3-results.json), and
[debugging ledger](../reports/debug-ledger.md). Reproduction commands are in the
[README](../README.md). The report distinguishes batch wall throughput, summed
per-task elapsed time, named capacity bounds and process RSS.

The shared-host measurements also include a 7.031 ms maximum outside narrowphase,
with a 6.252 ms serial solver sample. Further performance work should profile both
remaining query work and that serial latency; adding workers alone does not prove
the target. No fourth candidate or Gate 2/3 implementation is authorized.
Documentation, read-only checks and publication may continue.

Historical reports: [Cycle 5](cycle5-status.md), [Cycle 4](cycle4-status.md),
[Cycle 3](cycle3-status.md), [Cycle 2](cycle2-status.md), [Cycle 1](status-cycle1.md).
