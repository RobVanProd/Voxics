# Cycle 5 Attempt 1: exact sleep blocker

## Finding

The six-cube column fails to sleep because its lower bodies repeatedly exceed
the unchanged **0.05 rad/s angular position-correction path-rate limit**. The
support island never accumulates the required 0.4 seconds of complete quiet.
This is not a false broadphase wake and it is not an unexplained zero timer.
All six bodies remain connected in one supported island.

The precise corrective work is `sum(length(each positional rotation)) / dt`.
It measures the whole correction path, including rotations that may cancel
later. It differs from physical angular velocity and from net orientation
change over a tick. The observation does not relax this criterion or declare
the work harmless.

## Observation fidelity

This is a read-only diagnosis of frozen engine
`530bad5fd1c7a5635b86a953eef522477921d9f2`. An isolated export under
`build/cycle5-attempt1-sleep-observer` adds logging immediately after the existing
sleep predicate is evaluated. It logs existing scalar values and reads the
union-find parent chain without path compression. It changes no configuration,
geometry, constraint, response, iteration, ordering or production source file.

The instrumented run completes the same 360 ticks and the same full replay:

- All **360 canonical state hashes** match the original Attempt 1 run.
- All **2,160 body rows are byte identical** to the original run.
- All **2,160 sleep-predicate records** repeat exactly during reset/replay.
- The physical outcome remains SAT 8.424212723130653 mm, floor intrusion
  3.8713844258039224 mm, 30,405/31,820 warm hits, and 0/6 sleeping at six seconds.

Body CSV SHA-256:
`47fcb29e2583ac4653c12b1d812cd831a0439384eaaac3b1d6ff2c1ce099c7fd`.

Logging runs inside the engine's measured step. Its timing values are
instrumented and **must not replace the original Attempt 1 timing evidence**.

## Concrete final-tick trace

At tick 360 all six bodies pass the physical linear and angular speed limits.
All also have valid discovery envelopes, valid support, linear correction path
rates below 0.05 m/s and residuals below 3 mm. The lower three fail only the
angular correction path test:

| Body | Physical angular speed, rad/s | Angular correction path rate, rad/s | Final anchor residual, mm | Complete quiet? |
|---|---:|---:|---:|---|
| 1 | 0.003528624 | **0.081848332** | 1.687325 | No |
| 2 | 0.004601597 | **0.066699738** | 1.687325 | No |
| 3 | 0.007760996 | **0.055343287** | 1.668698 | No |
| 4 | 0.008528926 | 0.042005774 | 1.626124 | Yes |
| 5 | 0.008781948 | 0.026150265 | 1.583582 | Yes |
| 6 | 0.008744438 | 0.008889950 | 1.538082 | Yes |

Bodies 5 and 6 finish with quiet timers of 1.0 and 0.816667 seconds, but bodies
1–3 reset to zero. The island uses its least quiet member, so neither top body
sleeps independently of its moving support chain.

This also explains failure at the requested early deadline. At tick 149,
physical angular speeds are only 0.003567–0.009128 rad/s, but angular correction
path rates for bodies 1–4 are respectively **0.107924, 0.090496, 0.082567 and
0.068202 rad/s**. Those four bodies fail complete quiet despite the small
1.54–1.76 mm residuals and valid support/envelopes.

## Frequency and hysteresis

Over the final 100 ticks:

| Body | Physically quiet ticks | Ticks failing angular correction limit | Ticks where that is the sole blocker |
|---|---:|---:|---:|
| 1 | 100/100 | 91 | 91 |
| 2 | 100/100 | 90 | 90 |
| 3 | 98/100 | 82 | 80 |
| 4 | 94/100 | 56 | 52 |
| 5 | 80/100 | 12 | 6 |
| 6 | 67/100 | 0 | 0 |

The complete column remains physically quiet for **49 consecutive ticks,
312–360**. Its longest interval when every body passes *all* quiet predicates
is only **three ticks, 274–276**, or 0.05 seconds. The required 0.4-second quiet
interval therefore never occurs.

After tick 60, the envelope and support predicates never fail. Final-anchor
and last-discovery penetration each fail in only four body samples. Physical
speed excursions in the upper bodies remain real earlier in the run, but they
do not explain the persistent lower-body timer resets in the final 100 ticks.

## Relation to cache coherence

There are 39 final-100-tick frames with **every generated solver row warm**.
Body 1 still fails the angular correction predicate on **37** of those frames.
Tick 360 is one example: 96/96 solver rows are warm while the lower three
correction path rates exceed the limit.

Same-tick cache misses are thus not necessary for this remaining blocker.
This does not rule out effects carried over from earlier misses, nor prove
that the position solver alone causes every oscillation. It does show that
raising the aggregate cache-hit rate cannot, by itself, certify settling.

The next useful causal trace is one fully warm late tick: identify which
opposing support rows produce the angular correction path and whether their
rotations cancel in net pose while repeatedly reopening neighboring rows.
That would distinguish ongoing sequential positional rocking from a preceding
contact-correspondence disturbance. It is a proposed diagnosis, not an executed
solver change or permission to weaken the sleep predicate.

## Evidence and reproduction

- `cycle5-attempt1-sleep-instrument.py` inserts observation into an exact export.
- `cycle5-attempt1-sleep-instrument.manifest.json` records the complete insertion
  and before/after world-source hashes.
- `cycle5-attempt1-sleep-observation.manifest.json` records all exported source
  hashes, the executable hash, exact command, flags, exit status and output hashes.
- `cycle5-attempt1-sleep-equivalence.json` certifies matching state hashes and
  byte-identical body evidence.
- `cycle5-attempt1-sleep-predicates.csv` records all predicate terms for both runs.
- `cycle5-attempt1-sleep-analyze.py` recomputes the predicate and produces
  `cycle5-attempt1-sleep-summary.json`, including blocker counts, every timer
  reset, longest quiet runs and selected exact ticks.

Recreate the export in an empty destination using the frozen commit, run the
instrument script before the trace exists, and compile these unchanged sources
with the observation-only world file:

```sh
g++ -Iinclude -Itests -O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -ffp-contract=off reports/cycle5-column-check.cpp src/brickmap.cpp src/collision.cpp src/manifold.cpp src/plane.cpp src/world.cpp -o cycle5_sleep_observer
```

Run it with a new output prefix. The original evidence is immutable; choose
new trace/output paths when repeating the experiment. The observer's nonzero
exit code records the existing sleep-prerequisite failure.
