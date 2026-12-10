# Cycle 5 Attempt 3: bounded support persistence audit

## Status

This is the independent pre-execution review of the final authorized Cycle 5
candidate. The root engineer approved implementing guarded support persistence
and canonical solver-row order together after the frozen Attempt 2 audit. This
note does not authorize additional physical attempts or claim a test pass.
Implementation and focused-test inspection is complete, with no blocking
defect found after the incomplete-cluster fallback was made explicit. No
candidate variant has been executed by this review agent.

The measured reference remains
`7726c0f39c82afab04daab132de6cce87c437824`. Its six-cube column completes all
360 ticks, passes the SAT/floor/warm-match requirements, and first sleeps at
tick 194. The strict before-tick-150 sleep prerequisite still fails. The
[certified predicate replay](../../reports/cycle5-attempt2-sleep-report.md)
shows that physical upper-body velocities, not correction-rate or sleep-policy
errors, interrupt the quiet interval after tick 60. No sleep or solver parameter
change belongs in this candidate.

## Evidence for changing reduction

The [saved-pose manifold analysis](../../reports/cycle5-attempt2-manifold-analysis.json)
examines 555 adjacent-body pair poses from ticks 60–170. This is a read-only
analysis of frozen geometry, not a different dynamic run. Its outer-tick
nearest-anchor comparison is distinct from the engine's one-to-one substep
cache matcher.

- The mandatory deepest feature changes on 78 inspected transitions. Those
  transitions contain 134 of the 178 newly selected rows without a nearby
  prior selected row.
- Of 2,220 prior selected rows, 2,195 remain available in the fresh raw pool
  within the existing 5 mm anchor guard. Reduction nevertheless discards 153.
- The raw support hull can have more than four genuine vertices: one inspected
  clipped footprint has 13. The selected quad already reaches a median 100%
  of the maximum four-point area constrained to include the deepest point.
  Merely making the area search more exact is therefore not a sufficient
  explanation for the observed churn.
- Searching current hull candidates directly under the same anchor/normal
  guards retains 2,187 of the 2,195 available prior supports, including 145
  of the 153 discarded supports. It retains 88 of 92 discarded nonmandatory
  rows. Requiring current hull geometry therefore does not discard most of
  the useful persistence information. Choosing the nearest raw point first
  and rejecting it if interior would unnecessarily miss nearby hull aliases.

These observations motivate a bounded preference for continuing support. They
do not prove that contact churn alone causes every remaining speed excursion.
In particular, the sleep audit contains timer resets on ticks with 96/96 warm
matches; inherited motion or changes in force distribution can persist across
ticks.

## Primary-source context

Erin Catto's [Contact Manifolds presentation](https://box2d.org/files/ErinCatto_ContactManifolds_GDC2007.pdf)
describes consistency between steps, matching old and new contacts for warm
starting, retaining a small manifold, and discarding persistent contacts when
their anchors separate too far. That supports the engineering objective of
continuing valid support features. Voxics' candidate differs from an
incrementally accumulated geometric manifold: it rediscovers the entire current
raw pool once per substep and uses history only to choose among fresh rows.

The repository's supplied [Doc 02](../specs/02-physics.txt) explicitly limits
each normal cluster to four contacts and each body pair to eight. This review
therefore rejected a proposed fifth contact per bucket. The original cardinality
contract stays in force.

## Approved selection contract

### 1. Preserve the fresh reference

Run the existing raw admission, exact alias handling, priority classification,
normal buckets and fresh reduction. Its result supplies the reference support
polygon and allocated contact counts. A history-aware choice may change which
eligible fresh rows fill those slots; it may not add a slot.

The unchanged hard rules are:

1. Every penetrating bucket keeps its true deepest candidate, including the
   globally deepest contact. An interior deepest point remains mandatory.
2. Penetrating rows outrank separated rows. Near speculative rows retain their
   priority over rows admitted only by the swept margin.
