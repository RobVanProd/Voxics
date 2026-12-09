# Cycle 3 research: exact Body 26 floor-contact loss

**Diagnosis only. No production physics changed.** One static collision query
reconstructs the archived tick-40 Body 26 and finite voxel floor. The trace uses
engine source `95100aeb7142123f23e12d4de225908e1a2c4587` in an isolated temporary
copy. It adds serialization after contact reduction, uses no World object, and
performs zero simulation steps. All eight resulting contacts—including IDs,
separations, normals and both anchors—match the archived export exactly.

Evidence:

- [Reproducible trace script](cycle3-floor-trace.py).
- [Complete candidate and reducer trace](cycle3-floor-trace.json).
- [Concise machine-readable findings](cycle3-floor-trace-summary.json).
- [Source, binary and input provenance](cycle3-floor-trace.manifest.json).
- [Recorded run output](cycle3-floor-trace.log).
- [Unchanged input geometry](cycle2-remaining-failure-floor.json).

## Exact failure stage

The missing corner was **admitted successfully**. It was lost during the
reducer's within-bucket extremal selection, before the global eight-row cap.

The pair produces **121 candidates: 118 penetrating and three nonpenetrating**.
There are six active normal buckets, ordered by their deepest separations as
`[3, 12, 9, 1, 0, 4]`. All six contain penetrations. No normal group is omitted.

| Candidate | Index | Bucket | Separation | Depth rank in bucket | Extremal selection |
|---|---:|---:|---:|---:|---|
| Deepest physical floor corner, feature `9223372036854776786` | 80 | 3 | **−37.147117 mm** | 2 / 115 | Not selected |
| Deeper oblique exit ray, feature `7679688227403642168` | 30 | 3 | **−38.017774 mm** | 1 / 115 | First; retained |
| Separated vertical point, feature `9223372036854776050` | 33 | 3 | **+1.871096 mm** | 115 / 115 | Second; retained |

Candidate 80 is the original exposed corner at body-local `(0.5, 0, 0.4)`.
Its target field query returns the correct floor depth and a vertical normal
to roundoff: `(0, −1, 2.7755575615628914e-17)`. Its original feature ID and
negative separation appear explicitly in the pre-reduction vector.

Bucket 3 contains 112 penetrating candidates and all three separated candidates.
Its deepest row is a reverse-query direction **30.087846 degrees away from the
floor normal**. The scalar depth is an exit distance along that oblique normal,
not vertical floor intrusion. That row therefore sorts ahead of the deepest
physical floor corner even though it is a different support direction.

After fixing the bucket minimum, the reducer maximizes projected spread/area
without considering penetration class. It chooses the separated candidate 33
as the next extremum. Its four selected candidates are:

| Rank | Candidate index | Separation | Final outcome |
|---|---:|---:|---|
| 1 | 30 | −38.017774 mm | Retained |
| 2 | 33 | **+1.871096 mm** | Retained |
| 3 | 77 | −23.178876 mm | Dropped by global cap |
| 4 | 43 | −21.763220 mm | Dropped by global cap |

The global reducer first keeps one minimum from each of the six buckets. Its
second round then fills the remaining two slots with candidate 33 from bucket 3
and candidate 11 from bucket 1, whose separation is only −0.030868 mm. The body’s
deepest vertical corner never reaches that global stage because it was not one
of bucket 3’s four extrema.

Thus the user’s penetrating-priority invariant is demonstrably violated. The
global minimum and each active bucket's minimum are already preserved in this
case. Enforcing those minima alone will not recover the vertical corner because
the broad bucket mixes materially different normal directions.

This trace proves the selection defect at the exported pose. It does not prove
that it caused the earlier tick-37 overlap or every later correction-budget
failure. The coupled trajectory needs its separate trace.

## Proposed reducer contract before implementation

Use the candidate's actual sign: `separation < 0` means penetrating; exactly
zero and positive separation belong to the nonpenetrating phase. Do not add an
epsilon that moves shallow penetrations into the speculative class.

1. Partition selection by penetration class. No separated row may take a slot
   while a penetrating candidate remains unselected. Merely sorting the input
   before an area selector is insufficient; the extremal selection must operate
   on the penetrating subset first.
2. Protect one canonical deepest penetrating candidate per active penetrating
   bucket. Use increasing separation, then feature ID, for deterministic ties.
   This also protects the global deepest candidate.
3. Fill remaining penetration slots using deterministic support extrema. The
   existing four-per-bucket sublimit may remain, but if that leaves unselected
   penetrating candidates, do not fill any spare global slots with speculative
   candidates. Returning fewer than eight contacts is allowed.
4. Admit nonpenetrating candidates only when **all candidates in the penetrating
   subset have been retained**. Fill remaining slots with the existing support
   selection method. Do not introduce a hidden eligibility filter that relabels
   discarded penetrations as absent.
5. Keep the pair cap at eight. If nine or more normal buckets contain distinct
   penetrating minima, the simultaneous requirement to preserve all minima is
   mathematically incompatible with the cap. Return an explicit diagnostic
   failure containing bucket counts and required feature IDs. Do not silently
   omit a penetrating bucket or dynamically redefine the buckets to hide it.

