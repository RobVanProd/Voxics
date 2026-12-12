# PRP-03 Performance A2: collision stencils in a live world

[Source freeze and decision](prp03-atlas-candidate.md) · [Complete tables, including each tick 34](prp03-atlas-tables.md) · [Raw clocks](../../reports/prp03/performance/a2-time.csv) · [R/F work](../../reports/prp03/performance/a2-R-work.csv) · [G work](../../reports/prp03/performance/a2-G-work.csv) · [Receipts](../../reports/prp03/performance/a2-receipt.json) · [Statistics](../../reports/prp03/performance/a2-summary.json) · [Pair order, sensitivity and work](../../reports/prp03/performance/a2-evidence.json)

**Attempt 2 of 3. Strict Gate 1: FAIL.** R is the pinned R9 fixed-work reference. F adds the A1 impact frontier. G adds A2's packed shape data and masked searches to F. All use the identical physical R4B policy. Comparing G to F isolates the collision change; comparing G to R tests the combined candidate. This is a CPU physics benchmark on the cloud host, not a game frame or a projection for another machine.

## The collision change helped across 30 crowded ticks, but missed every one

The combined candidate cleared all four predeclared **engineering** screens. On tick 34 it beat R on solver and caller time in 12/12 blocks. The new work in G is specifically a collision change: G beat F on tick 34 narrow phase in 11/12 blocks, but on solver only 5/12. Do not attribute A1's solver gains to the stencil.

| Measured ms | R9 | A1 front | A2 front + atlas | Paired G/R (wins) | Paired G/F (wins) |
|---|---:|---:|---:|---:|---:|
| 34 solver | 5.769 | 3.780 | 4.007 | .675 (12) | 1.030 (5) |
| 34 narrow collision | 7.876 | 7.827 | 6.890 | .864 (11) | .853 (11) |
| 34 broad + narrow | 8.180 | 8.196 | 7.177 | | |
| 34 whole caller | 14.227 | 11.982 | 11.202 | .795 (12) | .923 (9) |
| 36–65 narrow mean | 10.174 | 10.360 | 8.702 | .828 (11) | .837 (12) |
| 36–65 caller mean | 13.324 | 13.820 | 12.205 | .890 (10) | .867 (11) |
| 36–65 caller excess above budget, sum | 264.734 | 279.586 | 231.160 | .831 (10) | .805 (11) |
| 1–360 caller mean | 3.118 | 3.163 | 2.827 | .900 (9) | .882 (11) |

Entries are medians of 12 processes per arm. Ratios are medians of the 12 individual within-block ratios. The direction held in both order groups on the crowded caller: G/F .912 when G ran first of those two, .859 when it ran later. Nearest-rank tails below pool individual ticks. **The full mean includes many sleeping ticks**, not representative of the active pile.

| Caller window | p95 R / F / G | p99 R / F / G | Worst R / F / G | Misses R / F / G |
|---|---:|---:|---:|---:|
| 36–65 × 12 | 18.446 / 18.066 / 15.815 | 30.072 / 29.836 / 24.116 | 39.702 / 45.144 / 33.634 | 360 / 360 / 360 of 360 |
| 1–360 × 12 | 13.301 / 13.420 / 11.639 | 17.611 / 16.248 / 14.794 | 39.702 / 46.305 / **91.995** | 1,077 / 1,075 / 1,059 of 4,320 |

G still had 83–97 late calls per run and 80–90 consecutive late calls. Even picking the fastest G process at each tick would leave 80 late ticks. The inner physics clock missed 1,057 times on G. Median peak cumulative unserved work under the 4.5 ms service model: 525.315 / 532.947 / 421.956 ms. This is an accounting model, not rendered-frame latency.

## Keep the worst call in view

**Block 6, G first, tick 83** had 91.994547 ms caller, 91.932135 ms inner, **74.680 ms solver** and 16.78 ms narrow. The other 11 G observations at that tick took 7.34–12.57 ms whole; G solver median there was 1.984 ms. R and F maxima at that same tick were 12.72 and 14.05 ms caller. All G runs had precisely 648 pair calls, 477,009 probes, 2,208 contact rows, 71 load trials (all accepted), 195 linearizations and **zero turnover impacts** at 83. Identical tick state 9708472977955161391. So the outlier is not another tick-34-style impact or more recorded solver work. These are elapsed stage clocks, not per-thread CPU times. They cannot decide between preemption, waiting, a data-dependent execution cost not represented in the counters or another cause. It stays in every summary. A lower p99 does not establish a reliable upper bound.

