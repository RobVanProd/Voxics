# Cycle 5: penetrating normal admission research

Research and the static observer below preceded the first Cycle 5 physical
candidate. The frozen source is `b7853470860729a88fc20f7ca617a00122eb5614`;
the published research checkpoint is `d1c8d621c9b26a533be0555c1477178060b741dc`.
This note does not report a dynamic pass or count a new physics attempt.

## What the existing code actually does

`CollisionShape::rebuild` builds the distance field from exposed faces of the
voxel union. Internal voxel faces do not supply collision normals. The relevant
problem is a choice between different **exterior** exits from a penetrating
point, followed by an admission-policy mismatch.

`collide` first optimizes the original quantized field over an exposed source
patch. For the final witness, `projectInside` finds a nearest certified zero
tile within its first-exit search radius. That projection may change the normal
from the original field derivative. The former admission code checked the
source's incident-face normal cone only when distance was nonnegative. Every
strictly penetrating row bypassed the check.

`reduceContacts` then protects each penetrating bucket's deepest row. In the
captured regular stack, five wrong-facing lateral rows therefore survive the
eight-row cap. This is a consequence of admission, not a failure to preserve
bucket minima. The stack's five lateral rows are shallower than the 1.5 mm
position slop at the captured tick; the static audit alone does not prove their
per-row impulse or position-correction contribution.

## Independent static audit and the unsafe simple fix

`reports/cycle5-normals-static-audit.cpp` reads the public raw candidate pool of
the unchanged engine. It derives incident masks independently by finding every
exposed source rectangle containing the source anchor, then tests the opposing
direction against that mask's cone. It re-reduces copied rows only. It never
calls `World::step` or changes production code. The five cases and full rows are
in `reports/cycle5-normals-static-audit.jsonl`; the manifest records frozen
source, linked object, observer and output hashes.

The existing 5-degree tolerance requires squared cone projection at least
`cos(5 degrees)^2`, approximately 0.992404. With contact normal convention B to
A, the proposed source outward direction is `-R_A^T n` for a forward A sample,
and `R_B^T n` for a reverse B sample.

| Frozen static pose | Independent SAT | Original raw / reduced rows | Source-cone-only raw / reduced rows | Deepest retained distance after source-only filter |
|---|---:|---:|---:|---:|
| Original tick 329, bodies 5/41 | 38.723826 mm | 8 / 6 | **0 / 0** | None |
| Original tick 131, bodies 24/60 | 40.640341 mm | 113 / 8 | 25 / 4 | 36.960487 mm |
| Regular column tick 120, bodies 1/2 | 3.644402 mm | 170 / 8 | 132 / 4 | 3.434733 mm |
| Constructed axis corner overlap | 2.000000 mm | 8 / 2 | 8 / 2 | 2.000000 mm |
| Constructed axis edge overlap | 2.000000 mm | 28 / 4 | 28 / 4 | 2.000000 mm |

The column changes from three vertical and five lateral rows to four vertical
rows. Tick 131 changes from two vertical rows to four, without losing the
deepest row. However, blindly applying the existing filter to all negative
queries would erase the entire rotated tick-329 contact manifold. That option
is rejected before a physical candidate is run.

## Preserve the optimized field direction when nearest projection changes it

The observer also accesses the existing read-only projection test hook to
inspect the original field derivative and run the existing bounded
`traceFirstExit` along that direction. No new projection algorithm or normal
source is introduced in this static calculation.

At tick 329, four of the eight rows have a source-compatible original field
gradient despite an incompatible nearest-exit normal. All four bounded traces
find a valid first outward exit. After normal-bucket reduction, three rows
remain, with deepest ray length **40.740853 mm**. The original nearest-tile
manifold's deepest distance was **28.758449 mm**. These are ray constraints and
the independent cube-pair SAT depth is a different quantity; the comparison is
a useful regression observation, not a general upper-bound theorem.

For example, the deepest optimized row's source-cone squared score changes from
0.794410 for the nearest-tile normal to 0.999998 for the original field gradient.
Two other retained optimized rows change from 0.779422 to above 0.999999.

None of the rejected lateral rows in the regular tick-120 stack has a compatible
raw field gradient. The proposed fallback therefore restores no lateral row
there: four vertical supports remain. Tick 131 has one compatible raw-gradient
fallback among the rejected rows; reduction still retains the same four
vertical supports. The constructed corner/edge cases retain their existing
nearest-exit rows without using the fallback.

