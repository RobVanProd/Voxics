# Frozen test: retain already calculated distance-tree bounds

Base `1b6df88d3a50539724879d528b22ea359bae9ef6`. Scope is the
cold signed-field builder for fictional voxel game geometry. The
existing exposed-face rectangle tree is already a conservative
closest-distance search, not an all-pairs or raster approximation.
Read-only profiling must separate graph/tree build, face/box distance
work and the unchanged projection preparation. No new scene or
production/timing-gate claim.

## Candidate and exactness

The original visit calculates each child box's squared lower bound
to select the near child, then recursively recalculates the same
child's lower bound at entry. Try reusing those already calculated
bounds: apply the original `>= best` rejection to the stored value,
checking the later child only after the earlier updated the best
distance. Preserve the `dl <= dr` tie winner, the same leaf rectangle
arithmetic and iteration order, clamp/sign/quantization and every
stored field byte. Do not change tree partitioning, field radius,
certificates, gates, or default construction. The original mode
and existing opt-in halo-only mode must remain reachable. Do not
combine this with coarsening, approximations or side-effect caches.

- All six existing independent corpus shapes must have identical
  entire signed fields, surfaces, certificates, memory envelope
  and exact public queries (including signed seam probes). In the
  same native fracture tests retain exact state and decisions in the
  old and added mode across 240 steps, reversals, reset, workers
  1/4, and late failure atomicity. Old native/default/replay receipts
  must remain byte-identical. No body or optional fallback may skip
  a native step.
- Scratch-only counts must distinguish root/recursive entry bound
  checks, ordering bound checks, actual exposed rectangle evaluations,
  and field-node distance calls. The halo-only and added mode are
  expected to execute identical distance queries and leaf work.
  The only intended numerical work reduction is avoiding recalculation
  of child box bounds and calling already-pruned children.

## Performance measurement

Use the exact existing masks (empty, isolated, separated, jagged,
holed and dense) and existing 22-cell no/single/double native batch
anchor. Time paired uninstrumented cold shape construction (at
least 12 measured pairs per shape, warmed allocator/code, allowed
CPU pin, single caller worker), and paired native release after
warmup if the candidate passes exactness. Count separately in
instrumented copies; don't pass counting overhead off as timings.
Compare candidate to **halo-only**, not to baseline that recomputes
every halo. Preserve reference readings as a check. Retain exact
settings, source, raw rows and median/P95/pair differences.
Predeclared useful bar: at least 10% paired median reduction on both
dense and holed workload, plus the real reduced bound-evaluation
count and all exact checks. Do not claim a relative improvement on
the zero-work empty case. If it does not clear the bar within three
justified candidates, leave it off and report the actual limit.