### One penetrating point plus three separated support points

**Retain all four** when there are no other penetrating candidates. The sole
penetration is protected, so separated supports do not displace any penetration.
Those speculative contacts can oppose imminent motion at the other support
extrema. Dropping every speculative row whenever any penetration exists would
unnecessarily remove this anticipatory support and can reduce a rocking support
patch to one row. This is a design recommendation; it is not a new simulation
result.

The strict-priority repair and the analytical flat-floor path address different
parts of the observed failure. A true plane gives its surface-corner constraints
one common normal and an exact signed plane distance; the deepest physical
corner is then also the deepest contact scalar. The finite floor's sides and
edges still need their actual geometry. An infinite-plane substitution outside
the slab footprint would change the fixture.

## Concrete regression contracts

These are test requirements for the next authorized candidate, not tests of a
new physical implementation executed in this research step. The synthetic
reducer subset is implemented in [test_manifold_priority.cpp](../tests/test_manifold_priority.cpp)
and was run once against the unchanged frozen engine. Its
[prerepair output](cycle3-reducer-prerepair.log) reports three passing checks and
four expected failures; the [manifest](cycle3-reducer-prerepair.manifest.json)
binds that result to the exact source and executable. No World steps ran.

The one-negative/three-positive case, exact-zero classification and permutation
tie checks already pass. The failing cases demonstrate a positive area extremum
displacing a penetration, speculative filling of spare capacity while a negative
row remains unselected, the same priority error in a multi-bucket case, and silent
omission when nine buckets contain penetrations. The multi-bucket case does not
find a lost bucket minimum; its separate penetration-class assertion fails.

| Case | Required result |
|---|---|
| Archived Body 26/floor pose | Preserve feature `9223372036854776786` in the exact-plane path; signed gap matches −0.0371471171437594 m and normal is the plane normal. A separated row must not displace a penetrating support. |
| One negative point plus three positive support extrema | Retain all four; negative point survives regardless of insertion order. |
| At least eight negatives plus a distant positive area extremum | Every retained row is negative; the large-area positive candidate cannot evict one. |
| Several penetrating normal buckets | Retain the canonical deepest candidate in every bucket and the global deepest candidate; keep total count at most eight. |
| Four-per-bucket sublimit leaves unselected negatives | Never fill remaining global capacity with a separated point; fewer output rows is acceptable. |
| Exactly zero separation | Treat as nonpenetrating; protect any negative candidate before it. |
| Equal depth in one bucket | Deterministic feature-ID tie break; repeat and input-permutation checks preserve the chosen feature. |
| Nine penetrating normal buckets | Explicit representational-overflow failure; no silent loss, cap increase or rebucketing. |
| More than eight nonpenetrating buckets but at most eight penetrating buckets | Protect all penetrating minima; any speculative omission remains visible and cannot displace them. |
| Tilted/finite plane slab | Compare signed gaps and anchors with independent plane arithmetic; do not produce support beyond the finite footprint. |

The archived broad-bucket SDF trace must remain available even after the plane
specialization. It demonstrates why a global minimum alone does not guarantee
that useful support directions survive reduction.

## Primary research and implications

- Erin Catto, [Contact Recycling](https://box2d.org/posts/2026/10/contact-recycling/)
  (2026), describes a contact manifold as a point, segment or polygon whose
  contacts share a normal, and discusses depth, area and movement as reduction
  criteria. Voxics' fourteen broad buckets are an approximation to that common-
  normal assumption. The measured 30-degree mixture explains why keeping the
  bucket's minimum scalar is not the same as preserving deepest planar support.
  This connection is an inference from the source and the recorded trace.
- Jolt's official [PhysicsSettings.h](https://github.com/jrouwe/JoltPhysics/blob/master/Jolt/Physics/PhysicsSettings.h)
  sets a five-degree default normal-angle limit for merging manifolds from
  subshapes. It also documents motion/rotation limits on cached collision reuse.
  This is evidence that normal compatibility and reuse validity are separate
  controls, not a recommendation to copy Jolt's constants or relax Voxics' gates.
- Box2D's official [simulation documentation](https://box2d.org/documentation/md_simulation.html)
  distinguishes negative overlap separation from positive speculative separation
  and explains that speculative contacts anticipate collision. This supports
  retaining the three separated supports in the one-negative-point example once
  every penetration has a slot. The strict priority itself is the user's explicit
  contract; it is not claimed to be a universal rule of all physics engines.

## Reproduce

From the repository, with the frozen commit present in Git history:

```sh
python3 reports/cycle3-floor-trace.py --prefix reports/my-cycle3-floor-trace
```

The script refuses to overwrite evidence. It extracts the frozen source into a
temporary directory, instruments reporting only, compiles the static diagnostic,
and checks the resulting manifold against the archived floor export. It records
source and binary hashes and verifies that the production source files did not
change during its run. The default prefix already contains the delivered trace.
