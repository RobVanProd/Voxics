# P0b — same component, two different substeps

[Benchmark clocks, unchanged engine](prp03-performance-baseline.md) · [critical jobs](../../reports/prp03/performance/p0-critical-jobs.csv) · [all tick totals](../../reports/prp03/performance/p0-job-totals.csv) · [receipts](../../reports/prp03/performance/p0-jobs.json)

**Not just a work-queue issue.** Tick 34 has 144 velocity components across four substeps. Two of the jobs dominate, both starting with contact 0/29, both 20 rows (60 reaction unknowns). One runs at substep 2, the other at 3 (zero-based). In every diagnostic run each job finished last in its own batch. Their inputs depend on advancing the previous substep. We cannot simply run these two solves concurrently. The turnover initializer alone took 3.396 ms (median of the four sums); 59 + 85 linearizations in 13 + 15 stages, before ordinary warm application and the four velocity sweeps. The largest potential here is to avoid work **inside** each linearization.

| Probe | Substep 2 prepare, ms | Substep 3 prepare, ms | Solver, ms |
|--:|--:|--:|--:|
| 0 | 1.473 | 2.098 | 5.275 |
| 1 | 1.492 | 1.848 | 5.074 |
| 2 | 1.481 | 1.841 | 5.638 |
| 3 | 1.436 | 2.016 | 5.387 |

The same mechanism cannot explain sustained over-budget ticks: only **five** impact jobs in the entire run and **none** on 36–65. There, 22,173 dynamic field jobs and 4,320 plane jobs produce 23,979,446 field probes. Even a perfect queue under the measured fixed-job model would still need 8.248 ms/tick for those batches, before merge, solver or broad phase. Exact reduction of the field work itself matters more than redistributing it.

### Separating the clocks

Intrusive, **not** a performance comparison. Means per tick for each process, then median of those four means. Sums of medians need not agree. Times in ms. Both batch types run on the same eight lanes, separated by barriers in every substep.

| Measurement | Tick 34 | Ticks 36–65 | Ticks 1–360 |
|---|---:|---:|---:|
| Whole caller, including probes and trace writes | 13.292 | 14.361 | 3.337 |
| Broad phase | 0.301 | 0.382 | 0.240 |
| Narrow phase | 7.161 | 10.154 | 2.049 |
| Collision dispatch | 6.561 | 9.261 | 1.864 |
| Collision jobs summed across lanes | 44.861 | 65.007 | 12.571 |
| Longest collision job per tick | 0.312 | 0.870 | 0.193 |
| Collision indivisible-job lower estimate | 5.608 | 8.248 | 1.612 |
| Collision busiest-lane skew / other | 0.840 / 0.270 | 0.705 / 0.308 | 0.157 / 0.100 |
| Ordered merge | 0.093 | 0.103 | 0.021 |
| Other narrow, including staging and hydration | 0.530 | 0.750 | 0.138 |
| Solver | 5.331 | 3.068 | 0.827 |
| Velocity component dispatch | 3.945 | 1.421 | 0.335 |
| Velocity jobs summed across lanes | 5.142 | 5.880 | 1.099 |
| Longest velocity job per tick | 1.941 | 0.291 | 0.074 |
| Velocity indivisible-job lower estimate | 3.517 | 0.834 | 0.190 |
| Velocity busiest-lane skew / other | 0.118 / 0.284 | 0.199 / 0.325 | 0.037 / 0.098 |
| Other velocity, including plan and gather | 0.119 | 0.159 | 0.067 |
| History advance and integration | 0.440 | 0.498 | 0.129 |
| Position island and position solves | 0.672 | 0.754 | 0.191 |
| Finalization | 0.113 | 0.177 | 0.094 |

For each substep and stage, use the largest of (longest job, summed job time / 8 rounded up) as the hypothetical lower time. Skew = busiest lane's accumulated job time minus this lower time. Other = dispatch elapsed minus busiest lane; includes launch, gaps, callback bookkeeping and drain, **not** pure wait. Wall times may include OS preemption; scheduling could change the costs. No inferred speedup. Lanes are identified by first use, no CPU affinity implied. The [checker](../../reports/prp03/performance/job_report.py) checks nonoverlapping work per lane, batch coverage, stage containment, query counts, number of rows and linearizations.

### Audit and reproduction

Four fresh eight-lane probes, 2026-12-12 12:45:06–12:45:51 UTC, exclusive cooperative lock, 78.64 child CPU seconds. Same host, compile flags and R9 inputs as P0. Instrument only a disposable source copy, pre-size indexed slots before dispatch and log after the inner tick. SHA receipts cover the full logs; the archive retains every tick's counts and timing sums as well as all 733+144 jobs for tick 34 and every other impact job in each process. All non-clock columns match P0 bit-for-text across all 1,440 observations, including memory, counters, SAT, and state hashes. Reset and replay passed in all four. Instrumentation adds scratch and trace I/O not counted in engine memory; use P0, not these numbers, for the actual benchmark.

All CSV intervals are ns. Job `begin` and `end` are offsets since batch start; `prepare` is a duration. C = collision (F field, P plane), V = velocity (I impact, L load, S ordinary). `a,b` are pair IDs or the first pair of the component; `work,passes` are queries and optimized patches, or linearizations and stages/trials. `raw,tests` are raw collision witnesses and face tests, or prepare flag and seed result enum (0 accepted, meaningful only on attempt). A tick's `largest` sums per-substep maxima while `maxjob` takes their maximum; `first,tail` sum launch and drain gaps.

```sh
make -j2 research-fixed
d=reports/prp03/performance
python3 "$d/jobs.py" build/p0-attrib --build
flock /tmp/voxics-prp03-cpu.lock python3 "$d/jobs.py" build/p0-attrib --run 0 1 2 3
python3 "$d/job_report.py" build/p0-attrib --archive build/p0-attrib
```

Next: estimate conservative collision reuse against actual R9 inputs and exact elimination/reuse against the component tape before selecting a live variant. No candidate consumed.
