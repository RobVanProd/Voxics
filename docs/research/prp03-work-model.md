# P0c — remove work without changing the chosen contacts

[Previous attribution](prp03-critical-path.md) · [Velocity counts](../../reports/prp03/performance/p0-impact.csv) · [Collision counts](../../reports/prp03/performance/p0-reuse.csv) · [Window totals](../../reports/prp03/performance/p0-reuse.json)

**Decision before altering World:** test a graph-bounded response frontier offline first, and challenge the cost of a temporal collision certificate separately. No timer, threshold, solver, or physics change in this diagnostic. Counts are opportunities, **not** measured speedups.

## Velocity: where the 144 linearizations go

Replay all 1,440 ordered velocity inputs and take every turnover job selected by the deployment predicates, not just those that are fast. The five accepted seeds reproduced the archived impulse words. Every one-bit impulse corruption in the check was caught. The two at 34 have a 60-axis system each. A projected row touches the three inputs of its own point; those rows of the influence matrix can couple only through a shared endpoint of finite mass. A static floor transmits no impulse between unrelated bodies. All 144 matrices differ from their predecessors: whole-factor memoization is not the opportunity.

| Actual dense work at 34 | R9 | Count after censoring proven or observed zeros |
|:--|--:|--:|
| Matrix-vector terms (component support intervals) | 619,200 | 321,984 |
| Pivot candidates below diagonal (symbolic envelope) | 254,880 | 130,464 |
| Trailing scalar updates (last nonzero per input row, tracking fill) | 2,880,339 | 1,190,483 |
| Back-substitution terms (same) | 254,880 | 102,699 |
| Jacobian entries (materialize only if a solve is required) | 619,200 | 518,400 |

The trailing/back counts are **optimistic**: they know each actual initial row's last nonzero for free. Count the changed right edge of a row after each pivot swap and take the maximum when adding the pivot row. Check the skipped suffix for exact positive zeros. Bound candidate pivot rows by the cumulative greatest row index that can touch any column up to that pivot. No row from beyond that bound can be moved in or changed by an earlier pivot. Keep original strict-greater tie-breaking, diagonal guard, order, attempts and arithmetic. Of 10,320 projected axis rows, 2,916 arise from zero projections and 5,706 from disk-interior projections. These have much simpler derivatives than sliding contacts. The hardest part is whether avoiding structural zeros actually saves time after bookkeeping. The two measured preparatory jobs together used 3.396 ms in the diagnostic; a 40% reduction of those two alone would correspond to about 1.36 ms there, not 40% of a tick.

## Collision: invalidation is mandatory

The pair tape contains 52,337 dynamic queries and 6,157,251 dynamic raw witnesses. Replay them on **R9**, including both feature families, both directions, original history, projection, order and reduction. Compare every raw and reduced word and semantic counters, and reconcile with P0 probes. At 36–65 there were **zero** equal prior absolute pose pairs, **zero** equal prior directed transforms and **zero** bitwise equal corresponding patch start coordinates. A cache keyed on an unchanged transform will not solve this window. Exact repeats appear later in the run (3,021 dynamic pose pairs overall).

Instead, consider caching **only the proven winning source corner** when all five starts would still choose it and the original descent would stop without a trial. Never carry a world-space point, old depth, field output, normal or finished response. Blindly trusting the last stopped corner fails the same-winner/no-trial check 40,496 times in the crowded window. This count is not the number of changed final contacts: the subsequent real search could coincidentally agree.

A detached upper screen keeps the old five cells, points, scalar values and winning slope. Require the same immutable cell address at all five starts. A trilinear scalar is Lipschitz per coordinate by its four corresponding nodal edge differences: take each axis's maximum absolute difference, weight by the absolute movement in that fraction and multiply by h/4. Compare the upper bound of the old winner to lower bounds of each competitor, with 1e-9 h allowance per point. For each gradient component use the other two fractional changes and the maximum absolute mixed differences of the cell, multiplied by 1/2. Orient the two new edge vectors into the patch. Both lower directional derivatives must exceed 1e-8 h. These margins are deliberately far above binary64 rounding on this bounded tape; this is an observed certificate test, not yet a general implementation. Compare every certification against the actual unmodified search. This screen still performed all actual work to validate it.

| Window | Patches | Old stopped corner | Violations if stale | Certified | Original probes | Six calls per certificate / probes |
|---|---:|---:|---:|---:|---:|---:|
| 34 | 43,128 | 28,294 | 4,648 | 8,594 | 612,764 | 8.41% |
| 36–65 | 1,612,331 | 1,032,709 | 40,496 | 802,918 | 23,979,446 | 20.09% |
| 1–360 | 3,741,438 | 2,364,879 | 75,813 | 1,960,988 | 56,030,176 | 21.00% |

No invalid certifications. A hit could avoid five scalar trials and one slope, but not final emission or all remaining work. The naive check likely costs more than those six probes. A worthwhile implementation needs compact invalidation, conservative fallback and bounded memory. Test its economics before a live candidate. Returning six old values, omitting rows, and trading away exactness are not options.

## Reproduction

Use the archived R4B tapes regenerated by [recover_join.sh](../../reports/gate1-columns/recover_join.sh) in a separate historical checkout. Tapes are SHA-checked. Here use a clean fixed R9 Make build.

```sh
make -j2 research-fixed
r=reports/prp03/performance
python3 "$r/impact.py" build/model-v "$HIST/build/r5p/export/velocity.bin"
python3 "$r/reuse.py" build/model-c "$HIST/build/r5/export" > build/model-c.json
cmp build/model-v/impact.csv "$r/p0-impact.csv"
cmp build/model-c/reuse.csv "$r/p0-reuse.csv"
cmp build/model-c.json "$r/p0-reuse.json"
```

The diagnostic emits one counts file per experiment and only reads the frozen oracle. No live candidate used.
