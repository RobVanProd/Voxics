# Cycle 3 final contact diagnosis: tick 131, bodies 24 and 60

## Result

The strongest observed cause of the **40.640341 mm** SAT overlap is **contact selection becoming stale within a position sweep, followed by coupled corrections from the floor and the body above**. The relevant source point was already in the retained discovery pool. It became deepest after the sweep had selected its eight active contacts, so that sweep never solved it. The final reporting refresh selected it again and reported **37.100778 mm** penetration, but no position solve followed that refresh.

All **14 actual reductions** captured for this pair at ticks 130–131 preserved the global deepest penetrating contact and the deepest contact in each penetrating normal bucket. They also obeyed exact duplicate canonicalization, strict class priority, the eight-contact pair cap, and the four-contact bucket cap. This trace therefore identifies an update-order limitation even though reduction obeys its contract at the instant it runs.

No engine or test source changed during this diagnosis. No fourth physical fix was attempted. Gate 1 remains failed.

## Evidence and scope

The frozen physical implementation is commit `9fd6f799d169abea537dab08078f99f4d43c4667`. The shared replay added observation hooks in a copied World implementation. Extra SDF queries, fresh discovery calls and SAT measurements only wrote diagnostic records; they supplied no simulation response and did not update production metrics.

The shared replay was interrupted after **248 completed and verified ticks**. Each persisted completed tick followed exact comparison of its state hash, SAT value, ground minimum and pad-escape count with the archived full benchmark. The complete tick 130–131 contact trace survived. This report does **not** claim that the diagnostic full-world replay reached tick 261. The original benchmark's 260 completed ticks and later single-body guard reproduction are separate evidence, documented in the [failure report](cycle3-final-failure.md) and [small reproductions](cycle3-final-failure-small-repros.json).

The contact trace has 95 events. Event indices below are zero-based indices into [cycle3-final-contact-raw.jsonl](cycle3-final-contact-raw.jsonl). The [phase analyzer](cycle3-final-contact-analyze.py) and [invariant/lineage auditor](cycle3-final-contact-lineage.py) only parse these recorded observations; neither executes the engine. Their results are [phase analysis](cycle3-final-contact-analysis.json) and [lineage analysis](cycle3-final-contact-lineage.json).

Trace SHA256:

`e67e1745e5be8796702bab6850af07f2959f5126d6b1ac77632365c98d83a4f7`

## What changed during the last sweep

The table reports positive penetration magnitudes in millimetres. “Active” means the contacts selected at the start of the current sweep, freshly queried at the displayed pose. “Pool” means every source witness admitted at that substep's full discovery, freshly queried at the displayed pose. “Fresh” reruns the unchanged full geometry search only for diagnosis.

| Event | Tick 131, substep 1 phase | Independent SAT | Deepest pool point | Deepest active point | Deepest fresh discovery |
|---:|---|---:|---:|---:|---:|
| 73 | First position-sweep selection | 38.686047 | 35.328471 | 35.328471 | — |
| 77 | After first-sweep corrections for 24/60 | 13.223646 | 12.499919 | 12.499919 | 12.499919 |
| 81 | After first-sweep corrections for 60/96 | 25.730359 | 23.731296 | 23.731296 | 23.731296 |
| 82 | Second position-sweep selection | 25.730359 | 23.731296 | 23.731296 | — |
| 85 | After second-sweep floor/24 corrections | 38.341542 | 34.864067 | 20.792542 | 34.833791 |
| 88 | After second-sweep corrections for 24/60 | 37.568581 | 34.327132 | 16.516549 | 34.138981 |
| 91 | After second-sweep corrections for 60/96 | **40.640341** | **37.100778** | **18.307351** | **36.960487** |
| 94 | Final pool selection/reporting, with no further solve | **40.640341** | **37.100778** | **37.100778** | **36.960487** |

The second sweep increases SAT overlap by **14.909982 mm** from its start to its end. Floor/24 corrections create most of this increase; 60/96 corrections later add **3.071760 mm** after the 24/60 pair has taken its turn. The selected contacts cannot respond to a source point that was omitted earlier in the sweep, and the pair also cannot respond to later neighboring-pair corrections until another sweep.

The [World position loop](../src/world.cpp) explains the order directly: it refreshes and reduces every pool once before each sweep, then visits the resulting constraints in order. It refreshes each selected source point immediately before correction, but does not reselect from the complete pool at that point. The final pool refresh supplies telemetry, links and cached impulses rather than an additional position solve.

