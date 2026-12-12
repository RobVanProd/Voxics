# R5D: can velocity work really run independently?

**Yes on these retained constraints, not by cutting arbitrary graph
links.** Ticks 36–65 typically have 36 independent sets, even when each
column simultaneously bears the same floor load. Their largest set
has 51 rows, out of about 860 rows per substep on average. A single
shared *dynamic* support must stay in a single set with all of its
dependents. The shared floor is fixed; applying an impulse never writes
its velocities. An unsplittable component is always allowed.

[Recorded results](../../reports/prp02/r5d-row-reference.json)
from the [R4B live trajectory](prp02-r4b.md). The 1,440 substeps include
484 nonempty solves and 231,400 retained constraints, 188,047 between
dynamic bodies. The largest set across all steps has 51 rows. Joining
only dynamic–dynamic links gives no single-set active substep on this
fixture. The sum of `max(largest, ceil(rows/8))` over all substeps is
13.27% of the row count. This is a **lower** bound on elapsed work
fraction with equally expensive rows, not an achieved speedup or a
guarantee on other buildings. It ignores dispatch, imbalance, locality,
memory, seed solves, and the rest of the step.

## Inputs and falsification

Instrument a source-hash-checked copy of the R4B velocity boundaries,
not the calculations. Capture pre-seed velocities, body mass, local
inertia, pose, world inverse inertia, IDs and row keys, current contact
witnesses and warm data. Include prior key/normal coefficients, which
are the only previous cache inputs read by the turnover detector.
Capture post-seed reactions/disk flags and semantic counters, then
post-sweep linear/angular velocities and reactions. On a rowless step
only the empty header and counters are needed. No positions advance in
the detached harness. The first capture matched all 360 reference state
hashes, SAT scores, and the original observer trace byte for byte.

The detached reference uses the literal velocity loop extracted from
the pinned source, not a rewritten approximation. Every seed and solved
reaction, disk flag, velocity word, and semantic seed count agreed with
the recording with one and eight workers. The graph is measured
separately **after** those outputs are checked. Flipping one bit of the
expected impulse, angular velocity, or seed disk flag must fail the
corresponding check. This validates a cost laboratory, **not** a faster
engine or changed solver.

## Reproduce

After [the R4B matrix](prp02-r4b.md#reproduction) and Make build,
using fresh directories:

```sh
set -eu
f=reports/gate1-columns; d=build/r5d
python3 "$f/row_capture.py" capture "$d/export"
python3 "$f/row_capture.py" replay "$d/ref"
for n in 1 8; do
    "$d/ref/run" "$d/export/velocity.bin" "$n" > "$d/ref/verify$n.out"
done
python3 "$f/row_report.py" "$d" build/prp02-r4b > "$d/receipt.json"
```

The passive data file (~124 MiB) is regenerated locally. The
graph/seed receipt ignores clocks in these validation runs.
