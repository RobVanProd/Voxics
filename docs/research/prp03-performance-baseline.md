# PRP-03 performance P0 — fresh R9 reference, **strict fail**

[Brief](prp03-performance.md) · [unrounded clocks](../../reports/prp03/performance/baseline-time.csv) · [per-tick counters, memory, hashes](../../reports/prp03/performance/baseline-R9-work.csv) · [receipts](../../reports/prp03/performance/baseline-receipt.json) · [verification code](../../reports/prp03/performance/clocks.py)

No engine change, no Physics branch changes and no candidate here. Four fresh processes on Dot Cloud, 2026-12-12 12:37:36–12:38:21 UTC. AMD EPYC 9V74 80-Core Processor as reported by the VM, nine logical CPUs allowed (0–8), eight workers **including** caller, no new pinning. GCC 14.2, Make fixed policy, -O3 -DNDEBUG -ffp-contract=off. Cooperative exclusive flock against the concurrent Physics track around all four measurements; neither exclusive hardware nor noise-free. Summed process wall 44.78 s; child user/system 77.10/1.63 s, including observer and reset runs. Not a target-machine or gameplay benchmark.

PRP-02 baseline [d34ef96](https://github.com/RobVanProd/Voxics/commit/d34ef9632ec46a4a3f39544f6fca317bda6b6e67) plus brief only. Local transport commit e5ac56e4acf2e3e9172d19c635c2eda2e467665f has the same tree 3537e421b0f8f56860d2f59b7e557197f0bb07d2 as [c015386](https://github.com/RobVanProd/Voxics/commit/c0153866fbc52baff6d2442ebadfea701d8986d1). Clean binary SHA-256 `23fa243d4a9696b82fa81a5e8477878eb462d5b36aa5f705b3ee000439a4c3c0`, identical to [R9 F](../../reports/prp02/r9-matrix.json). Unmodified benchmark, fixed work + load horizon, 216 bodies, seed 1448040521, four substeps, all 360 ticks. Each run reproduced the [R9 state sequence](../../reports/prp02/r9-primary.csv), exact reset and exact replay. All 216 asleep from tick 140 onward; independent peak SAT 22.510046 mm (156/120) at tick 34. Accounted engine peak 59,969,172 B, not process RSS.

## Tick 34, ms

| Process | Broad | Narrow | Solver | Inner physics | Whole caller |
|---:|---:|---:|---:|---:|---:|
| 0 | 0.288 | 7.527 | 6.024 | 13.919 | 13.969 |
| 1 | 0.286 | 6.526 | 7.533 | 14.441 | 14.476 |
| 2 | 0.302 | 7.487 | 6.038 | 13.937 | 13.982 |
| 3 | 0.290 | 6.775 | 5.358 | 12.507 | 12.669 |

Median solver **6.031**, narrow phase **7.131**, caller **13.975**. Even hypothetically free narrow phase leaves an over-budget solver in every observation. 733 collision jobs (589 field, 144 plane), 612,764 SDF queries, 2,804 total contact rows, two accepted block impact trials, 40 seeded rows and 144 linearizations. Stage medians need not add; summed pair elapsed is concurrent work, not caller time. The external independent SAT observer is outside caller timing.

## Whole caller, ms

| Process | Ticks 36–65 mean / median / p95 / p99=max | Full median / p95 / p99 / max | Full ≥4.5 | Longest miss streak | Total positive excess | Peak service debt |
|---:|---|---|---:|---:|---:|---:|
| 0 | 12.798 / 12.548 / 16.541 / 17.904 | 0.525 / 12.890 / 16.246 / 17.904 | 97 | 92 | 567.87 | 565.91 |
| 1 | 14.744 / 13.291 / 28.112 / 31.808 | 0.500 / 13.295 / 21.788 / 31.808 | 88 | 87 | 585.81 | 584.59 |
| 2 | 12.278 / 12.165 / 12.923 / 15.930 | 0.504 / 12.472 / 14.670 / 16.297 | 90 | 88 | 504.40 | 503.96 |
| 3 | 12.905 / 12.718 / 14.548 / 17.496 | 0.529 / 12.993 / 17.496 / 36.981 | 88 | 87 | 569.44 | 567.91 |

All 120 crowded calls missed. Median is the midpoint for even samples, percentiles nearest rank. Positive excess sums max(0, cost−4.5); [debt](prp02-bursts.md) can recover on later faster ticks but cannot bank idle time. Neither replaces the strict maximum test. Every run exited 1 (complete gate failure), no excluded runs.

## Reproduction

Verify and regenerate all stage statistics using only the lossless archive:
```sh
python3 reports/prp03/performance/clocks.py
```
The verifier joins shared work rows to each process's seven clock columns, checks each reconstructed benchmark CSV byte for byte by SHA-256, then compares 360 state hashes and checks reset and replay receipts. Clock archive sample indices are in receipt order. Receipts retain engine and observer identities, raw file hashes, UTC, CPU, configuration and qualification flags. For a new run use a clean **R9** checkout with the same compiler; this command refuses a changed binary:
```sh
make -j2 research-fixed
flock /tmp/voxics-prp03-cpu.lock python3 reports/prp03/performance/clocks.py \
  --run build/pre03-fresh --archive build/pre03-fresh/archive
```
Original invocation used the same frozen [execute](../../reports/gate1-columns/fixed_runs.py) function and cases followed by offline packing. No intrusive attribution in these clocks.

## Decision before candidate work

Measure actual per-job critical paths and repeat structure in a **separate** diagnostic build first. Test two competing explanations: avoidable cross-component work or within-block repeated work at 34, versus redundant field queries or imbalance in crowded collision dispatches. No changed equations, ordered contacts, four-substep schedule, or weaker gate. For each distinct live candidate freeze sources before the first full run; at most three per [bounded rule](../gate1-plan.md#bounded-debugging). Use fresh same-host interleaved R9/candidate pairs, both start orders. Primary comparisons: paired tick-34 solver and whole caller, and crowded caller mean and sustained excess; publish misses and tails even on regression. Exact contact/replay and the validation matrix are required separately. No phase win is a strict pass.