## Exact deepest-feature history

The omitted point is feature **`16908512449229420895`**. It is an optimized surface-patch witness whose immutable source is body 60 at local coordinates:

`(0.45127689331560594, 0, 0.1)` metres.

Its high feature bit marks the reverse query: body 60 supplies the source point and body 24 supplies the SDF. Its closest-boundary response normal remains `(0, 1, 0)` in body 24's local frame throughout the final substep.

| Event | State of this exact source point | Penetration, mm | Selected? |
|---:|---|---:|---|
| 70 | Full discovery for substep 1 | 34.625454 | Yes |
| 73 | First-sweep pool selection | 35.328471 | Yes |
| 77 | After 24/60 corrections in first sweep | 11.865508 | Yes |
| 81 | After upper-body corrections in first sweep | 23.082823 | Yes |
| 82 | Second-sweep pool selection | 23.082823 | **No** |
| 83 | After first floor/24 correction | 34.302844 | **No** |
| 85 | After all floor/24 corrections in this sweep | 34.864067 | **No** |
| 88 | After 24/60 corrections in this sweep | 34.327132 | **No** |
| 91 | After 60/96 corrections | 37.100778 | **No** |
| 93 | Final pool selection | 37.100778 | Yes, for reporting |

At event 82 this point is the **second-deepest unique contact**, in normal bucket 3. The minimum in that bucket is corner feature `9223372036854776302`, at body 60 local `(0.5, 0, 0.2)`, with 23.731296 mm penetration. That corner is correctly protected. The remaining slots follow the area/extremal selection and pair-cap rules. Five penetrating buckets share eight slots; bucket 3 receives the protected corner and a shallow area support, feature `1078` at 0.235918 mm penetration. The 23.082823 mm point is therefore omitted without violating the current reduction contract.

The next floor correction changes the protected corner's closest boundary. Its target-local response normal switches from `(0, 1, 0)` to approximately `(0.855732, 0, -0.517419)`. Its penetration falls to 20.660013 mm while the omitted point remains vertical and deepens to 34.302844 mm. This is a change of active boundary feature after selection.

By event 85, the active vertical rows have only 10.930899 mm penetration or are separated by 3.101892 mm. The existing position slop is 12.5 mm for these 100 mm voxels (`penetration_slop_voxels = 0.125`). The three applied 24/60 corrections that follow address lateral rows. The deeper vertical source point is available in the pool but is absent from the active manifold until final reporting.

This also explains why checking only the deepest point at the start of each sweep was insufficient: that invariant does not stay true after a coupled body rotates or moves.

## Reduction and query audit

The auditor checks the actual recorded input and output of every discovery and pool reduction; it does not reproduce the reducer's area-selection algorithm. The 14 checks all pass:

- Every selected row exactly matches an input geometry.
- Exact geometric aliases use the lowest feature ID as their owner.
- Selected geometries are unique; each pair has at most eight contacts and each bucket at most four.
- A lower-priority class is selected only if every unique higher-priority geometry is retained.
- Every penetrating bucket's deepest geometry is present, and the global deepest geometry is present.

These events have **five to seven penetrating normal buckets**. None reaches the explicit overflow condition. Every selected contact is penetrating at its actual reduction event. Some become separated later as the bodies move; those later positive distances are not admission-priority violations at the earlier pose.

There are **zero failed diagnostic fresh-discovery calls** and **zero invalid/throwing SDF queries** in the recorded contact arrays. This establishes the scope of the trace, not a general guarantee about all untested geometry.

## Source-pool coverage and the field objective

At the final pose, the retained pool's deepest source point reports **37.100778 mm** penetration, while a fresh full geometry search reports **36.960487 mm**. Fresh search therefore does not uncover a missing deeper constraint that explains this peak. Its 113 penetrating raw rows include 28 deeper than 25 mm; 17 of those source locations are also in the original pool to floating-point roundoff. The old pool itself contains an even deeper point, and the final reducer keeps it.

The captured data also exposes a smaller, separate discrepancy between the patch-search objective and the response distance. The [collision implementation](../src/collision.cpp) optimizes raw trilinear `field_value` and `field_gradient`, then uses the closest certified zero-face boundary for the emitted interior response. At the final pose:

| Witness | Body 60 source x; y=0, z=0.1 | Raw field value, mm | Response distance, mm |
|---|---:|---:|---:|
| Retained `16908512449229420895` | 0.45127689331560594 | −36.463953 | **−37.100778** |
| Fresh `17999710272482592027` | 0.44935834406931474 | **−36.960487** | −36.960487 |

Raw-field minimization favors the fresh point by 0.496534 mm, although the retained point has a 0.140291 mm deeper response. This is an observed ranking inversion on the actual geometry, not merely a synthetic example. Its scale and the fact that the deeper point is already retained make it secondary to the unsolved 37.100778 mm pool constraint in this failure. It should not be presented as the cause of the entire 40.640341 mm overlap.

The SAT statistic and a source point's SDF distance also measure different quantities. The independent validator takes the maximum, over occupied voxel pairs, of their minimum separating-axis translation. A source point's nearest target boundary distance is not a certified bound on that body-pair statistic. The worst recorded voxel pair is body 24 voxel `(3,4,1)` against body 60 voxel `(4,0,1)`. The remaining numerical difference between SAT and SDF alone cannot establish a missed source feature.

## Reproductions and limits

The persistence diagnostic supplies [public fixtures](cycle3-final-failure-fixture.hpp), a [report-only repro program](cycle3-final-failure-public-repro.cpp), and [measured results](cycle3-final-failure-small-repros.json).

- A two-body **static captured tick-131 pose**, with no World step, reproduces SAT **40.64034094060309 mm** and fresh SDF depth **36.96048727526141 mm** exactly. It reproduces the geometry of the defect, not its creation.
- A cold two-body run from completed tick 130 starts at **24.229580 mm** SAT and ends its next step at **14.012885 mm**.
- A cold four-body run containing the floor, 24, 60 and 96 from completed tick 130 ends its next step at **24.887153 mm** SAT.
- Cold cases from tick 129 also recover below 25 mm. Their reset and replay checks pass for the measured one- or two-step paths.

The cold subsets therefore do not reproduce the full warm world's dynamic peak. They reset contact-cache state and omit other load paths; the recorded completed-tick links include 60/102 as well as the four-body column. The current evidence does not isolate how much each difference matters. No exact warm dynamic minimal repro for the 40.640341 mm peak is claimed.

The full-world trace nevertheless directly observes the event sequence: legal selection, floor-induced change of the deepest source point, omission of that point during the pair's solve, and further penetration from the upper pair. No inference from a cold subset is needed for that measured sequence.

To regenerate the read-only summaries without simulation, choose new output filenames because the scripts refuse to overwrite evidence:

```sh
python3 reports/cycle3-final-contact-analyze.py \
  --trace reports/cycle3-final-contact-raw.jsonl \
  --output /tmp/voxics-final-contact-analysis-review.json
python3 reports/cycle3-final-contact-lineage.py \
  --trace reports/cycle3-final-contact-raw.jsonl \
  --output /tmp/voxics-final-contact-lineage-review.json
```

## Options for a newly authorized cycle

The three authorized Cycle 3 fixes are exhausted. These are proposed directions, not implemented changes or claims of success.

1. **Keep selection current when a shared body changes.** Diagnose or prototype reselection from the already admitted pool immediately before a pair's position solve, or explicit invalidation after a neighboring correction. Preserve the eight-contact active cap, fourteen normal buckets and all protected minima. This targets the measured floor/24 → 24/60 sequence without requiring a new full geometry discovery.
2. **Measure coupled convergence rather than only local correction.** The 60/96 corrections occur after 24/60 and reopen its penetration. A future design needs an island-level residual/active-set convergence policy or a coupled block treatment that addresses this ordering. Just-in-time pair selection alone would not prove that later corrections stay within tolerance. A four-body fixture with the relevant warm cache and surrounding loads is the next useful causal isolation, if another cycle is authorized.
3. **Audit the optimization objective as a separate geometry issue.** The observed raw-field/response-distance ranking inversion warrants a later consistency review. First distinguish an absent spatial constraint from an existing constraint that the solve never reaches. The current peak belongs to the latter category.

No evidence here supports treating Gate 1 as solely a threading or narrowphase-speed problem. The existing active-set update schedule and coupled residual remain correctness gaps, and changing the contact cap, merging normal buckets, adding damping or weakening the SAT threshold would not verify a solution.