3. The chosen bucket retains the fresh reference's cardinality and exact
   priority-class histogram. A lower class may not consume spare capacity while
   unique higher-class geometry remains unselected.
4. No bucket exceeds four rows and no pair exceeds eight. More than eight
   penetrating bucket minima still raises the existing explicit error.
5. Existing exact-alias rules and deterministic tie behavior remain intact.

### 2. Derive hints from the valid previous cohort

World may pass at most eight geometry hints from the immediately preceding
valid contact-cache cohort for the same pair and matching shape revisions.
The existing cache lifecycle remains authoritative: an active pair's vanished
or empty manifold cannot revive an older substep's contact. Untouched sleeping
contacts retain their existing lifecycle and must still qualify against fresh
geometry when queried again.

A hint is only an identity preference. It supplies no response point, depth,
normal or impulse to narrowphase. Match it to a current raw hull candidate
using the same contact kind, both local-anchor distances, and normal guard as
the velocity cache:

    rho = min(0.25 * pair_voxel_size, base_contact_margin)
    distance(current.local_a, previous.local_a) <= rho
    distance(current.local_b, previous.local_b) <= rho
    dot(current.normal, previous.normal) > 0.98

For the frozen column, rho is 5 mm. It is never enlarged to the swept discovery
margin. Use a deterministic one-to-one assignment: one old row cannot count
as several continued supports, and one fresh row cannot consume several hints.
Nonmandatory hints must map to current hull vertices. The current mandatory
deepest is always eligible even if interior.

### 3. Prefer continuity only within a declared geometry allowance

Only complete four-row, two-dimensional support groups are eligible. Groups
with fewer than four allocated rows retain the fresh result, whether they are
true point/line/triangle contacts or were truncated by the pair cap. This
conservative restriction preserves the existing three-row edge behavior and
does not guess whether a reduced slot count represents a complete cluster.

For an eligible support patch, form a bounded candidate set from
the mapped fresh hints and fresh reference rows. There are at most eight hints
and four reference rows per bucket; subset enumeration is consequently bounded
by 12 choose 4, before the mandatory-point, cardinality and class restrictions
reduce the work further. No exhaustive subset search over hundreds of raw
contacts is required.

Let A_ref and P_ref be the area and perimeter of the current reference support
polygon projected into the fixed normal-bucket selection plane. These are
selection-quality measurements, not the true contact intersection area. A
local origin is subtracted before rotation/projection to reduce cancellation
at large world coordinates. Actual response normals remain unchanged. Define the only allowed area
loss as

    area_allowance = P_ref * rho + pi * rho * rho.

Among admissible subsets that preserve the required support rank and satisfy

    A_candidate >= A_ref - area_allowance,

prefer the greatest number of continued supports returned by the existing
deterministic guarded correspondence rule, then greater area, then canonical
feature identity. Preserve the fresh reference if
it wins or if no historical alternative qualifies. Rank-deficient patches and
cases where the allowance is at least the whole reference area keep fresh
reduction; an area comparison cannot usefully constrain those cases.

The coefficients have a geometric interpretation: a convex polygon expanded
outward by rho gains edge strips of total area P*rho and rounded corners of
total area pi*rho^2. Here that expression is a **declared quality allowance**
tied to the already accepted correspondence radius. It is not a proof that
two candidate polygons have the same hull or lie within rho of one another.
Equal or nearby area alone cannot establish equal shape, support leverage,
center of pressure or collision coverage. Independent SAT remains necessary.

This tradeoff is explicit. The previous reducer already chose a limited support
approximation. The new preference may accept slightly less current support
area to avoid unnecessary feature replacement, but cannot hide that choice by
calling it an exact maximum-area solution.

The correspondence rule gives exact feature IDs precedence and greedily uses
each old/current row once. It is not a general maximum-cardinality bipartite
matching algorithm. The bounded subset comparison scores the whole pair while
changing one eligible bucket at a time; it does not claim a global combinatorial
optimum across all bucket choices.

