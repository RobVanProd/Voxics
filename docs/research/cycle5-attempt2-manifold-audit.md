# Cycle 5 Attempt 2: support selection and the final bounded repair

## Frozen evidence and scope

The observations below use Attempt 2 engine
`7726c0f39c82afab04daab132de6cce87c437824`. The six-cube run completed
360 ticks, reached 13.488735 mm maximum independent SAT overlap and
5.265015 mm maximum floor intrusion, and recorded 92.528953% actual warm
matches. Persistent sleeping began at tick 194, or 3.233333 s. The strict
column target requires sleeping before tick 150, so this is still a failure.
The measured result is `reports/cycle5-attempt2-column.json`.

`reports/cycle5-attempt2-manifold-observer.cpp` links the frozen collision and
brickmap objects and reconstructs the saved body transforms from the recorded
centres of mass and orientations. It calls collision discovery at those static
poses. It never constructs or steps a World and never supplies an alternative
response manifold to a solver. The manifest verifies source/object hashes
against the original column run. The observer queries adjacent pairs 1/2
through 5/6 at outer ticks 59–170; tick 59 supplies prior rows for comparison.

The comparisons at ticks 60–170 span an entire outer tick. They are **not the
actual internal-substep cache decisions**. The separate cache trace records
those decisions, and preserves all 360 state hashes and every recorded body
row. A point is considered near for the static comparison only when both
local anchors are within the existing 5 mm cache radius and the normal dot
product exceeds 0.98. That independent nearest-row comparison does not claim
one-to-one impulse assignment.

## What the 555 pair poses show

Every examined manifold contains four contacts in the single downward normal
bucket. Every exact deepest penetrating candidate survives. None of those
deepest points lies inside the admitted raw support hull: all are hull
vertices. The proposed explanation that an interior deepest point takes the
fourth support slot is therefore not supported by this run.

The admitted support polygons have 6–13 vertices, mostly 8 or 10. They are
clipped corner polygons, not rectangles with only rounding noise at their
corners. For example, tick 77 pair 2/3 includes face-centre witnesses around
local (0.05, 0.05) and edge witnesses around (0, 0.1) and (0.1, 0), in the
horizontal projection of a 0.5 m cube.

| Static measure, ticks 60–170 | Result |
|---|---:|
| Pair poses | 555 |
| Four rows / one downward bucket / exact deepest preserved | 555 / 555 |
| Retained area / admitted raw hull area, minimum | 71.938676% |
| Retained area / admitted raw hull area, median | 84.193147% |
| Poses below 90% raw hull area | 509 / 555 |
| Retained area / best possible four with deepest, minimum | 97.938789% |
| Retained area / best possible four with deepest, median | 100% |
| Prior rows with a near current raw witness | 2,195 / 2,220 |
| Those near raw witnesses with no near reduced row | 153 |
| Prior rows without a near current raw witness | 25 |
| Newly selected rows without a near prior selected row | 178 |
| Deepest feature changes | 78 / 555 transitions |
| Newly unmatched rows on those 78 transitions | 134 / 178 |

For the 153 lost supports, the old row's nearest admitted replacement moved
only 0.098509 mm at the median, and at most 0.381603 mm. Yet the nearest
retained support lies 59.081547–138.343447 mm away. The cache's 5 mm rejection
is correct: the reducer really selected another feature far across the face.

The median winning-depth advantage when deepest identity changes is only
0.001383 mm. At tick 128 pair 5/6, the advantage is 0.000006270 mm, while the
prior witness moves 0.166349 mm and two support rows become unmatched. The
depth minimum must still be kept. The problem is that the current reducer
uses that minimum to seed all three remaining support choices.

Finite enumeration of the admitted hull vertices gives a geometric capacity
bound only. A fifth row would raise median raw-hull coverage to 90.928886%,
but Doc 02 explicitly caps each normal cluster at four. The chosen repair
keeps that cap. The existing four-row greedy selection is already close to
the best available area, so area maximisation alone does not address the
measured discontinuity.

## Can old supports remain true current extrema?

Yes, for almost all measured evictions. Search every current hull vertex
under the unchanged two-anchor and normal guards rather than inspecting only
the single nearest raw row:

| Prior supports | Any near current raw row | Any near current hull vertex |
|---|---:|---:|
| All prior selected rows with a near raw row | 2,195 | 2,187 (99.64%) |
| Raw-available rows lost by reduction | 153 | 145 (94.77%) |
| Raw-available nonmandatory rows lost by reduction | 92 | 88 (95.65%) |

The closest raw row itself is a strict hull vertex for only 132 of the 153
lost supports; another nearby hull row often provides a valid correspondence.
This supports an actual current-extremum requirement without introducing a
new physical proximity tolerance. Mandatory deepest contacts remain exempt
when they lie in the interior.

The research observer removes numerical collinear hull vertices at
`1e-14 m²` solely for reporting. Production uses a geometry-scaled floating
roundoff bound described below. No observer threshold changes an admitted
contact or an acceptance test.

## Approved final candidate: guarded selection from fresh contacts

The final Cycle 5 candidate changes contact selection, without changing the
SDF field, normal admission, discovery count, correspondence radius, solver
parameters, sleep thresholds, or fixtures.

