# Cycle 5: contact identity and warm-start audit

## Scope and frozen evidence

This audit began on checkpoint `d1c8d621c9b26a533be0555c1477178060b741dc`.
Its engine is the unchanged final Cycle 4 engine
`b7853470860729a88fc20f7ca617a00122eb5614`. The user authorized at most three
new physical candidates for contact coherence. This note describes the first
candidate's cache contract; it does not claim that the candidate passes.

The zero-percent observation has a narrower meaning than a completely dead
warm start. Re-summing `reports/cycle4-final-regular-ticks.csv` gives:

| Frozen final six-cube observation | Count / ratio |
|---|---:|
| Internal rows generated across substeps | 50,655 |
| Internal exact-key warm matches | 30,341 |
| Internal matches / all generated rows | 59.8973448% |
| Fresh post-tick optimized witnesses | 2,842 |
| Optimized witnesses with the previous tick's exact feature ID | 0 |
| All fresh post-tick rows | 12,975 |
| All fresh post-tick exact-ID reuse | 60.7475915% |

The observer queried fresh contacts outside `World::step` and did not feed
them back to the solver. Its optimized-witness match count is therefore not
the solver's per-substep cache statistic. The prior Attempt 1 audit's 60.261%
internal rate is from a different run, before the final false-wake repair.

## Source findings

`collision.cpp` formerly encoded optimized witnesses by hashing their patch ID
and all three exact floating-point position bit patterns. A continuous slide
on the same source face changed that identity. Fixed lattice samples already
used stable coordinate IDs.

`World::ContactKey` partitions impulses by ordered body pair, both shape
revisions, feature ID and contact kind. The old hydration step also required
`dot(old_normal, new_normal) > .98`. These checks were useful but incomplete:
the cache did not retain either local contact anchor. A stable source key could
therefore query another target point and retain an impulse based on normal
agreement alone.

The temporary `solved_impulses` map began with the previous tick's cache and
accumulated entries after every substep. Rows that vanished from a discovered
manifold were not removed until the outer tick ended. A row returning within
that tick could reuse an older solve, rather than the immediately preceding
discovery. This is a lifetime defect separate from optimized-ID churn.

The velocity solver already applies the cached impulse once per substep and
clamps the accumulated normal impulse. The timestep remains fixed, so this
candidate does not rescale impulse units. Tangential impulses remain projected
into the new tangent plane and clamped to the existing Coulomb disk. Position
correction has no warm-started multiplier.

## First candidate contract

### Stable generator identities

The collision change uses the fixed source patch's lattice face-center ID for
an optimized witness, tagged with bit 62. Bit 63 continues to distinguish the
query direction. Existing lattice-sample IDs are unchanged. A patch key is a
candidate identity, not permission to reuse an arbitrary impulse from that
patch. Every exact identity must pass the geometric guards below.

### Guarded correspondence

Match only rows from the same ordered pair, unchanged shape revisions, and
the same collision representation. Require all of:

- Fresh contact separation at most the pair's ordinary base margin. A point
  far above a parallel face can project to identical local anchors; it must
  not inherit a resting support impulse through that coincidence.
- Normal agreement strictly greater than `.98`, preserving the prior rule.
- Both source and target local-anchor displacements at most
  `min(0.25 * smaller_voxel_edge, base_contact_margin)`.

For the frozen 100 mm voxels and 5 mm base margin, the matching distance is
exactly **5 mm**. The quarter-voxel ceiling prevents larger user margins from
turning this into whole-voxel identity reuse. This is a declared cache-validity
distance. It does not alter SDF distance, contact admission, solver slop, the
independent SAT budget, or the sleeping thresholds. A candidate failing the
requested hit rate must be reported as failing; this distance must not be
expanded after a run without recording another physical candidate.

At most eight old and eight new rows form a small eligible correspondence
list. Sort eligible old/new edges by:

1. Exact source identity before geometric fallback.
2. Sum of the two squared local-anchor displacements.
3. Normal difference, old feature ID, new feature ID, then remaining index ties.

Consume each old row and each new row at most once. This deterministic greedy
matching favors physical source identity and nearby anchors; it does not
promise maximum-cardinality matching in ambiguous configurations. A matching
conflict remains a counted cold row. One previous support impulse can never
be copied to several newly selected contacts.

