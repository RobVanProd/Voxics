# R7D: test the handoff, don't add the timings

[Replay builder](../../reports/gate1-columns/handoff.py) ·
[Matrix and checks](../../reports/gate1-columns/handoff_matrix.py) ·
[All counts and clocks](../../reports/prp02/r7d-handoff.json)

The two leading detached paths work **together**. Compared with a
matched detached R4B control, eight-worker crowded time fell from
24.02 to 12.48 ms per tick. This is a reason to keep the combination,
not a claim that a live world meets the 4.5 ms limit.

## What crosses the boundary

Start from the R4B pose, previous impulse cache, old per-tick links
and path state. This is the original no-wake, floor-support-off
**tape**, not a claim that all wakes are impossible. Check the
reference has no wake and reject an unexpected one. Discard all
decoded expected rows and replace decoded travel with NaNs before
discovery. Dispatch the original pair requests, compute and sort
fresh hydrated constraints, transfer their vector and the new travel
directly, and use discovery's actual query container in the survivor
test. One executor is shared across the whole pass. Run through
impulses, history replacement, integration and two position sweeps.
No resulting pose or impulse enters the next substep.

* Map: [R4B](prp02-r4b.md), original map, contact dispatch then serial
  velocity solver.
* Work: [R5Z View](prp02-join.md), including [R5L](prp02-exit.md)
  and binary search in the sorted query vector, [fused seed/velocity
  solve](prp02-fusion.md) with direct one-worker path, [ordered
  merge](prp02-history.md). Same generic compiler flags.

Preflight at 1/2/4/8 total workers: per pass require all 63,861
query inputs and reduced manifolds, all 231,400 hydrated rows, all
1,440 complete handoffs and every physical post-state packet. The
R5Z deliberate corruptions must be caught, along with single-bit
errors in each post group: bodies, rows, cache, dynamic impulse
links, physical counters and motion telemetry. Check each post
state and per-tick workload and discovery memory counters even
in timing; omit only the mid-fragment comparisons and mutations
from the timed path. The physical post packet does not include
execution counters such as workspace sizes. Equivalent interactions
need not imply equal numbers of scalar probes between builds.

One outer clock spans discovery through position including handoff;
the harness also records individual phases. Tape loading, output
checks, observer, live tick setup, event processing, end-of-tick
links, snapshot/cache rebuilding, sleeping and returned row release
are NOT timed here. No setup, queue or worker model extrapolation.

## Measurements

Milliseconds per tick. Median of four per-pass statistics, except
Largest is the maximum seen on any pass. P95/P99 nearest rank over
all 360 ticks. Active window ticks 1–140, crowded 36–65. Same-order
worker passes nested in two opposed process orders per build;
these are not independent machines.

| Mode | Workers | Mean | Crowded mean | Median | P95 | P99 | Max | Largest |
|:--|--:|--:|--:|--:|--:|--:|--:|--:|
| Map | 1 | 23.408 | 116.643 | .531 | 116.403 | 127.916 | 162.521 | 223.294 |
| Work | 1 | 12.720 | 63.427 | .323 | 65.253 | 72.454 | 83.468 | 95.375 |
| Map | 2 | 13.334 | 65.281 | .502 | 64.430 | 78.020 | 87.994 | 135.663 |
| Work | 2 | 6.581 | 32.194 | .293 | 32.492 | 36.118 | 39.646 | 43.281 |
| Map | 4 | 7.678 | 35.402 | .532 | 35.693 | 40.821 | 54.681 | 113.411 |
| Work | 4 | 4.066 | 20.011 | .296 | 19.258 | 24.120 | 43.184 | 106.794 |
| Map | 8 | 5.083 | 24.017 | .448 | 23.180 | 27.081 | 47.067 | 57.611 |
| Work | 8 | 2.789 | 12.481 | .299 | 12.285 | 14.847 | 19.327 | 21.624 |

Work won 4/4 paired means in both declared windows at each worker
count. Paired median 8-worker ratios .5393 all / .5295 crowded;
one-worker .5364 all. Eight-worker active median 10.827 → 6.091,
quiet mean .442 → .287. Do **not** use the mostly sleeping median
to judge playability. The shared CPU contributes jitter.

Even Work at eight workers takes ≥4.5 ms for 86–88 ticks. The
query/merge stage alone requires ≥4.5 ms on 64–70; everything
except query/merge still costs that much on 2–5 ticks. During the
crowded window, stage means for query/merge, solve and position
are 9.163, 1.508 and .628 ms. Subtracting the first from the outer
12.481 leaves only about 1.18 ms for queries if all other costs stay
the same and the target is merely a **mean**. This illustrative
difference of medians does not bound future implementations.

## Reproduce

From the [recovered R4B/R5L inputs](../../reports/gate1-columns/recover_join.sh)
and a fresh output directory. Commands below build both and run all
checks. For the recorded run, the same two check executables were
invoked manually with verify 1 2 4 8 in work,map order followed by
`record` to validate those files and register signatures instead of
running `check`. Timing order was map,work,work,map; each process
used 1/8/4/2/2/4/8/1.

~~~sh
set -eu
d=build/r7d2; f=reports/gate1-columns
for m in work map; do python3 "$f/handoff.py" "$d/$m" "$m"; done
python3 "$f/handoff_matrix.py" check "$d"
python3 "$f/handoff_matrix.py" measure "$d"
python3 "$f/handoff_matrix.py" summary "$d" > "$d/handoff.json"
~~~