1. Compute the existing fresh manifold without history. Its bucket slot
   allocations, per-bucket priority-class counts and first/deepest rows form
   an immutable reference. The global eight-row limit, four-row cluster
   limit, strict penetration priority and exact penetrating minima survive.
2. The World supplies only the immediately preceding discovery's rows for
   the same ordered body pair and unchanged shape revisions. The temporary
   `ManifoldHistory` contains old anchors, normals, kinds and feature IDs.
   No old row becomes a response constraint.
3. Project fresh admitted rows onto a plane defined by the fixed normal
   bucket direction. This direction is used only to compare support geometry;
   every response retains its actual fresh SDF or plane normal. Separate
   priority classes have separate current hulls.
4. Match prior hints only to current strict hull vertices, using the same
   contact kind, normal dot product greater than 0.98, both local anchors
   within the existing radius, and current separation inside the base margin.
   The matching pass is globally one-to-one across the whole body pair. Near a
   normal-bucket boundary, one old witness cannot seed two fresh hints.
5. Form each bucket's bounded candidate pool from its fresh reference rows
   plus those mapped fresh hints. At most eight hints exist for the pair;
   a bucket's pool therefore contains at most twelve rows. Enumerate subsets
   with exactly the reference cardinality and class histogram, always keeping
   its exact mandatory minimum. The unchanged reference is always available.
6. Compare each subset's current support area to the reference in the same
   projection. With reference perimeter `P`, existing correspondence radius
   `rho`, reference area `A_ref` and candidate area `A`, the allowed quality
   loss is `P*rho + pi*rho²`. Require `max(0, A_ref-A) <= allowance` in the
   same floating arithmetic, with no extra acceptance epsilon.
7. Prefer the subset with most guarded one-to-one prior correspondences,
   then greater area, then stable feature/geometry order. Score the full
   pair manifold using the same exact-ID/distance/normal ordering as the
   existing velocity-cache matcher. This avoids double-counting a prior
   witness across buckets. No impulse is copied during selection.

The area allowance is an explicit quality budget derived from an already
fixed geometric radius. It is **not** a proof that the two polygons have the
same hull or are within a Hausdorff distance of that radius. It does not permit
invented points, altered normals, deeper slop, or larger cache matches.

Only complete four-row reference clusters may change. Preserve every smaller
cluster exactly, including a genuine triangle and a group truncated by the
global eight-row cap; the helper does not infer why an allocation is smaller.
If the fresh reference has less than two-dimensional support, or its quality
allowance is at least its entire area, also preserve the fresh reference exactly.
Candidate subsets must also retain two-dimensional support. These fallbacks
have counters. The implementation rejects nonfinite history, fresh geometry,
projections and derived area arithmetic explicitly.

Projected coordinates are formed from body-local anchor differences before
rotation, so whole-world translation does not inflate the arithmetic scale.
Convex-hull orientation tests use `64 * epsilon * scale²`, where `scale` is
the largest absolute projected coordinate for that bucket. This covers
floating roundoff in the rotation, dot products and cross products; it is
not a physical distance or support tolerance.

The World separately sorts complete hydrated solver rows by the existing
canonical `ContactKey`. This changes neither public manifold depth priority
nor cache matching. It prevents an unchanged support set's public enumeration
order from changing the order of velocity/position constraint application.

## Diagnostics and validation obligations

New counters report examined history buckets, globally mapped fresh hints,
same-cardinality/class subsets, changed bucket sets, final guarded full-pair
matches, rejected area candidates, and degenerate/over-budget-reference
fallbacks (including incomplete reference clusters). Accepted replacements also report maximum actual area loss,
allowance and loss/allowance ratio. These maxima start at zero; accepted ratios
cannot exceed one except for reported downstream arithmetic roundoff.

`manifold_history_workspace_peak_bytes` measures the capacity of the explicitly
owned helper workspace: its fixed work arrays and vector storage, including
projected points, hull buffers and matching edges. It excludes caller-owned raw
candidates, allocator bookkeeping and compiler call frames. World adds this
peak once to its engine-memory accounting. History does not add persistent
state beyond the already snapshotted contact cache.

The focused persistence tests must cover exact bucket minima, an interior
deepest point, strict priority histograms and both contact caps, actual fresh
row membership, every correspondence guard, global one-to-one mapping at a
bucket boundary, raw input permutations, rank/budget fallback and the area
bound. Legacy no-history behavior must remain exact. The existing static
tick-329/tick-131 and edge/corner normal tests remain required. The final
candidate must be frozen before any component or column execution.

This note contains no prediction of a dynamic pass. The full 216-body gate
remains blocked until the strict six-cube and component conditions pass.

## Evidence files

- `reports/cycle5-attempt2-manifold-observer.cpp`, `.jsonl`, and `.manifest.json`
- `reports/cycle5-attempt2-manifold-analyze.py`
- `reports/cycle5-attempt2-manifold-analysis.json`
- `reports/cycle5-attempt2-manifold-cases.json`
- `reports/cycle5-attempt2-manifold-lost-rows.json`
- `reports/cycle5-attempt2-cache-substep-poses.json` and the separate cache trace
- `reports/cycle5-attempt2-column.json` and its original body/tick CSV files
