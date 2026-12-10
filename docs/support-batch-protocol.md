# Frozen acceptance: one native structural boundary for several toy sources

Base `d4acc167bd85ecf7e4d5c05970509f76681cbf40`. Add one opt-in
public lab entry, not a production scene or new solver. Existing
single-source and cached callers, defaults, replay formats, workflows,
and native World rules remain unchanged. All geometry and parameters
are the same fictional 22-cell toy puzzle, not built structures.

## Contract

- Accept 1–8 static voxel requests with unique native source IDs and
  nonintersecting, nontouching world-space source bounds. The box rule
  is conservative: a rejected pair is not a claim of true voxel
  overlap. Only the requested pieces' ownership/update scopes are
  checked; normal subsequent stock contacts are allowed.
- All graph reads and opening choices come from the same untouched
  boundary. Retain the existing strictly over-capacity rule and
  deterministic canonical tie-break within each source. Order reports,
  edit application, and assigned child IDs by ascending native source
  ID, regardless of caller order.
- Prevalidate the complete set/model inputs. Attempt native edits and
  exactly one stock World step on a single staged transaction, publishing
  the world only if all succeed. Reuse native split restrictions: e.g.
  a queued event on a source that would open rejects that native
  action. Report failures with an unchanged caller's world, tick,
  body count, shapes, baseline and queued events. No batch cache in
  this first proof and no hidden retries or per-source physics steps.

## Positive oracle

Two weak copies and one stronger copy at separated X origins 0, 4, 8.
After native tick 20, provide one authored A edit to each. It removes
A without releasing a body, leaving 21 static cells and one B path
at load 12. For weak B capacity 9, both native B openings and both
12-cell fragments must appear in native world tick 21. The stronger
capacity 13 holds at 21 static cells and its map is unchanged after A.
Both weak retained sources become 8 static cells; exactly two new
native body IDs, in sorted source order. The batch returns the
pre-edit-by-solver graph even though its native receipt is post-step.

No hidden extra integration: the reported source boundary is 20,
native tick becomes 21 exactly, geometry refreshes are the stock
configured substeps, and *both* newly released centers/velocities
match the independent semi-implicit gravity oracle for the first
six released world frames. At 240 measured steps both pieces must
be sleeping and hold exact poses throughout the final 60. Finite
state and packed occupancy stay intact. Match whole-world hashes
and reports to a separate known native reference: explicitly apply
the two expected B cuts in sorted order, then call World::step
once. Match forward/reverse request order, in-process native reset,
and 1-vs-4 workers.

## Negative and compatibility checks

Empty, too many, duplicate IDs, bad late model metadata, overlapping
requested source bounds and nonstatic sources must reject unchanged.
A higher-ID queued-source conflict must fail even where the lower-ID
cut could succeed. A stock step error after staging native edits
must also leave the original unchanged. Test native executor reuse
with a subsequent valid call/reset. Keep the existing single-source,
cached replay and four-module staggered results and test inventory
intact. No wall-clock performance claims for a copying transaction.
