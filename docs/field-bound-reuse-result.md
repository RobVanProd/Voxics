# Exact child-bound reuse in the cold collision-field builder

The optional halo builder was rebuilding each exact signed field
using a near-first tree of exposed voxel-face rectangles. The
[broader corpus](field-corpus-result.md) showed that this cold work
was still expensive. Scratch instrumentation on this checkpoint
showed the holed and dense field-fill phases alone took roughly
92 and 90 ms on a pinned toy sample, separate from about 12 and
24 ms of projection preparation in that initial single phase
observation. These phase snapshots vary across runs; paired
uninstrumented totals below are the timing comparison.

## One exact change

The existing tree computes both child boxes' squared distance
bounds to choose near-first order. Its recursive call computes
that same lower bound again on entry. The new optional
`CollisionFieldBuild::ReuseHalosAndTreeBounds` keeps those two
values and tests them against the current best squared distance,
without recomputing them. It still:

- visits the left child first when squared bounds are equal;
- applies the original `>= best` rejection predicate;
- tests the later child's cached bound against **the updated
  best after the near child**, not against a stale best;
- uses the same tree, exposed rectangle arithmetic, leaf order,
  clamp, sign, quantization and field byte layout.

Both the default **reference** and previous **halo-only** construction
remain reachable. No rollback/world cache, collision rule, default
caller, rendering, replay format or historical gate was changed.

## Cold shape timings and exact work

Twelve alternating timed pairs per shape, one pinned cloud CPU and
warm code/allocator but newly built fields. Comparison is against
**halo-only** reuse, not the older mode that also recomputed halo
samples.

| Shape | Halo-only median → with bounds | Median paired reduction |
|---|---:|---:|
| Isolated voxel (no internal tree children) | 2.81 → 2.82 ms | No meaningful change |
| Four separate padded islands | 36.16 → 27.81 ms | 23.8% |
| Jagged | 83.88 → 61.37 ms | 26.6% |
| Holed | 109.22 → 78.13 ms | **28.0%** |
| Dense multi-brick | 89.93 → 64.90 ms | **27.7%** |

The empty control has zero tree work, so no relative timing claim is
made. Independent scratch counting measured these exact changes:

| Shape | Child box tests avoided | Box tests, including root | Exposed rectangle tests (unchanged) |
|---|---:|---:|---:|
| Holed | 8,475,694 | 17,343,644 → 8,867,950 | 3,306,355 |
| Dense | 6,665,890 | 13,683,204 → 7,017,314 | 3,506,021 |

Distance query counts and box-order calculations were unchanged.
Only duplicate child-entry evaluations were removed; actual geometry
and all signed bytes and projection certificates stayed identical.
The new search needs no extra retained storage.

## Native fracture and remaining limit

A separate CPU-pinned real-batch comparison used 24 alternating
pairs per release count. Against halo-only, the median **one**
release took **14.94 → 13.06 ms** (11.9% paired median reduction);
the median **two** releases took **30.67 → 26.21 ms** (14.4%
paired reduction). The double-release P95 did **not** improve in
this small sample (33.87 → 36.97 ms). No improvement is claimed
for the no-release control, production frame times or tail latency.
Both paths have the exact same native hashes, child decisions and
one stock step per batch.

The prior six-shape corpus, all 9,062 signed/exposed queries and
raw halo/certificate comparisons stayed exact for all three
construction policies. Both optional policies match the original
native 240-step fracture tape under reset, reverse order, one/four
workers and staged failure. Previous default/legacy, cached,
single-source, shared-world and native batch raw receipts match
byte for byte.

Cold field construction remains the next measured limitation,
even after eliminating the duplicate work (about 65–78 ms on
the denser toy shapes here). Before chasing further tuning,
measure actual field and certificate invalidation under a sequence
of real in-game edits. This experiment changes no historical Gate
1 threshold or default.

## Reproduce

```sh
bash scripts/run_research_correctness.sh
build/research-correctness/test_field_reuse_corpus corpus.csv
taskset -c 2 build/research-correctness/test_field_reuse_corpus --profile-bounds paired.csv 12
```

Use an available CPU number for the optional pin. The existing
`--profile` comparison remains reference versus halo-only. To
explicitly use the added builder for a toy support batch:

```cpp
auto result = voxics::lab::stepToySupportBatch(
    world, sources, voxics::CollisionFieldBuild::ReuseHalosAndTreeBounds);
```

[Pre-code frozen protocol](field-bound-reuse-protocol.md).
