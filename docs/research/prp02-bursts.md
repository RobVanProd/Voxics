# After the speedup, is this still a sustained cost?

**Yes at 4.5 ms per step.** Even taking the fastest measured call for
*each individual tick* across the four [eight-worker R9 passes](prp02-r9.md)
would leave 86 misses. The 30-tick crowded interval would average
12.068 ms. Blaming only the single worst scheduling pause misses the
remaining work. This is an optimistic combination of the measurements,
not a hard lower bound on a different machine or future implementation.

[Calculator](../../reports/gate1-columns/fixed_bursts.py) ·
[Inputs](../../reports/prp02/r9-primary.csv) ·
[Receipt](../../reports/prp02/r9-bursts.json)

## Post-hoc check

Use the fixed **caller** times including the return and excluding reset,
hash and independent observation. At each tick, let new work arrive
and provide exactly one allowance B of service. Divisible work can carry
over; unused time cannot be banked before the work arrives. The unfinished
amount is `D[t] = max(0, D[t−1] + cost[t] − B)`. Start with zero.
As an arithmetic check enumerate every possible contiguous interval
ending at every tick and take the largest positive excess. This must
agree with the recurrence. Equality misses the strict gate but creates
no new excess. Costs use integer thirds of a nanosecond to represent
1/60 s exactly as well.

| Run | ≥4.5 ms calls | Peak unfinished work with 4.5 ms each (ms) | Peak interval | First clear after peak | ≥1/60 s calls | Worst eight-call mean (ms) |
|---|---:|---:|---:|---:|---:|---:|
| 0 | 89 | 653.50 | 28–115 | 292 | 6 | 17.96 |
| 1 | 89 | 618.06 | 24–113 | 287 | 11 | 18.87 |
| 2 | 97 | 655.24 | 25–117 | 302 | 10 | 22.18 |
| 3 | 88 | 599.77 | 27–114 | 279 | 2 | 17.39 |
| Per-tick best | 86 | 445.71 | 28–113 | 236 | 0 | 12.57 |

The artificial last row can switch runs at every tick. Every interval's
sum there is no larger than its counterpart in *any* one real run.
It still accumulates 445.71 ms of **work** under the allowance. This is
not 445.71 ms of observed display latency. No new renderer, queue, dropped
time or actual frame pacing was simulated. In every row the quiet tail
eventually clears the excess; a whole-run mean can hide it.

Even using a hypothetical 1/60 s *exclusively* for physics (not the
gate), all four actual passes had an eight-call window averaging above
that. The per-tick best did not: the result is sensitive to run-to-run
variation at this looser allowance. Nothing here establishes a 60 fps
game or the source of that variance.

Reproduce without rebuilding:

~~~sh
python3 reports/gate1-columns/fixed_bursts.py
~~~
