# Native collision preparation with independent jobs

This is an opt-in optimization for the abstract, disjoint-source toy support
batch. It does not change the load decision or the stock physics step. The
[frozen contract](parallel-field-prep-protocol.md) set the threshold and cases
before implementation. The preceding serial API and collision builder
defaults are unchanged.

## Ownership and native parity

The caller validates all requests, inspects the shared pre-step state, and
prepares independently owned retained and child maps in source and island
order. The optional scheduler gives each map and immutable field output its
own slot (at most six slots per source, eight sources). Workers do not touch
the World or enter the executor again. Background workers build under the
caller's floating-point environment and restore their own after the job.
After all work drains, the caller applies the existing native retained/child
handoff in order, then advances the staged World **once**. Invalid input,
unsupported separation, field or physics failure cannot publish that stage.
The one-worker path requires no dispatch. An unchanged boundary builds no
fields.

Raw signed SDF values, occupancy tables and projection/certification data
matched for the small and larger jagged/holed layouts, with zero, one and
two releases. The expanded native regression additionally compares against
explicit sequential stock cuts, checks canonical IDs and step count, and
tests the full 240-tick rollback/reverse input and 1/4-worker traces. An isolated
failure injection forced slots 1 and 3 to throw in a four-worker run, saw
all four slots drain, verified the lower-slot error, preserved the caller's
hash, tick and shape identities, then replayed to the same output on the same
executor. No injection or telemetry is compiled into the engine.

## Measured native job

Both modes use the prior exact halo and tree-bound reuse policy, four total
native workers, and the same four-CPU affinity. Reset/authored setup is
outside the clock. 12 alternated timing pairs per row after warmup; units
below are milliseconds. The 12-sample nearest-rank P95 is the maximum
observed, not a reliable tail bound.

| Case | New fields | Serial to parallel median | Serial to parallel sample P95 |
| --- | ---: | ---: | ---: |
| Small, no release | 0 | 0.024 to 0.018 | 0.032 to 0.034 |
| Small, one release | 2 | 12.24 to 6.81 | 13.40 to 7.70 |
| Small, two releases | 4 | 25.33 to 8.07 | 27.09 to 10.67 |
| Larger, no release | 0 | 1.56 to 1.52 | 2.11 to 2.27 |
| Larger, one release | 2 | 78.25 to 51.52 | 83.80 to 60.99 |
| Larger, two releases | 4 | 152.78 to 61.37 | 205.13 to 79.53 |

Median paired reductions for the two-release cases were 69.0% and 59.5%,
clearing the predeclared 15% hurdle in both. Neither no-release row establishes
a speedup, and those sampled tails rose slightly. The same-preparation
shadow comparison switched only dispatching four workers versus one caller
on the same four-worker native World. It still measured 63.7% and 59.9%
median paired reductions on double release, isolating the scheduler's benefit
from removing redundant staged copies. Each timed pair, the shadow and the
pre-code run are checked against the same input, output and shape-work counts.

For the larger double release, four new fields contain 1,312 bricks and
3,517,176 bytes of retained shape data. This is not peak process memory.
Concurrent spatial trees/caches can raise transient memory; no production
budget, scaling beyond these bounded inputs, FPS, or strict Gate 1 pass is
claimed. The largest individual field build now sets a measured critical path:
there are only two independent jobs for one release, and the larger one-release
median is still 51.52 ms. Further speedups need less work on that slow field
(or a separately reviewed exact intra-field schedule), not just more jobs
at this level.

## Reproduce

    bash scripts/run_research_correctness.sh
    bash reports/parallel-field-prep/run.sh /tmp/voxics-field-jobs 2,3,4,5 12

Use four allowed CPU IDs or omit the second argument to choose the first
four. Full per-run results vary; the audit checks exact results before
reporting the timing condition. The runner's compiled shadow exists only in
its output directory. See the [measured summary](../reports/parallel-field-prep/summary.csv)
for the stored measurements. This is not a default test or a hosted timing
qualification.
