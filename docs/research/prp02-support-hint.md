# R6A: can yesterday’s support tell us where to search?

[Replay](../../reports/gate1-columns/support_hint.cpp) ·
[Checker](../../reports/gate1-columns/support_hint.py) ·
[Receipt](../../reports/prp02/r6a-support-hint.json)

## The distinction

A high warm-start hit rate counts successful *row* matches. A
single new extreme can invalidate reuse of an entire *pair*'s
contact set. To separate those effects from drift or stale
velocities, grant each proposed selector freshly evaluated
contacts at every source feature it chooses. Use the original
poses, untouched dynamic witness list, and exact R4B history and
reducer. Do not feed any output into a World or another query.
An eligible subset of admitted rows is a work **proxy**, not a
timing estimate or a count of potentially skipped field probes.

The dynamic scene has .1 m voxels on each 5³ chunk. Recover a
feature's fixed local center from its ID: x-fast, 11 samples per
side on the doubled lattice. For a sliding patch this is the face
center, *not* the impact point. A direction bit determines which
endpoint supplied the sample. Check that each current witness is
on its source feature to 1e−12 m for identification only.

* **Previous:** retain the full feature IDs from the cache, including
  direction and patch flags. On a cold pair run the whole search.
* **Radius:** use the prior local anchors on the feature's source
  endpoint, allowing a reverse sweep even if the cached witness
  came from the other direction. Keep features within the stated
  Chebyshev (maximum-axis) radius of any old anchor. Again keep
  everything on a cold pair. No current solved contact is used
  to decide the incoming search mask.
* **Current IDs:** an impossible foresight control. Pass only the
  already selected features to the original reducer, preserving
  raw order. A changed output here means the same final features
  can require **other** witnesses to recover their selection or order.
* **Perfect fallback:** an additional impossible control. For every
  mismatch, replace that call’s cost with full work, granting a free
  and infallible decision before starting. It is not a proposed test.
* **Guards:** the copy run must reproduce every call. On any
  penetrating pair, remove all equal minima of the first deepest
  bucket, rerun and require a change and reduced depth there.
  Keep identical full-pool counters, priority and normal bucket rules.
  A lost bucket was penetrating before and has no penetrating
  replacement. Shallower retains a negative replacement at smaller
  depth. Lost depth is from the selected **solver** distances, not
  independent voxel overlap.

## Reproduce

Use the pinned [R5A](prp02-cost.md) tapes. The compiled program
includes the original reducer, not World or the accelerated
R5L code.

```bash
mkdir -p build/r6a
python3 reports/gate1-columns/support_hint.py build/r5/export build/r6a >build/r6a/results.json
sha256sum build/r6a/results.json
```

## Decision

**Reject prior locality alone.** On 52,337 dynamic calls there
were 46,722 warm pairs, but they selected 19,066 feature IDs
absent from their respective histories. Across the 49,460 calls
with a penetrating support, the adverse control broke every one
as intended. All 52,337 full-copy replays matched. No causal
option cleared both the no-mismatch and ≥70% work-reduction bars.

| Filter | Ordered changes | Geometry changes | Buckets lost | Shallower | Worst lost depth (mm) |
|:--|--:|--:|--:|--:|--:|
| Current IDs (oracle) | 18,574 | 0 | 0 | 0 | 0 |
| Previous IDs | 26,362 | 11,188 | 91 | 3,866 | 18.541 |
| Radius .5 | 15,141 | 8,952 | 34 | 2,882 | 15.908 |
| Radius 1 | 7,707 | 5,401 | 19 | 1,868 | 14.474 |
| Radius 1.5 | 3,357 | 2,627 | 10 | 1,049 | 10.402 |
| Radius 2 | 1,219 | 1,106 | 7 | 525 | 10.095 |
| Radius 3 | 384 | 373 | 1 | 198 | 6.285 |
| Radius 5 | 0 | 0 | 0 | 0 | 0 |

The largest previous-ID loss was at tick 29 substep 0 for
bodies 65 and 101. A **three-voxel radius** still lost 6.285 mm
at tick 34 substep 3 (127/163) while admitting 98.95% of the
entire raw pool. The point of the current-ID control was to
explain a surprise: all 18,574 differences were *permutations*
of the exact same words. The ordered API still differs. For
the previous-ID selector, only 14,983 of 26,362 changes were
permutations. A different order cannot explain the missing
geometry or the depth losses.

**Crowded window, ticks 36–65:** share of 2,629,554 admitted raw
witnesses that each selector would keep. The third and fourth
columns grant free, perfect foresight to revert mismatches to a
full search. The final column grants an additional relaxation for
diagnosis only: ignore a pure permutation. All values are shares
*retained*, not savings or measured CPU costs.

| Filter | Direct | Perfect fallback | Also ignore permutations |
|:--|--:|--:|--:|
| Current IDs (oracle) | 3.27% | 39.38% | 3.27% |
| Previous IDs | 3.31% | 60.31% | 34.45% |
| Radius .5 | 19.86% | 47.76% | 40.03% |
| Radius 1 | 43.92% | 54.04% | 51.97% |
| Radius 1.5 | 76.61% | 78.45% | 78.31% |
| Radius 2 | 88.97% | 89.58% | 89.57% |
| Radius 3 | 98.52% | 98.63% | 98.63% |
| Radius 5 | 100% | 100% | 100% |

Even the best of these **causal masks** with free fallback and
order relaxation retains 34.45%, not ≤30%. This is a result for
these fixed masks, not a lower bound on every possible predictor.
A better method needs information from *current* geometry beyond
just proximity to prior contacts.
