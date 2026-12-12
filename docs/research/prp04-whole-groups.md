# PRP-04 Work W0: the crowded cost is not empty groups

[Contract](prp04-work.md) · [Per-tick observations](../../reports/prp04/work/profile.csv) · [Receipts](../../reports/prp04/work/profile.json) · [Computed screens](../../reports/prp04/work/group-screen.json)

**Reject whole-group filtering as the main path on this workload.** Of 22,173 dynamic field pairs on ticks 36–65, 667 emitted no raw contact. Only 35,800 of 19,569,918 queries were in those pairs. Their median share of measured pair elapsed time was 0.230%. Even a free oracle that knew the output of every existing pair, direction and packet could not save 1% of the measured crowded time by dropping just the empty ones. That conclusion is about the fixed grouping on this tape. No group was actually skipped. It is **not** a rule that a currently empty manifold or a previously empty pair can be dropped.

## How high is the ceiling?

Run the unmodified A2 discovery math, both directions and all reductions on the [pinned R5 tape](prp02-cost.md#reproduce). In a temporary diagnostic copy, record the elapsed span of each dynamic pair, direction (one shape sampling the other), and packet (up to eight stored samples or 64 patch searches). After the span completes, flag whether it emitted anything in the **raw** candidate vector. An even smaller subset, “inert,” also had no speculative/penetrating normal rejection, recovery, invalid query or projection failure. It is only a cost label: it does not prove absence of work counters, physical separation, or that a predictor could find it for free.

Each entry below is the median of four per-process percentages of **total serial dynamic pair elapsed time in that window**. The final column adds nested spans before taking the median, deliberately overcounting them as a loose screening bound. It does not include hypothetical changes to the costs of neighboring nonempty groups, queueing or code layout. The measurements include instrumentation.

| Window | Empty pairs | Empty directions | Empty packets | Sum, empty | Sum, inert |
|---|---:|---:|---:|---:|---:|
| Tick 34 | 1.294% | 1.520% | 1.486% | 4.299% | 2.529% |
| 36–65 | 0.230% | 0.228% | 0.194% | 0.650% | 0.528% |
| Full 360 | 0.392% | 0.392% | 0.282% | 1.066% | 0.866% |

The four crowded sums were 0.635%, 0.665%, 0.716%, 0.627%. Only 130 of 43,118 patch packets were empty, versus 5,164 of 233,858 sample packets. Even among 667 empty pairs, five had a nonzero rejection or other diagnostic event. Substituting a physical overlap test for the scalar response is unsafe: the existing positive output uses a linearized field distance and the input margin, not an exact occupied-cell distance.

## What would a staged receiver have to replace?

| Fraction of elapsed time | 34 | 36–65 | Full |
|---|---:|---:|---:|
| Surface sample loop | 31.38% | 33.10% | 32.91% |
| Patch loop | 45.10% | 40.13% | 39.39% |
| Manifold reduction | 22.03% | 25.52% | 26.13% |
| Other | 1.57% | 1.35% | 1.41% |
| Of the above: patch solve packets only | 21.54% | 18.95% | 18.78% |
| Of the above: both packet types, including final dispatch | 62.27% | 60.14% | 59.64% |

Crowded serial sums (ms): 1,423.216, 1,248.527, 1,396.036, 1,280.249. Surface packets emit 1,328,323 rows out of 1,718,834 inputs. Patch packets emit 1,301,231 out of 1,612,331. There are 2,629,554 raw rows **before** same-geometry elimination. Making the patch search free cannot plausibly close the gap. Replacing both packet types but retaining scan, launch, merge and reduction would have to save almost their entire cost just to approach the [prior approximate 53% high-end field CPU screen](prp03-atlas-path.md). Elapsed shares here are not CPU shares from that earlier model and must not be multiplied into a live clock prediction.

## Provenance

2026-12-12, 14:39:22–14:40:05 UTC. Four fresh single-thread, isolated replay processes on the same cloud CPU (affinity 0–8), one continuous exclusive cooperative lock, 42.77 s child user + system including preparation and checks. Child RSS high-water mark 189,008 KiB including detached tape and fixture; not engine storage. No new per-shape storage. A separate raw process verified 6,157,251 exact dynamic witnesses, 245,488 ordered reduced rows across dynamic and plane calls, all per-call semantic counters and the A2 probe counts per tick. The four diagnostics again checked reduced rows, semantics and counts without copying raw contacts into a verification vector. No World steps, change to physics or live attempts. No routine human intervention.

In the CSV, spans are integer ns. Nested categories are not additive. Both `patch_solve` and `patch_finish` are classified by the **whole packet** output; the former also carries whole-packet counters. `reduce` counts raw inputs, not reduced outputs. Auxiliary `negative` counts only direct negative emissions inside a span; the `positive` remainder includes aliases and is **not** a sign test. Neither field participates in classifying empty groups. RSS is the cumulative child high-water mark; in the separate raw build process this includes the compiler.

~~~sh
p=reports/prp04/work
python3 "$p/group_screen.py" | cmp - "$p/group-screen.json"  # offline
make -j3 research-atlas
d=build/work-profile
python3 "$p/observe.py" "$d" "$HIST/r5/export" --build
python3 "$p/observe.py" "$d" "$HIST/r5/export" --run
python3 "$p/group_screen.py" "$d"
~~~