## What it cost

36–65: all still execute 26,493 collision pairs (22,173 field and 4,320 plane), 9,271 linearizations, 1,814 load trials and zero turnover trials. G replaces 23,979,446 field dispatches with 19,569,918; full dispatches 56,030,176 → 45,606,916. Tick 34: 612,764 → 512,431 probes, 144 impact linearizations unchanged. Counters include declined stencil attempts and fallback; processing a vector packet costs time even in padded lanes. Median per-run crowded **sum of pair elapsed times per tick**, including overlap, was 64.460 / 65.437 / 52.564 ms. It is not wall time.

Accounted peak engine capacity: 59,969,172 / 59,969,172 / 67,052,244 bytes. G paid exactly 7,083,072 extra bytes on every tick. Peak process RSS maxima: 62,926,848 / 62,849,024 / 69,820,416 bytes. Median entire setup: 7,360.3 / 7,397.4 / 7,404.4 ms; this includes all initial shape and fixture work, not a standalone bank-build clock. No claim setup was free.

For scale, subtracting the *entire* solver elapsed from each G crowded caller still leaves 360/360 over budget; subtracting only the entire narrow phase leaves 24/360. Halving both elapsed stages leaves 360/360 late. This sensitivity calculation holds every other elapsed term fixed. It is neither a lower bound for changed scheduling nor a prediction about a different architecture.

## Native run

2026-12-12 13:56:22–14:03:03 UTC, same Dot Cloud VM, AMD EPYC 9V74 reported, affinity 0–8, GNU 14.2 Release, -O3 -DNDEBUG -ffp-contract=off, eight workers including caller. All 12 balanced triplets as frozen; continuous cooperative exclusive lock, no concurrent physics track or other heavy benchmark here. This is not dedicated hardware. All 36 fresh native processes counted; wall sum 396.75 s, child user + system 688.18 s including setup, checks, oracle and replay. No human intervention.

All 36 completed, exit 1 for timing. The original 216 pieces slept from tick 140 onward, peak independent occupied-cell overlap 22.510046 mm at tick 34. Every process matched R9 on all 360 hashes, reset and replayed exactly. Non-clock CSV columns match R9 except the three predicted query counters and charged bank storage in G, all checked row by row. These are primary results; exact ordered streams, other worker counts and transfer controls are a separate check.

### Source, clock and processing identity

Three clean checkouts; local transport commits map to GitHub trees:

|Arm|Local ID|Remote commit|Verified tree|
|---|---|---|---|
| R |89353ff0707e8b381f3da760a55ac343e47b3c9a|[af47613](https://github.com/RobVanProd/Voxics/commit/af4761390c554d762aaf88cfa59a3102229af4cf)|a2ec60998a00a6e177e6056c147eb70107961ffb|
| F |f7580884d3d181e58c8615bce690d77e3440a942|[a6ba0bf](https://github.com/RobVanProd/Voxics/commit/a6ba0bf6eed57ad32e46038e0aa1635d6f7c4346)|d38864206e1a728013e72bac5913cc26e2ef4aae|
| G |2e998c66615c231f1b2d7138298ff82603eb93b0|[86ffe9b](https://github.com/RobVanProd/Voxics/commit/86ffe9bb0ffc8797c8a1a2a1baabf73d512ce10c)|51679c28d58a2300fbcbde48661d1535c8733b4c|

Gate command and recipe in the source freeze. For each run the archive factors the non-clock fields once and separately stores every clock column, including the independent oracle outside the tick. Each original CSV round-trips to the recorded SHA-256. For offline verification:

~~~sh
p=reports/prp03/performance
python3 "$p/atlas_evidence.py" | cmp - "$p/a2-evidence.json"
python3 "$p/atlas_tables.py" | cmp - docs/research/prp03-atlas-tables.md
~~~
