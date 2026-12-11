# Automatic isolated floor support with a World-owned continuation

**Research result.** The first fully automatic scratch variant meets the original
translated-slab and wider regression checks. It fails a larger translation
added as a holdout, so do not promote it. This archive changes no maintained
engine source.

## Intervention and ownership

One place to consider a different support manifold is a loss of coverage after
a previously fully loaded one: the last revision-matching floor manifold had
four positive impulses, and this substep discovers exactly three penetrating
plane corners. The raw conservative query graph must have no voxel-neighbor
edge, not merely no surviving dynamic contact row. The stock shadow must also
predict a crossing by an omitted near corner. At that boundary, compare the
physical alternatives from the original pre-solve state; keep all three real
penetrating rows and choose one real near row by worst predicted floor gap
under unchanged solver passes. The live solver runs once. No extra geometry
query is performed. The diagnostic preflight works after stock cache hydration,
so discovery-row telemetry for a replacement is not a measurement of
the candidate's final rows. This is not a timing or performance claim.

Admission starts a World-owned floor epoch keyed by voxel and plane revisions.
Subsequent floor reductions use a body-relative footprint. Epoch changes are
staged in sorted World state, included in physical state hashes when present,
and captured/restored with the normal baseline. A rejected out-of-bounds cut
preserved an active epoch and the exact hash. A valid local cut and an external
impulse invalidated the active branch, and resetting that branch restored the
epoch. Copy and replay from an active baseline matched all 240 ticks at both
worker counts. These are direct edit/impulse and snapshot tests, not a complete
audit of dynamic contacts or hinge/wall orientations.

## Original tests and controls

| Check | Result |
|---|---|
| Tall slab, origin / body translated / body and plane translated | All sleep at tick 351; all peak at 0.105701 mm |
| Rebasing the original translations | Maximum absolute component difference 5.69e-15; limit 2e-10 |
| Both large fixtures | Both slabs sleep at tick 371 |
| Compact and flat controls | Stock trace preserved |
| Original toy trace comparisons | Seven scenarios, four trace types each, exact at 1/4 workers |
| Original 216-body pile at 1 and 4 workers | All 360 physical hashes match stock; exact reset/replay |
| Original 216-body independent checks | 210/216 asleep at 5 and 6 seconds; SAT 26.870541 mm, floor 6.022347 mm |

No isolated intervention fired in the frozen pile. The original strict
all-sleep/25 mm/timing gate remains unqualified. The preflight alone (without
a relative epoch) did settle the original slabs, but it first exceeded the
translation tolerance at tick 158 and later diverged by 0.013896 in one
angular-velocity component. The epoch is not an optional cleanup.

## Expanded holdout: nine matched, one failed

The same isolated slab was run at five tangential translations, both with the
plane's origin stationary and with the plane origin moved alongside. Nine of
ten runs match the origin run within 2.31e-13 across 580 ticks. The case at
(+123.25, −109.5) m with the floor origin fixed diverges at tick 154, sleeps at
228 instead of 351, and has 0.06227 mm peak floor overlap. A better overlap in
a different trajectory is not translation-invariance evidence.

The stock shadow missed the intervention there: at the preceding substep its
four prior features and loads exactly match origin, but at the pivot stock
selects near feature 0 rather than 162. It no longer predicts that an omitted
near corner crosses, even though the same three penetrating raw rows are
available. Toggling this late gate with spatial coordinates, feature IDs, or a
fitted threshold would be the wrong fix. A follow-up should derive admission
and candidate ranking from a translation-normalized representation before
the selection becomes branch dependent, or make local-coordinate selection
translation invariant in the stock path without damaging pile behavior.

Reproduce with [run.sh](../reports/plane-support-epoch/run.sh).
[Original test summary](../reports/plane-support-epoch/result.json) and
[expanded translation census](../reports/plane-support-epoch/translation-census.csv).

## Successor trials

The next variant removed the absolute-coordinate stock shadow from the
admission decision. It enters on the same isolated, previously four-loaded
support transition, then chooses the best mechanically admissible candidate
in relative space. This fixed the distant stationary-plane case without
naming a position, timestep, or feature. An additional endpoint-order test
then showed that the relative reducer treated plane-first and plane-second
pairs differently. The final variant gives both endpoint orders the same
plane-first reduction view and maps every selected row back to its original
stored anchors. There is no extra narrowphase discovery and no redistribution
or clipping outside the original solver.

The final matrix covers five translations, plane origin held or moved, and
both insertion orders: all 20 runs sleep at tick 351. Peak overlap is 0.105701 mm
in each, and the worst component difference across their 580-tick trajectories
is 2.31e-13. The hand-checked distant fixed-plane stock path has lower peak
overlap (0.06227 mm), but is not invariant; do not describe the result as an
improvement over every individual stock pose. The invariant path clears the
original 0.13314 mm frozen small-case ceiling. The controls and original wide
gate are assessed separately.

The research prototype still constructs alternate rows after stock hydration
and copies Body objects. These are explicit next integration boundaries:
assemble/cost-account before live hydration, avoid copying maps, and prove
epoch exit/re-entry across actual competing dynamic supports and native
fragment transactions as well as direct voxel edit/impulse. Quantify performance
and preservation of the archived route before adopting it. No default or
production behavior changed.

[Final translation census](../reports/plane-support-epoch/final-translation-census.csv).
The census columns are floor-first, X and Z offsets, whether the plane moved,
reference/candidate sleep ticks, minimum floor gap in metres, full/post-event
component drift, and first out-of-tolerance frame (0 means none).

The final endpoint-canonical variant experimentally preserves all 360 frozen
wide hashes with either one or four workers and exact internal reset/replay.
It makes no admission in the archived pile and leaves both compact/flat
control traces unchanged. Both large slabs still sleep at tick 371. All
43 opt-in component tests pass without diagnostic stderr, and the final
active-baseline lifecycle test passes at both worker counts. The check covers
research-fixture settling, not the historical strict pile gate or gameplay
readiness. No performance claim from the shared sandbox.

[Final gate checks](../reports/plane-support-epoch/final-summary.json) and
[active-baseline check](../reports/plane-support-epoch/lifecycle.txt).

A follow-on dynamic test starts from an actual active settling epoch and adds
a second moving voxel prop. The hit case exits the epoch at tick 174, before
the first positive dynamic contact impulse at tick 175. The offset control
retains the epoch for the 120-tick observation and generates no dynamic
impulse. Both hit and miss have exact 120-tick reset/replay and cross-worker
parity at one and four workers. This covers epoch exit on a competing prop,
not later re-entry, concurrent edit races, or an entire rubble cascade.
[Dynamic test trace](../reports/plane-support-epoch/dynamic-exit.csv);
columns: workers, miss flag, first exit, first impulse, exact replay ticks,
with 0 indicating no event.