### 4. Keep public priority order, stabilize solver order separately

The public reduced manifold continues to expose the established depth/priority
order. Capacity allocation and mandatory-depth tests must remain visible there.
After World matches and hydrates the current rows, sort the complete solver
constraints by their existing `ContactKey`, before any warm impulse is applied.
Each row carries its own geometry and copied impulse through that sort.

The same canonical sequence then drives warm application, velocity sweeps and
position sweeps. This removes changing deepest rank as a source of solver-row
permutations without reassigning any impulse to another contact. It adds no
iteration and changes no normal, separation, mass, friction or relaxation rule.

## State, memory and diagnostics review requirements

Hints must be temporary views or copies of existing canonical cache state,
never a new hidden historical manifold. All hint data influencing selection
already belongs in the captured cache/hash: pair/revisions, contact kind and
feature, both local anchors and normal. If implementation introduces any new
persistent decision state, it must be explicitly captured, reset and hashed;
the approved design requires none.

The raw discovery happens once. History matching, hull construction and subset
comparison use those already admitted rows; they are selection algebra, not a
second geometry pass. The narrowphase response still uses the fresh local SDF
or exact analytical plane, with unmodified raw anchors, normal and separation.

Report hint availability, guarded matches, accepted choices, quality rejection
and fallback cases, together with the named workspace allocation. Expected
fresh fallbacks are part of a complete algorithm, not unsupported silent
stubs. They must still be observable so a zero-effect implementation cannot
appear to have repaired coherence. History preference and actual velocity-cache
hits remain separate metrics; do not replace the all-row warm denominator.
The implementation's `manifold_history_degenerate_fallbacks` name covers three
explicit conditions: fewer than four rows, insufficient planar rank, or an
area allowance at least as large as the reference area. A three-row triangle
is not geometrically degenerate; it belongs to the first structural condition.

## Required independent checks

- Compare no-hint behavior against the unchanged fresh reducer, including
  selected geometry, order, cardinality and exact aliases.
- Force a tiny deepest-depth swap with continuing valid supports. Keep the
  true minimum while preserving eligible old support within the declared
  quality allowance; do not reuse a cached response point.
- Reject invalid revision, kind, normal or either-anchor correspondence.
  Exercise duplicate-hint/duplicate-row conflicts without double reuse.
- Protect priority histograms, all penetrating bucket minima, the global
  deepest point, both contact caps, and explicit nine-bucket overflow.
- Exercise fewer-than-four-row, point/line and allowance-greater-than-area fallbacks, as well as
  genuine area loss beyond the allowance. The fresh result must remain intact
  when history cannot qualify.
- Preserve archived tick-329 and tick-131 coverage, all existing components,
  exact reset/replay, one discovery per substep, and zero mid-solver geometry
  work. The six-cube deadline and all gate thresholds stay unchanged.

## Actual implementation review

The following source bytes were inspected before freeze or execution:

| File | SHA256 |
|---|---|
| `src/manifold.cpp` | `0139f5ab92baf7a75e4ec85e800e82267a4b9c73b7ea7ae09d98a64101f0ea2e` |
| `src/world.cpp` | `75fdf1a84f24707c980cd9169c0e13d861dc5d511ed2c6911c79a9180df31b50` |
| `include/voxics/collision.hpp` | `46346e849ad1fa403bbed431299a1d0759b0a56250434cf32e7f5c1742eeb042` |
| `include/voxics/world.hpp` | `1e59890ee6ebf6f1876e8ef3dba0085ee0a79fcc2481079511833436e570958d` |
| `src/collision.cpp` | `9c2c42968a1e131ca970aa787433b9b617b746a65fee032145d35345bd4a8e78` |
| `src/plane.cpp` | `1cf2551c81345c16e8d52b0f61fdafc1eca39b925bf5f5cd262e5ff112475b23` |
| `tests/test_cycle5_persistence.cpp` | `917bc6f6fd754cb578b8e9db4c395cbb53d87687d9550b771e11188ff76e7391` |

