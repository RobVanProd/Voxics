# R6L • Can one replacement fit the existing contact budget?

Yes in one of the two exceptional [R6K phases](prp02-load-expanded.md),
and both if sacrificing projected area is allowed. Neither is evidence
of a general fix.

* **7 at 248.2:** replacing the recorded patch witness
  4611686018427389096 with point 598 in pair 145/181, bucket −Y,
  retains the deepest row and increases projected area from 0.04716
  to 0.04919 m². This permits a constructive gravity reaction, checked
  to 4.52e−13. The group still needs lateral contacts; a different
  point on a *vertical* interface makes them sufficient.
* **4 at 160.0:** every permitted single exchange preserving area
  is infeasible. Five smaller-area alternatives do allow static
  support. Even the least area sacrificed is 0.003917 m², about
  9.8% of that patch (178/214). This is loss relative to the
  **recorded** set, not a test against the fresh reference and
  history allowance of the engine. The control does not authorize
  less coverage.

[Exchange audit](../../reports/gate1-columns/load_swap.py) ·
[Checked results and feature identities](../../reports/prp02/r6l-swap.json)

This diagnostic fixes every other group, the number of rows per
pair and per bucket, penetrating priority, and the deepest point.
Only strictly negative rows can replace strictly negative rows.
Every closed candidate appears in the original discovery. A strict
dual witness for the recorded set rules out adding any point on which
the same separating inequality holds; withdrawing a row cannot help
that case. This excludes 1,102/1,117 additional geometries in 4 and
982/990 in 7. Enumerate exchanges of the remaining 15 and 8 points
against every eligible old row, checking the same direct certificates
as [R6J](prp02-load-cones.md). Of 45 and 24 exchanges respectively,
only one and three preserve projected area, and only one of these
four has a gravity solution. Among the remaining swaps, 5 and 6
admit a solution. No unresolved classifications.

Projected support is the convex area of the closed subset in the
existing normal bucket plane, using the rotated A-side arms; the
reported constructive exchanges each have a full four-point group.
A maximum over triangular and diagonal cross products agrees within
1e−12 m² with independent planar convex hulls for 896 random sets.
Synthetic opposite-foot exchanges, area-loss and mandatory-deepest
mutations exercise the controls. The search uses after-the-fact
force certificates; it is neither a viable runtime selector nor a
new live revision. A single point can matter, but the other 28
excluded gravity samples and **all** 124 excluded arrest samples
remain excluded even with every current closed point admitted.
Keep R4B's choice rules for the fixed-physics performance work.

```sh
OPENBLAS_NUM_THREADS=1 python3 reports/gate1-columns/load_swap.py build/r6k >build/r6k/swap-final.json
cmp build/r6k/swap-final.json reports/prp02/r6l-swap.json
```
