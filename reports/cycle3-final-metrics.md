# Cycle 3 final measured performance and memory audit

**Gate 1 failed.** The recorded Attempt 3 run completed **260/360 ticks**, or
**4.333333333 seconds**, then hit the predictive motion guard on attempted tick
261: `CCD_BUDGET_EXCEEDED: body 185 surface travel=2.003869 voxels/substep; limit=2.000000`. The audit below uses saved reports only. It does not
run the engine, add a fix, or consume a new physical attempt.

## Evidence and scope

- Frozen engine: `9fd6f799d169abea537dab08078f99f4d43c4667`.
- Inputs: [CSV](cycle3-attempt3-gate1.csv), [benchmark summary](cycle3-attempt3-gate1.json),
  and [run manifest](cycle3-attempt3-gate1.manifest.json).
- Reproducible derived values, input SHA-256 hashes and arithmetic checks:
  [cycle3-final-metrics.json](cycle3-final-metrics.json).
- Host reported by that run: **AMD EPYC 9V74 80-Core Processor**; **one simulation thread**;
  compiler **14.2.0**; flags `-O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -ffp-contract=off`.
- Fixture: 216 chunks, 23,368 dynamic voxels, seed 1448040521, 60 Hz fixed ticks,
  two substeps, six velocity sweeps and two position sweeps per substep.

The CSV contains exactly the contiguous completed ticks 1–260. Tick 261 returned
no complete step metrics. The aggregate counters and timing exclude the aborted
tick and the replay. The independent SAT observer runs after the physics clock;
its saved total is **558.159623 ms**.
The manifest's **309.201678 s** process wall time includes setup,
forward execution, observers, reset and replay and is not a physics percentile.

The consumed metric-definition source files match the frozen manifest hashes.
All common integer sums reconcile exactly with the summary JSON. Timing sums
reconcile within 0.000001 ms, allowing for the summary's printed precision.

## Physics timing

The ordinary median averages the two middle observations for an even sample
count. `gate1_bench` instead labels its **nearest-rank P50** as `median`: sorted
element `ceil(p*n)`, using one-based indexing. Both are shown to avoid silently
changing the reported statistic. P99 uses that same benchmark nearest-rank rule.

| Completed cohort | Ticks (range) | Ordinary median ms | Benchmark P50 ms | P99 ms | Maximum ms |
|---|---:|---:|---:|---:|---:|
| All completed / active | 260 (1–260) | 675.371733000 | 674.062237000 | 929.219427000 | 980.800600 |
| Any contacts | 242 (19–260) | 707.579752500 | 704.501863000 | 929.219427000 | 980.800600 |
| Dynamic-body contacts | 238 (23–260) | 717.149975000 | 712.454474000 | 929.219427000 | 980.800600 |
| No contacts | 18 (1–18) | 0.280533500 | 0.277098000 | 1.439531000 | 1.439531 |

All 260 completed ticks have at least one active body. The first 18 have no
contact rows; contacts begin on tick 19 and dynamic-body contacts on tick 23.
The maximum physics time, **980.800600 ms**, occurs at tick 97.
**239/260** completed ticks meet or exceed
the strict 4.5 ms limit, starting at tick
**22**. The benchmark's timing gate
checks the maximum, not just P99.

### Aggregate measured time

| Recorded component | Sum over completed ticks, ms | Fraction of physics |
|---|---:|---:|
| Broadphase | 62.598626 | 0.041665851% |
| Narrowphase | 149,037.589019 | 99.199908139% |
| Solver | 1,099.558134 | 0.731869501% |
| Other | 39.898405 | 0.026556509% |
| **Total physics** | **150,239.644184** | **100%** |

“Other” is the difference between the complete physics timer and its three
recorded components. Nested query time is charged to narrowphase and removed
from the position/final solver timer by the engine. These are cumulative time
shares; they are not averages of per-tick percentages.

Narrowphase accounts for **99.199908%**
of the recorded cost. This does not make Gate 1 a threading-only problem: the
same prefix fails geometric tolerance and pad containment, and the requested
run never completes. No threading speedup is inferred.

## Field work and projection

There are **516,582,431** recorded SDF field probes. The phase partition is
derived directly from the existing position and final counters; discovery is
the remainder.

| Phase | Field probes | Fraction of all SDF probes |
|---|---:|---:|
| Discovery | 220,336,557 | 42.652739191% |
| Position | 237,072,685 | 45.892517975% |
| Final reporting | 59,173,189 | 11.454742835% |

Interior projection contributes **374,414,639 probes**,
**72.479166253%** of the SDF total,
and **63,762,215 zero-face tests**. Projection probes
are already included in the phase totals and must not be added again.

This is a **work-counter fraction, not a timing fraction**. The counter mixes
interpolated-field evaluations with direct stored int8 node reads. Those
operations have different costs. The saved data has no projection-only clock
and no projection-by-phase breakdown, so neither can be reconstructed here.

Analytical floor queries are separate: **4,755,204** direct
plane evaluations, including **1,581,416** refresh
evaluations and **3,173,788** discovery
evaluations. Discovery used **20,457** eligible analytical
pair calls and emitted **79,860** reduced analytical rows.

The prefix records zero projection failures, invalid gradients, saturated
queries and outside-band query failures. It also records
**3,044,208/11,089,563** bounded
patch-search limit hits (**27.451109%**).
That counter does not establish a globally complete contact search.

## Stored candidates and reduced rows

