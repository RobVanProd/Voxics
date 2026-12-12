# R5A: fixed work attribution, not another engine candidate

**Why the whole-frame cap is still hard.** On the same 216-body R4B
trajectory, at eight workers over the crowded ticks 36–65, discovery
costs 18.78 ms on average, but even everything **outside** it costs
8.14 ms. Speeding up just one cannot bring the whole tick below 4.5 ms.
The next experiment will target both. No altered result fed back into a
World. One live slot remains.

[Source trajectory](prp02-r4b.md) · [Counts, stage clocks and pins](../../reports/prp02/r5a-pair-profile.json)

## Fixed input

From a 1-worker replay of the unchanged load-horizon response, write the
ordered calls, original transforms, margins, history, two classes of
counter and canonical output fields. Encode little-endian 64-bit words,
never object padding. Also save every raw dynamic SDF witness in submission
order. Rebuild all 216 shapes from the seed and repeat **only** these
queries, never advancing the world with their results. Check both anchors,
normal, separation (including signed zero), feature and kind bitwise. A
wrong feature and a 1-ULP coordinate perturbation must both be detected.

All 52,337 dynamic and 11,524 analytical plane calls agree on reduced
outputs and per-call counters. All 6,157,251 raw dynamic witnesses match.
Plane raw points are **not** exported, but their count (324,364),
manifolds and work are checked. Of 245,488 reduced contacts, 231,400
become solver rows; the difference is the independently counted discard
for sleeping contacts. Per-tick totals reconcile with the earlier clean
matrix. The export and two instrumented World runs still reproduce
all 360 corresponding state hashes, SAT readings and seed counters.

## What the clocks say

Additional clocks perturb work and include scheduling. These are **not**
fresh acceptance timings. Phase means, ms, ticks 36–65 inclusive:

| Workers | Queries + merge | Hydrate + sort | Support/impact seed | Velocity | Cache + integrate | Position | Other | Total |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 115.905 | 1.433 | 3.260 | 2.205 | 0.753 | 0.574 | 1.155 | 125.285 |
| 8 | 18.778 | 0.751 | 1.529 | 2.960 | 1.050 | 0.719 | 1.132 | 26.921 |

Adjacent phases include bookkeeping (e.g. integrate includes prior-cache
replacement; queries include history lookup). The ratio of the serial
terms between runs need not be stable. In particular a split clock does
not establish which part of velocity time is arithmetic vs host cost.
Measure against fixed row inputs next.

The isolated **serial** SDF replay took 7.476 and 7.384 s without inner
clocks. Splitting the loops gave 1.948/1.922 s surface samples,
4.088/4.061 s patches, and 1.393/1.365 s reduction. A separately timed
subset, 4,705,599 negative-value projection calls, took 2.013/1.977 s
**within** the first two categories. Analytical plane calls add only
0.127–0.135 s. These times exclude field construction, reading and
checking the tape and raw witness copying. They do not forecast live
parallel wall-time savings.

## Where exact reuse might help

Reset the census on each half of each pair. A repeat requires all three
target coordinate words to agree; no epsilon and no equality of rounded
cell IDs. The 'vertex' label includes the stored face centers as well
as corners. Reuse of a full query requires a prior full query, not just
a scalar. Reuse of an exit projection requires a prior projection,
not just the raw query at the same location.

* 3,741,438 optimized patches; 2,471,492 final full-query points were
  repeats, including 2,208,785 at an earlier stored sample.
* 7,210,057 of 23,530,289 projection probes were spent re-projecting
  a repeated point, of which 6,891,587 matched prior sample locations.
  The census leaves 1,917 secondary recovery probes outside the primary
  projection labels, separately reconciled in the receipt.
* 14,965,752 scalar corner trials; 4,609,941 had an earlier scalar or
  full probe. Conversely only 226,712 of 10,465,007 accepted descent
  full probes repeated a previous full probe. An unbounded memo table
  on all points is not supported by this pattern.
* Total SDF work: 56,680,739 scalar and 21,974,760 full probes. A
  repeated point is **not** permission to discard the candidate: incident
  normal masks, source anchors, witness identity, compatibility recovery
  and selection history still matter.

## Reproduce

At this commit, start from a clean Make build, and the R4B matrix
from [the previous recipe](prp02-r4b.md#reproduction). Use a fresh
ignored folder. Keep the clocked runs separate from other work.
Raw tapes use about 636 MiB and are regenerated, not checked in.

```sh
set -eu
make -j2
f=reports/gate1-columns; d=build/r5
mkdir -p "$d"
python3 "$f/pair_capture.py" export "$d/export"
python3 "$f/pair_capture.py" timer "$d/timer"
c++ -std=c++20 -DNDEBUG -O3 -ffp-contract=off -Wall -Wextra -Wpedantic \
    -Iinclude -Itests "$f/pair_replay.cpp" \
    build/brickmap.o build/collision.o build/manifold.o build/plane.o \
    build/world.o build/narrowphase_executor.o -pthread -o "$d/pair_replay"
"$d/pair_replay" "$d/export" raw > "$d/raw.out"
for mode in census timed exits reference; do
    python3 "$f/pair_probe.py" "$mode" "$d/$mode"
done
"$d/census/run" "$d/export" raw > "$d/census.out"
for run in reference1 timed1 exits1 exits2 timed2 reference2; do
    "$d/${run%?}/run" "$d/export" timed > "$d/$run.out"
done
python3 "$f/pair_report.py" "$d" build/prp02-r4b > "$d/report.json"
```

Raw tape hashes are pinned in the checker. Reprocessing the same raw
artifacts reproduces the receipt; new wall clocks and their digests
will naturally differ.
