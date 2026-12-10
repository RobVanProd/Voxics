# Cycle 5 Attempt 2: exact sleep-decision trace

## Finding

The frozen Attempt 2 misses the before-2.5-second sleep target because of
**physical linear/angular motion in the upper cubes**, chiefly Body 6. The
Attempt 1 correction-path blocker is absent throughout ticks 60–194. In that
window, every body passes both correction-rate limits, both penetration
limits, support and discovery-envelope checks. All six belong to the same
supported island, so the upper bodies' repeated timer resets keep the full
column awake.

This result comes from observation-only logging of engine
`7726c0f39c82afab04daab132de6cce87c437824`, not a physical variant. The original
candidate still completes 360 ticks and first sleeps at tick 194, or
3.233333333 s. Its maximum SAT overlap, floor intrusion and all-row warm rate
remain 13.488735 mm, 5.265015 mm and 92.528953% respectively.

## Replay certification

The isolated export adds logging immediately after the existing quiet predicate
and before its timer update. It reads the union-find parent chain without path
compression. No response, contact selection, configuration, timer or velocity
calculation changes.

| Comparison against the original Attempt 2 run | Result |
|---|---:|
| Canonical state hashes | 360/360 exact |
| Body CSV rows | 2,160/2,160 byte-identical |
| Non-timing tick CSV fields | All exact |
| Non-timing summary JSON fields | All exact |
| First-pass versus reset/replay predicate rows | 2,160/2,160 exact |
| Production source changes during observation | None |

The body CSV SHA256 is
`6356be4dabb031efca48e6be8787917a0f522e8b1f282b2d035dabe91d44e53c`.
Logging runs inside `World::step`; **its timings are not performance evidence**.
The original measured candidate remains the timing source.

## Why no sufficient quiet interval occurs before tick 150

The exact whole-island quiet intervals are:

| Interval | Consecutive quiet ticks | Duration | Next interruption |
|---|---:|---:|---|
| 42–49 | 8 | 0.133333 s | Tick 50 |
| 57–58 | 2 | 0.033333 s | Tick 59 |
| 62–75 | **14** | **0.233333 s** | Body 6 angular speed at 76 |
| 89–94 | 6 | 0.100000 s | Body 6 linear speed at 95 |
| 98–100 | 3 | 0.050000 s | Body 6 linear speed at 101 |
| 105–111 | 7 | 0.116667 s | Body 6 linear speed at 112 |
| 115–119 | 5 | 0.083333 s | Body 6 linear speed at 120 |
| 125–136 | 12 | 0.200000 s | Body 6 linear speed at 137 |
| 147–157 | 11 | 0.183333 s | Body 6 linear speed at 158 |
| **170–194** | **25** | **0.416667 s** | No interruption; the island sleeps |

The longest whole-island quiet interval before the required tick 150 is only
14 ticks. At tick 149, Bodies 5 and 6 each have 0.05 s on their timer after
their tick-146 interruption. Body 1 already has 1.833333333 s, but sleeping it
alone would violate the existing island rule.

The late limit is Body 6's tick-169 linear speed of
0.05114955828030206 m/s, above the unchanged 0.05 m/s limit. Its angular speed
is 0.03738063756407689 rad/s and its applied correction angular rate is
0.03077715807059731 rad/s; those predicates pass. Body 5's last failure is
tick 168, with angular speed 0.057774254255645925 rad/s. The final continuous
whole-island quiet interval therefore starts at tick 170.

## Limiting conditions by body

The table covers the 135 ticks from 60 through 194 inclusive. Linear and angular
failure counts can overlap on the same tick.

| Body | Linear-speed failures | Angular-speed failures | Nonphysical-predicate failures | Last failed quiet decision | Maximum applied correction angular rate |
|---|---:|---:|---:|---:|---:|
| 1 | 0 | 0 | 0 | 39 | 0.031499131 rad/s |
| 2 | 0 | 1 | 0 | 141 | 0.031831824 rad/s |
| 3 | 0 | 2 | 0 | 141 | 0.026870053 rad/s |
| 4 | 4 | 9 | 0 | 163 | 0.039399288 rad/s |
| 5 | 18 | 19 | 0 | 168 | 0.049548945 rad/s |
| 6 | 48 | 23 | 0 | 169 | 0.046947943 rad/s |

“Nonphysical predicates” here means correction linear/angular path rate, final
fixed-anchor penetration, last-discovery penetration, discovery envelope and
supported-island membership. Their zero counts are independently reconstructed
from the logged scalar values and checked against the engine's actual `quiet`
boolean.

The virtual path remains visible: for example, Body 1's largest virtual
correction angular rate in this interval is 0.739381056 rad/s, while its largest
actually applied rate is 0.031499131 rad/s. The new solver genuinely avoids the
separate opposing real rotations; the unchanged sleep predicate uses the
actual applied path.

## Small traces for the remaining cause

These two resets occur despite 96/96 whole-tick warm matches:

| Tick | Body 6 physical linear velocity, m/s | Speed | Angular speed | Timer discarded |
|---|---|---:|---:|---:|
| 95 | `(0.0228426322, 0.0001890504, 0.0448130804)` | 0.050299441 m/s | 0.018383836 rad/s | 0.100000 s |
| 112 | `(0.0543520624, 0.0010153688, 0.0012460949)` | 0.054375826 m/s | 0.026067093 rad/s | 0.116667 s |

Both excursions are predominantly horizontal. Same-tick cache misses are not
necessary for these particular failures. This does not rule out consequences
of earlier cache or manifold changes, nor does the predicate trace alone
identify which velocity-solver row generated the motion.

The deadline-relevant tick-137 reset discards 0.2 s of quiet time. Body 6's
velocity is `(-0.0476496418, -0.0061261914, 0.0493037763)` m/s, with total speed
0.06883953038323032 m/s. Whole-tick warm matching is 92/96. Pair 5/6 and the
upward transmission through the other stack contacts are the next diagnostic
location; another agent owns the frozen velocity-row trace.

## One-tick timer detail

The existing floating-point timer accumulates `1/60` seconds. After 24 increments
it equals `0.39999999999999997`, which remains below the unchanged 0.4 s test.
After the 25th it equals `0.41666666666666663`. Body 6 has those exact values at
ticks 193 and 194. This explains the final one-tick difference between a nominal
24-tick interval and the observed sleep transition. It does not explain the
failure to sleep before tick 150, and no timer change was made or proposed by
this audit.

## Evidence and reproduction

- [Predicate CSV](cycle5-attempt2-sleep-predicates.csv): both forward and replay
  passes, 4,320 total rows.
- [Analysis JSON](cycle5-attempt2-sleep-summary.json): all windows, timer resets,
  selected scalar values, and every blocker at ticks 60–194.
- [Equivalence certificate](cycle5-attempt2-sleep-equivalence.json).
- [Instrumentation manifest](cycle5-attempt2-sleep-instrument.manifest.json):
  original/instrumented source hashes and exact inserted logging.
- [Build/run manifest](cycle5-attempt2-sleep-observation.manifest.json): exact
  source/binary/output hashes, build flags and commands.
- [Preparation script](cycle5-attempt2-sleep-instrument.py) and
  [analysis script](cycle5-attempt2-sleep-analyze.py).

The preparation script refuses to overwrite its export or evidence. A fresh
reproduction must use new isolated output names or a separate checkout with
the recorded frozen commit available. Only this frozen replay was executed;
no candidate variations and no 216-body run belong to this audit.
