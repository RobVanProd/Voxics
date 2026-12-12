# R7H: what would it take to fit the strict clock?

For the [combined detached work](prp02-handoff.md), making discovery
queries four times faster would still leave **117 of 120 crowded
observations** at or above 4.5 ms. Even four times faster on *both*
the query and velocity-solve windows leaves **48 of 120**. This is
a cost sensitivity model, not a prediction that such speedups exist.
The four measurements are repeated timings of the same 30 ticks.

[Arithmetic and controls](../../reports/gate1-columns/headroom.py) ·
[All four passes](../../reports/prp02/r7h-headroom.json)

## Check the premise first

Using each Work pass's actual **whole** and measured **phase** clocks,
predict the same pass with double the workers by halving just the
query staging and solve phases. Compare 1→2, 2→4 and 4→8, pairing
runs from the same process half by worker count. Observed crowded
means differ from predictions by −8.64% to +40.42% relative to
prediction. At 4→8 alone, the range is −2.37% to +21.94%.
So **don't** turn the arithmetic below into a worker-count promise.
Dispatch, shared costs, cache behavior and machine noise may all vary.

## Eight-worker sensitivity

For a tick with measured total T and a chosen subset costing Q,
postulate a new cost T−Q+Q/a. Keep the unmeasured gaps charged
at original cost. In integer nanoseconds, with R=T−Q, crossing
strictly under B=4,500,000 requires (B−R)×a>Q. There is no finite
positive a when R≥B. Apply the same arithmetic to sums for the
mean. Reject any negative phase, budget equality, row reordering,
worker-tag change, or discrepancies with R7D's original means.
The deliberate worker-tag and negative-clock controls are caught
in both input files; equality is checked separately.

| Clock group scaled | Crowded mean scale must exceed¹ | Crowded mean at 4× (ms) | Misses at 4×, out of 360 per pass | Misses with group free, out of 360 |
|:--|--:|--:|--:|--:|
| Query staging | 7.47–8.43 | 5.57–5.75 | 45 / 49 / 47 / 45 | 4 / 2 / 5 / 5 |
| Query staging + seed/velocity solve | 3.95–4.14 | 4.47–4.59 | 9 / 25 / 18 / 15 | 0 / 0 / 1 / 0 |
| Everything | 2.64–2.87 | 2.97–3.23 | 1 / 0 / 0 / 3 | 0 / 0 / 0 / 0 |

¹ Range of four exact ratios rounded for display. Crowded = ticks
36–65. No clock from one pass is combined with a different pass
to estimate a new tick. Even deleting the entire query interval for
free leaves failed ticks in every pass. By contrast the all-tick
*mean* already fits: most ticks have no active bodies.

Only the frozen original R7D **detached** work is modeled. Additional
World overheads are absent. Nor is this a hardware-independent lower
bound: the candidate can change scheduling, allocation, memory traffic,
or the shape of the work. Prioritize paired end-to-end measurement and
failure-path fidelity rather than stacking more unsupported local gains.

## Reanalysis

After [R7D](prp02-handoff.md#reproduce), provide the two Work timing
files and corresponding JSON from the same run. The recorded check
uses the original clocks and pinned hashes. With fresh inputs, supply
the newly measured receipt; wall-clock answers naturally differ.

~~~sh
python3 reports/gate1-columns/headroom.py build/r7d2
python3 reports/gate1-columns/headroom.py build/r7d2 --reference build/r7d2/handoff.json
~~~
