# One authored edit, two native support changes

The existing opt-in scalar support graph was exercised in a new abstract
game puzzle, over successive fixed-step boundaries. No graph, split,
contact, timing, replay profile, or production rules were changed.
The [math and acceptance protocol](gate2-support-cascade-protocol.md)
was frozen before the test was written.

| World boundary | Natively observed active path loads | Native action or state |
|---|---|---|
| Before 24 | A=6, B=6, C=6; D=4 | Both tokens connected. |
| 24, after the sole authored A edit | B=9, C=9; D=4 | B capacity 8 is exceeded and B alone opens. C capacity 12 is not exceeded. Source falls from 58 to 57 cells, with no new body. |
| 25, rebuilt graph | C=18; D=4 | C alone opens, releasing the intact 18-cell token. World tick 26 contains 38 static and 18 dynamic cells. |
| 26 onward | D=4 | The separate four-cell token stays attached to the root through D. Detached cells do not participate in its graph. |

No harness call separately removes B or C. The second failure is not
an already queued overload: C is below capacity at the first automatic
change. Reading the native topology again on the next boundary moves
its load from 9 to 18. The strengthened matched control (only B
capacity changed to 10) makes the same A edit but holds at 9+9 with
58 source cells. The no-edit control holds at 6+6+6 with 59 source cells.
Both have no dynamic chunk. Their pre-edit state hashes all match the
cascade, and the spare connection never changes its load of 4.

The native detached token matches the independent gravity expression
for six steps, sleeps at tick 146 and retains its exact settled pose
through the final 60 ticks. Peak measured floor intrusion by transformed
voxel corners is **0.0173 mm**. Each scenario's **240 consecutive**
steps match exactly after native rollback and at 1 and 4 total workers
(including graph, action and state receipts).

Run the reproduction in the opt-in research test configuration:

```sh
bash scripts/run_research_correctness.sh
build/research-correctness/test_gate2_support_cascade loads.csv poses.csv masks.csv
```

The CSVs contain native graph loads and decisions, actual body poses and
sleep, and packed voxel masks at initial state, manual edit, native B
change and native C split. The load row carries the **pre-auto** graph
and the **post-step** world tick/state, so source boundary 25 produces
world tick 26. With no paths specified, the test writes only a summary.
The executable is not built by default and is not a new legacy or toy
replay-file format.

This verifies recomputation across two solver-owned topology changes in
the existing bounded toy solver. It does not establish generalized
structural mechanics, real material or impact behavior, frame budget,
rendering, or full Gate 2 qualification.