### Immediate cohorts and final retention

After a velocity solve, replace the active cache cohort with that discovery's
solved rows within the base margin. Do not append them to earlier active
cohorts. Clear a pair that disappeared, produced an empty queried manifold,
or lost all retained rows. Preserve only unchanged sleeping pairs that were
not queried. Revision checks still apply, and `cutVoxel` clears affected keys.

The final retained rows already hold the last substep's solved impulses.
Retaining their final algebraic anchors must not run correspondence again or
apply another impulse. Cache local anchors enter canonical state hashing and
the existing baseline copy/reset path; no external state or untracked counter
is introduced.

## Measurement contract

The Cycle 5 six-cube warm-start gate is the ratio of **sums**,
`sum(warm_hits) / sum(total_contact_rows) > 0.90`, across the complete diagnostic.
The denominator includes initially cold, newly appearing, and speculative rows.
It is not a pair-cache hit rate, an average of frame percentages, or a selected
quiet-window statistic. Sleeping ticks with no solver rows do not manufacture
extra matches. Subset and quiet-window rates may be reported separately.

`warm_exact_hits` and `warm_geometric_hits` partition actual matched rows.
`dynamic_contact_rows` and `optimized_contact_rows` supply denominators for
`warm_dynamic_hits` and `warm_optimized_hits`. `warm_positive_impulse_hits` and
`warm_normal_impulse_sum` distinguish a valid zero-impulse identity match from
reuse of prior normal support force. A zero-impulse row can be a real cache
match, but it must not be described as reused support force.

Every unmatched row receives one exclusive diagnostic reason: separated,
missing pair, changed revision, changed kind, normal disagreement, anchor
drift, or one-to-one conflict. Runtime accounting requires total hits plus
these cold counts to equal all generated rows. Accepted maximum anchor
displacement is measured in metres.

## Focused regressions and remaining qualification

`tests/test_cycle5_cache.cpp` exercises the production matcher directly through
a narrow test friend. It checks both anchor guards even with an unchanged ID,
normal/representation/revision/pair rejection, one-to-one consumption, exact
identity priority and deterministic ties. It also checks cache-anchor hashing,
snapshot/reset replay, invalidation after an edit or contact loss, a queried
empty finite-floor manifold, zero-impulse accounting, and preservation of an
unqueried sleeping support. Zero-gravity unit cases isolate cache lifetime;
they do not replace the unchanged falling six-cube diagnostic.

The full six-cube run must independently demonstrate less than 15 mm maximum
SAT overlap, all six sleeping before 2.5 s, the all-row match rate above 90%,
and deterministic reset/replay. The existing component suite and archived
tick-329/tick-131 geometry regressions remain required. None of these outcomes
can be inferred from stable IDs alone. No 216-body result is claimed here.

## Primary sources

- Erin Catto, [Contact Manifolds, GDC 2007](https://box2d.org/files/ErinCatto_ContactManifolds_GDC2007.pdf),
  manifold persistence: track points in each body's frame, dismiss contacts
  after excessive separation, and consider feature IDs. This motivates the
  two-anchor guard; it does not prescribe this engine's numerical threshold.
- [Box2D dynamics documentation](https://box2d.org/doc_version_2_4/md__e_1_2github_2box2d__24_2docs_2dynamics.html),
  contact IDs: geometric feature indices identify points whose impulses can be
  reused across steps. A body-pair identity alone is insufficient.
- Erin Catto, [Solver2D](https://box2d.org/posts/2024/02/solver2d/),
  accumulated velocity impulses, warm starting, local contact anchors and
  separate NGS position correction. These are consistency checks for the
  existing solver, not an instruction to change solver parameters this cycle.
- [Box2D contact-point data](https://box2d.org/documentation/group__collision.html)
  distinguishes persistence from actual normal impulse, including speculative
  points. That distinction informs the separate match and positive-impulse
  telemetry above.

The exact correspondence rule and its 5 mm frozen-fixture domain are this
candidate's explicit engineering choice, not a theorem supplied by those
references. The measured diagnostic decides whether they are sufficient.