The run performs **two full geometry discoveries per tick** and **five stored
candidate refresh passes per tick**: before four position sweeps and once for
final reporting. The latter passes re-evaluate admitted source witnesses; they
do not discover previously absent features. Selected rows also receive current
pose checks, included in the field counters above.

| Recorded work or capacity | Completed-prefix value |
|---|---:|
| Full geometry discovery passes | 520 |
| Stored candidate refresh passes | 1,300 |
| Candidate witness evaluations during refresh | 22,690,634 |
| Refreshed candidates admitted | 21,912,738 |
| Reduced rows generated by refresh | 1,899,595 |
| Reduced rows generated by discovery | 801,314 |
| Total rows generated across all passes | 2,700,909 |
| Final retained rows across ticks | 380,061 |
| Raw discovery candidates across ticks | 9,074,994 |
| Exact duplicates removed across discovery and refresh | 9,588,932 |
| Peak simultaneous stored witnesses | 25,332, tick 37 |
| Peak simultaneous reduced rows | 1,970, tick 160 |
| Largest raw discovery-candidate count per tick | 49,877, tick 90 |

Admission is **96.571731%**
of refresh evaluations. Reduced refresh rows are
**8.668908%**
of admitted refresh candidates. These are repeated pass counts, not unique
physical contacts. Duplicate removal spans both discovery and refresh, so its
total must not be subtracted only from the raw discovery count.

## Memory

| Measurement | Bytes | MiB | Scope |
|---|---:|---:|---|
| Peak recorded engine capacity | 61,451,056 | 58.604294 | Forward prefix, tick 90 |
| Peak stored candidate pool | 2,451,264 | 2.337708 | Forward prefix, tick 37; already included in engine capacity |
| OS process peak RSS | 64,561,152 | 61.570312 | Process high-water mark, including setup and replay |

The engine estimate counts owned capacities and the stored candidate pool. It
omits allocator/node overhead and other transient step workspaces. RSS measures
the process under a different accounting and time scope. Their difference is
not an allocator-overhead measurement. Peak pool and peak engine capacity occur
on different ticks and must not be added. This incomplete run does not establish
steady-state or large-scene memory behavior.

## Geometry, containment and the last completed state

| Check | Recorded result |
|---|---|
| Maximum independent voxel SAT overlap | **40.640340941 mm**, tick **131**, bodies **24/60** |
| Maximum final admitted-contact residual | **37.100778259 mm**, tick **131**; its pair is not logged |
| Maximum intrusion of corners covered by the finite floor | **28.851895199 mm**; exact tick/body unavailable in these reports |
| Geometric tolerance | 25 mm; all three maxima exceed it |
| First body center outside the pad | Tick **148** |
| Centers outside the pad at tick260 | **38/216** |
| Floor tunneling observed in completed ticks | None recorded inside the finite footprint |
| Finite body states in completed ticks | All recorded states finite |
| Final maximum linear / angular speed | **20.871354415 m/s / 16.097005633 rad/s** |

The worst SAT and admitted-contact values occur on the same tick, but the CSV
identifies only the SAT pair. It does not prove that pair also produced the
largest contact residual. Contact residuals come from the freshly reselected
**admitted witness pool**, not a new full geometry search.

The covered-floor maximum comes from the summary JSON. The CSV's
`lowest_surface_y_m` includes **all corners, including corners outside the
finite pad**. A corner can leave before its body's center. Therefore this audit
does not infer a covered-floor peak tick from the CSV minimum y, and does not
describe the final -19.799859 m global minimum as floor tunneling.

| Tick | Physics ms | SAT overlap mm | Admitted residual mm | Peak rows | Sleeping | Centers off pad | Global minimum y, m |
|---|---:|---:|---:|---:|---:|---:|---:|
| 256 | 266.984281 | 24.206371 | 14.642004 | 1512 | 4/216 | 36 | -18.405145 |
| 257 | 278.199794 | 23.918655 | 14.524996 | 1495 | 0/216 | 36 | -18.755663 |
| 258 | 276.237032 | 24.050812 | 14.340660 | 1470 | 0/216 | 37 | -19.104138 |
| 259 | 294.033104 | 23.945794 | 14.217567 | 1464 | 0/216 | 37 | -19.450855 |
| 260 | 262.209076 | 23.761195 | 14.182740 | 1469 | 0/216 | 38 | -19.799859 |

At tick260 the recorded maximum actual surface travel is
**1.997056087609 voxels/substep**. The next attempted
tick reports the **predictive** guard for body185 at **2.003869**, above the
unchanged limit2. The failed tick has no complete timing, floor, SAT or contact
row in these input files.

## Sleep, reset and replay

- At the last completed state, **0/216 bodies sleep**. At most **4/216** sleep
  in any saved tick, first reached on tick256. All-sleep is never reached.
- **Sleeping percentage at five seconds is unknown**: tick300 was not reached.
  The summary's `-1` is a sentinel. Its `sleep_persisted=true` flag is vacuous
  because the entire pile never first reached sleep.
- Baseline reset took **0.079239 ms** and restored the exact
  initial state hash. Replay matched **260/260 completed-prefix hashes**.
- The requested 360-tick replay did not pass because the requested run did not
  complete. Prefix determinism is narrower evidence than full gate completion.

## Comparison limits

This is one recorded prefix on the reported CPU. Cycle2 used **AMD EPYC 7763 64-Core Processor**
and a different completed trajectory. Direct timing speedup/slowdown ratios
between those runs would not isolate the architecture change and are not
reported. CPU isolation, frequency behavior and a repeated-run timing
distribution are not established by these inputs. No projection-time split,
threading speedup, future sleep result or completed-run P99 is estimated.
