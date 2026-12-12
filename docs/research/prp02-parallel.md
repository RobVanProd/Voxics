# R5V: testing the value/derivative packet under load

[Detailed paired receipt](../../reports/prp02/r5v-parallel.json)

Use unchanged [dispatch instrumentation](prp02-dispatch.md)
and the [R5U builds](prp02-eager.md). Two complete process
sequences in opposite order. Within each process, 1/8/4/2/2/4/8/1
workers. Each pass checks 485 batches, 63,861 pair calls,
245,488 reduced contacts and their physical counters. No raw
copies or continuation of the simulation. Each time below is
a process wall time or ratio across matched passes, not a
per-query arithmetic estimate. At eight workers require ≥5%
median improvement and at least three of four wins **both**
over the crowded window (ticks 36–65) and all 360 ticks.

```bash
set -eu
f=reports/gate1-columns; d=build/r5v
python3 "$f/dispatch_replay.py" build "$d" build/r5u/base build/r5u/witness
python3 "$f/dispatch_replay.py" measure "$d" base witness
python3 "$f/dispatch_replay.py" summary "$d" base witness >"$d/results.json"
```

## Results

Milliseconds per tick of detached discovery. Crowded numbers
are means over ticks 36–65, all others use 360 ticks. Report
the median of four equivalent statistics except for the single
largest observation and its tick. The median of each trace is
zero since more than half the ticks have no queries.

| Mode | 1w crowded | 8w crowded | 8w all mean | P95 | P99 | Max | Largest @ tick |
|:--|--:|--:|--:|--:|--:|--:|--:|
| Generic R5L | 55.332 | 7.625 | 1.604 | 7.870 | 9.710 | 15.955 | 20.057 @ 54 |
| R5T witness | 52.380 | 8.019 | 1.635 | 8.053 | 8.907 | 9.693 | 18.889 @ 74 |

The witness version won only **1/4** paired 8-worker means on
each window. Median paired ratios vs generic were 1.035857 crowded
and 1.041986 overall. Per-pass totals matched at 56,030,176 field
probes, including 2,807,996 projections, and 4,015,567 tile tests.
The packet's lower maximum is not sufficient evidence to select
it on a shared host. Keep the generic path. Even a hypothetical
perfect division of the 52.38 ms serial crowded work by eight
would be 6.55 ms, above the 4.5 ms whole-tick gate before
response and other phases. That division assumes unchanged core
rates and is not a hardware bound.