## First candidate contract

The parent engineer selected the following bounded hypothesis after reviewing
the preceding measurements:

1. Keep an existing valid nearest-certified exit when its opposite normal fits
   the source's incident-face cone, regardless of the separation sign.
2. For a penetrating incompatible nearest exit, inspect the **original
   quantized-field gradient**. If its direction is source-compatible, run the
   existing bounded first-exit trace along it. Verify the actual emitted anchor
   is on the reconstructed zero surface and that the trace exits into air.
3. Admit that recovered ray constraint only when those certificates pass.
   Count recoveries, penetrating rejections and failed recoveries separately.
   Failed attempted certificates also use the existing projection-error path;
   they cannot silently become valid or empty results.
4. Reject other incompatible penetrating rows explicitly. Do not invent a
   world-up normal, use an AABB response, or substitute occupancy normals.
5. Keep `querySdf`'s nearest-certified-exit behavior unchanged. This selection
   belongs only to contact admission in `collide`, inside the one allowed
   discovery per substep. The position solver performs no new geometry work.

The unchanged first-exit tracer uses the existing six-voxel reliable band and
32 half-grid-plane iterations. It does not skip a tangent zero or cross an
unavailable field interval to find a later lobe. The fallback must retain those
failure rules and explicitly count its additional field probes.

The first candidate also replaces exact floating-point optimized-position IDs
with the stable source patch family `(1 << 62) | patch.feature_id`; reverse
queries retain bit 63. This is not enough for impulse reuse by itself. The
separate cache work must enforce one-to-one previous-discovery matching,
geometry revisions, normal compatibility and motion bounds on both anchors.

## Model limits and required regressions

The fallback normal is the quantized field derivative **at the penetrating
source witness**. Its target anchor is the first zero reached along that ray.
It is not necessarily the exact geometric normal of the target feature at the
exit. For the three retained fallback rows at tick 329, the squared target
incident-cone scores are about 0.498, 0.638 and 0.639. Requiring exact opposing
feature normals at both anchors would reject these rays. This is an explicitly
approximate SDF-based constraint model, not an exact common-normal closest-point
or minimum-translation construction.

The source cone itself is the conic hull of incident exposed face directions.
At nonconvex or nonmanifold vertices that hull is conservative. The finite
surface/patch search still lacks a universal coverage proof. Dynamic recovery
of the archived pair and independent SAT observation of the six-cube column
remain required. A static manifold change cannot qualify settling or prove
that all overlap cases are covered.

New regression obligations are the tick-120 support manifold, tick-329 restored
coverage, tick-131 preserved deepest support, real edge/corner coverage, pair
ordering, and covariance under a common rigid transform. Retained penetrating
target anchors must remain on the exact exposed voxel boundary and reconstruct
their signed gap. Existing query-field, medial-axis and invalid-projection
tests remain unchanged.

One old assertion in `tests/test_collision.cpp` explicitly forbade source-cone
rejection of any penetrating candidate. Cycle 5 supersedes that admission
policy. Replace that assertion with measured geometric coverage and separate
rejection diagnostics, retaining the test's actual overlapped fixture. Changing
that policy test must be documented as part of the physical candidate, not
presented as an unchanged legacy behavior.

## Primary-source context

Erin Catto's [Contact Manifolds, GDC 2007](https://box2d.org/files/ErinCatto_ContactManifolds_GDC2007.pdf)
describes ambiguity once bodies overlap, the need for consistent normals and
contact IDs, and keeping a small set of contacts. It does not establish this
voxel-field admission rule; that rule is the measured hypothesis above.

Catto's [Solver2D](https://box2d.org/posts/2024/02/solver2d/), particularly its
sections on warm starting and TGS local anchors, explains why coherent stored
contact information can reduce repeated solver work. It also states that
retaining local anchors is an approximation. It does not justify changing
sleep thresholds, damping, or the fixed Cycle 5 configuration.

Both primary documents were opened during this audit. An attempted open of
[Macklin et al.'s author-hosted SDF contact paper](https://mmacklin.com/sdfcontact.pdf)
failed in the search service, so no new claim in this note relies on reading
that inaccessible PDF.