### Reduction and numerical bounds

The unchanged fresh reducer still runs first. The history helper reconstructs
its exact slots, per-bucket cardinality and class histogram, and fixes the
first reference row as mandatory. It rejects reference rows absent from the
current admitted candidate list. The explicit `count < 4` fallback now occurs
before projection or hint mapping, preserving both true triangles and pair-cap
truncations. This resolved the sole concrete eligibility gap found during
review.

Projection uses the fixed bucket direction and a subtracted local origin.
The hull's cross-product roundoff allowance is
`64 * epsilon * local_scale * local_scale`: an area-scale floating-point
allowance, not an added contact-distance threshold. Rank and area comparisons
use the same projection. Accepted loss is checked directly against
`P_ref*rho + pi*rho*rho`; the code adds no physical slack to that inequality.
Rank below two or budget at least the reference area preserves the fresh set.

Hull eligibility is established before a single global hint-to-raw matching
pass. Shared old/current ownership prevents one hint from being mapped into
two neighboring normal buckets. Distinct rows at an identical projected hull
coordinate remain eligible aliases, so the canonical coordinate owner cannot
hide a compatible fresh witness. The mapped set has at most eight rows;
adding the four reference rows cannot overflow the fixed 12-entry pool.
The separate whole-pair scoring array has at most eight times eight edges.
Candidate materialization retains the mandatory first row, class priority and
canonical remaining order, and copies only current admitted `Contact` records.

### World state and solver ordering

World creates the stack-local hint record from `solved_impulses`, filtering the
ordered pair and both current map revisions. The radius uses the base margin,
not the swept margin. All three discovery paths receive the same canonical-pair
history convention. The pointer cannot outlive its synchronous narrowphase
call. Cached separation is deliberately unused; the hint record sets it to
zero and the reducer obtains all response depth from fresh rows.

Complete hydrated constraint objects sort by existing `ContactKey` before any
warm impulse application. Their copied normal/tangent impulses remain attached
to their own geometry. Duplicate keys now fail before solving rather than at
later cache insertion. No existing cache lifecycle, numerical setting,
velocity/position equation, sleep condition or baseline/hash implementation
changes. All additional selection state is temporary.

History work counters are distinct from velocity-cache hits. The named workspace
metric includes the helper object, fixed work arrays and owned vector capacities
once in World memory accounting. Its header explicitly excludes input/raw
storage and allocator bookkeeping; it is not a complete process-memory claim.
The stack-local input hint record is not new persistent memory.

### Tests and execution boundary

The focused test uses independent gift-wrapping for footprint area/perimeter and
an exhaustive small bipartite matcher for its selected correspondence fixtures.
It checks depth-flip continuity, the true new deepest, current-only response
geometry, independently bounded area, input/history permutations, both anchor
guards, contact kind, normal threshold, base margin and malformed hints. It
also checks current hull eligibility including coordinate aliases, rejection
of a narrow old-support polygon, mandatory interior penetration, two-bucket
caps/classes, genuine three-row and pair-cap-truncated exact fallbacks, and a
single old row eligible in two neighboring normal buckets.

The test does not use the independent matcher to claim that production's greedy
matching is globally optimal. Its fixtures make the expected one-to-one result
independently checkable. The existing original component tests remain present,
including the nine-penetrating-bucket error and archived static poses. Make and
CMake add this test without removing another component.

**Audit conclusion: hold-ready for the root engineer's final candidate freeze.**
No blocking code defect remains in the inspected bytes. This is a static
implementation/test review; it is not an automated test pass, a measured
settling improvement, or permission to advance past Gate 1. The final frozen
candidate still must pass the unchanged six-cube prerequisite, component suite
and, only if eligible, the 216-body gate. This reviewer made no production
source edits and executed no candidate physics.
