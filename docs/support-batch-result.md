# Opt-in same-boundary toy support batch

The [four-module checkpoint](multimodule-isolation-result.md) showed
that the old single-source wrapper used up the native timestep after
handling one overloaded source. The new optional
`voxics::lab::stepToySupportBatch` takes a span of toy support models,
computes all decisions from the same pre-step world, stages the
supported disjoint native cuts, then advances native dynamics **once**.
Ordinary `World::step`, existing single-source/cached callers, replay
files, and default settings are unchanged.

## Actual result

Three copies of the same abstract toy token started with two paths.
At source boundary **20**, an authored A edit in each source removed
one voxel but released nothing. All surviving B links read load
**12**. In the **one** resulting native stock physics step:

| Source ID | B capacity | Stock world tick 21 |
|---|---:|---|
| 1 | 9 | B opens, appends child ID 4 (12 voxels), retains 8 static voxels |
| 2 | 9 | B opens, appends child ID 5 (12 voxels), retains 8 static voxels |
| 3 | 13 | B holds; 21 static voxels and the same native shape, no child |

The two children already have the same first-step gravity velocity,
not a one-frame head start for the lower source ID. Both match the
six-step free-fall oracle and sleep at world tick **134**. Their final
60 frames are exactly unchanged. Over the **240** measured ticks,
the returned graphs/reports, stock counters and full native state
hashes match an independent reference: explicitly apply the two
expected native B cuts, then call the ordinary World step only once.
Forward/reversed requests, native rollback and 1-vs-4 total workers
produce the same tape. This is the shared-boundary transaction the
previous staggered proof was missing, not full structural qualification.

## Scope and rejection rules

- Request 1–8 unique static voxel source IDs with valid existing toy
  metadata and spatially disjoint, nontouching native **axis-aligned
  bounds**. This intentionally rejects some safe shapes with
  overlapping boxes. Stock interactions of released objects occur
  after the common structural boundary, during its one ordinary step.
- All graphs are read from the same caller world before editing.
  Within a source, the old strictly-over-capacity selector is shared
  with the direct step. Between sources, canonical ascending IDs
  determine order and the source/child IDs in the receipt.
- All requested sources must have no queued native events, including
  healthy ones. This conservative preflight avoids silently
  changing a supposedly unchanged source in the same operation.
  Other native World events follow their existing rules.
- The lab copies native physical state, stages the full transaction,
  then commits only after the single stock step succeeds. Late failures
  cannot leave half-applied source edits or advance the caller tick.
  Checks include duplicate/invalid/nonstatic sources, overlapping and
  exactly touching boxes, queued events on both overloaded and healthy
  sources, a genuinely overloaded higher-ID unsupported two-anchor
  split after a valid lower-ID split, and a native stock error after
  staging both valid edits. The original body count, shape identities,
  full hash, boundary and baseline remain usable on rejection.
- This is uncached and copies staged Worlds, including the existing
  native cut copy path. It is a correctness-first opt-in path with
  bounded source requests, not an allocation or latency guarantee,
  broad concurrent editor, or general-purpose fracture solver.

## Reproduce

```sh
bash scripts/run_research_correctness.sh
build/research-correctness/test_gate2_support_batch steps.csv poses.csv rejections.csv
```

The CSVs distinguish the source boundary, pre-solver graph values,
canonical source/child IDs, post-step frame and source counts,
stock integration substeps and state hashes. The pose tape is the
native output and the third receipt records caller hashes retained
after rejected attempts. See the [frozen contract](support-batch-protocol.md).
