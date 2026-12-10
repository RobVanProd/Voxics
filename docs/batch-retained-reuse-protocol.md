# Frozen multi-source retained-field reuse integration

Public base 101f9db70265424ed4dec7fc3d6bada2b5257b38, identical
local tree df80e24b09be9a8f7b109d8fb0ab04e27712bdb3. Only abstract
voxel game pieces. Keep the verified shared pre-step graph, supported
request bounds/rejections, engine field predicate, rollback journals,
native stock step and deterministic handoff.

## Ownership and schedule

Expose a separate opt-in field schedule on the existing native batch
entry. As in the old independent-field policy, prepare all cut maps and
canonical job slots on the submitting thread inside the existing
transaction. Capture each retained job's *own old immutable current
field* while reading the shared pre-step source and record all of that
source's actual retained removals. Use the single-cut path's same helper
and conservative predicate. Do not share old fields across sources, reuse
detached bytes, repeat graph validation in workers, or add a new World
copy. Keep a lifetime owner until the synchronous dispatcher drains.
The jobs only mutate their private maps/output slots. Rebuild if old
field, arithmetic or influence is unsuitable. The new mode composes with
parallel-across-fields only; there are no inside-field dispatches or
nested workers. Apply and assign IDs serially, then advance stock dynamics
once. Existing schedules, defaults, CLI grammar and outputs are unchanged.

## Frozen fixture and receipts

Use two disjoint same-sized rooted toy slabs (24 by 6 by 24, strictly
within the existing 4,096-cell graph cap), each with a 12-cell movable
token and two marked connectors. Each slab has one different far-side
notch, so equal dimensions/revisions cannot disguise using the other
source's field. A third untouched strong toy control holds. Starting
at the same native tick, a previous authored cut removes each weak
source's first connector. The existing graph must select both second
connectors from the same unchanged pre-step boundary. Compare:
1. Both pre-step fields compatible.
2. One pre-step field built under directed rounding (force the established
   incompatibility fallback for that source, not merely no measured gain).
The scale, capacities, poses, arity and worker counts are fixed, not tuned.

Require, for each source, exact packed bytes/masks, raw signed fields,
surface/projection certificates, mass/inertia/pose, graph loads, stock
step count, canonical child IDs and final state, with reversed request
order and rollback/replay at one and four total workers. Prove the mixed
case copies for the eligible source but not the incompatible source,
and no detached job copies either way. Negative duplicate/preflight,
and a late stock-step failure after both prepared/applied fractures,
must leave old hashes, shape owners and tick unchanged; clean retry must
match. Preserve every old tape and existing CLI route. Four-worker
probes may inject a job error only in scratch, and must drain before
the caller advances if checked.

Collect a pre-code reference, then at least 12 post-warmup alternating
pairs of both cases under the same four allowed CPUs and exact existing
halo/tree builder. Record old owners/copy counts, distance work and
observed whole-batch timing distribution without instrumentation in that
clock. Qualify the integration only if actual two-source reuse and mixed
fallback are both observed with exact outcomes; do not infer a global
frame rate or tail guarantee. If it needs more transactions, copying
old field storage, or broad cache/worker changes, stop with evidence.
At most three substantive fixes per failure.
