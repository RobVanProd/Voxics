# Frozen quiet-step cache protocol

Base `63f871d1453e49a7af2dc8648eabe1fbaaf3d2a0`. The opt-in toy
support controller currently rebuilds its graph twice through
connectivity analysis and once through scalar equilibrium for every
fixed tick, even on unchanged static input. Optimize that redundant
work only if measured. Do not change real split/absorption ordering,
node arithmetic, default/legacy behavior, acceptance, workflows,
production source, or the native fixed-step path.

## Pre-code Dot Cloud baseline

The existing 22-voxel sample, one worker and 32 repetitions of an
80-tick trial, had the following median/p95 service durations. The
structural wrapper is the enclosing steady-clock span minus native
`StepMetrics::tick_ms`; it includes real splitting on edit rows.
These are microbenchmarks on a shared cloud host, not production
latency promises. Counts are the decision criterion.

| Phase | Samples | Median µs | P95 µs |
|---|---:|---:|---:|
| Direct unchanged graph inspection | 2560 | 3.225 | 4.496 |
| Quiet structural wrapper, both supports | 1280 | 3.745 | 4.127 |
| Quiet stock physics step, both supports | 1280 | 2.644 | 3.014 |
| Manual native shape/split operation | 32 | 21585.802 | 23023.805 |
| Automatic graph + native split, structural wrapper | 32 | 30600.635 | 31809.47 |
| First structural wrapper after the automatic split | 32 | 10.375 | 11.507 |

A meaningful quiet optimization must skip the inspector, not just
make a copy of new analysis. Keep the full uncached path runnable
and use cache only with explicit caller selection.

## Frozen work and exact acceptance

- In the published 240-step cascade, comparing to the original
  controller, rebuild at source ticks **0, 24, 25, 26**, and reuse
  on the other **236** boundaries. Boundary 24 follows manual A and
  changes native B; boundary 25 must see C freshly at 18 and open it;
  boundary 26 sees the now independent spare only. Stronger and no-edit
  controls must use **2 + 238** and **1 + 239** rebuilds and hits.
  The same counts repeat on native rollback with the *same cache
  object*, at 1 and 4 workers. Every graph, decision, action timing,
  moving pose and state hash must match.
- Resolve/read current source ID, exact immutable collision shape
  ownership plus matching native map revision, source type/static
  status, gravity and source orientation, all model metadata, the
  standard rounding mode and the normal next native tick. Revision
  alone is not an identity: a reset restores it, and alternate edits
  can recreate the same revision. Do not hash the voxel body every
  quiet step or put cache keys/counters in the physical state.
- Authored, automatic and queued voxel changes must invalidate (queued
  operations run in the unchanged stock phase; the following graph
  observes them). Direct stock edits, changed model coefficients or
  anchors, gravity/world substitution and rollback/resume with
  equal revisions must be tested. Bad metadata still fails before
  advancing. Preserve stock error behavior where applicable.
- Existing version-one staged-wall JSONL, help and default support
  receipts remain byte-identical to the pre-code run. An explicit
  optional cache switch on the support replay must also produce
  byte-identical weak/strong/held JSONL, including rollback at
  1 and 4 workers. Legacy profiles retain their existing behavior and
  never opt in implicitly. A fresh default CMake build must not
  include the optional cache. No Gate 1 or Gate 2 requalification.
