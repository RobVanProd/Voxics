# Material publication and captured event replay

Run `make -j3 mill` for the interactive four-story scene. Cut anywhere
on a visible surface, save a take with K, drop the file back onto the
window to replay it. For a headless test of the resulting material work,
build the opt-in C++20 tool. The following commands use no display or
external data. Paths are relative to the checkout.

```sh
make -j3 build/mill_events publication-check
build/mill_events --record build/example.vol --receipt build/live.txt
build/mill_events --replay build/example.vol --workers 4 --audit --expect build/live.txt
build/mill_events --replay build/example.vol --workers 2 --repeat 5 --csv build/update.csv
python3 scripts/report_mill_frames.py build/update.csv
```

Supply `--plan file.mill --ticks 3600` to the recorder for a different
take. Recording scans the source after each changed step. It stays outside
performance measurements. `--replay` works without any Mill asset, actions,
framebuffer, solver or fixed number of floors. A separate host can emit
the file or call [Volume](../../include/voxics/lab/publish/volume.hpp)
in memory. For the latter, compile `src/lab/publish/volume.cpp` and
`src/narrowphase_executor.cpp` with `-Iinclude -std=c++20 -pthread
-ffp-contract=off`. The optional reader and checks are in `capture.cpp`
and `audit.cpp` under `src/lab/publish`. CMake builds these targets with
`-DVOXICS_LAB_MILL=ON`.

## What comes from the host

Ownership is a physical decision. The host supplies the immutable material
field and the actual transfers decided by its simulation, including every
remainder. The consumer never splits a member for load balancing, fuses
small bodies, infers failure from a timer or invents material between
surviving spans. It returns rest-frame mass, center, inertia and inverse,
exact occupied runs, ordered quads, collision trees and accounting. Keep
the host's impulse, motion, sleep, dependency and contact rules. Store
vertices in the same rest coordinates and transform them with the owner.
For a rigid split, the child inherits the parent's rotation and angular
velocity. The velocity at the new center is the old center velocity plus
the cross product of angular velocity with the center offset.

For a large moving member, the parallel lattice builder can divide the
work by product. One worker checks ownership and computes solids and
mass properties in source order. The other visits the complete sorted
cell list. Only the endpoints of a consecutive X run have X faces. A
cell that meets its predecessor in Y or Z cancels the two touching faces.
The remaining faces go through the usual material, fracture and greedy
merge rules. Both workers must finish and agree on the count before the
consumer can replace any skin.

Use this shortcut only for a complete member on a padded lattice.
In particular, a standing tile can touch another tile with the same
owner. Keep the six owner lookups there or an internal seam will appear.
The caller that assembles a member must account for every source cell.
An omitted cell outside a list cannot be detected by checking just the
entries in that list. Use the full volume audit below to check coverage.

The volume path requires a uniform cubic rest lattice. Feeding it rounded
oriented boxes or point counts would change the geometry. For an engine
with its own primitives, keep those primitives and run native builders
through [prepare](../../include/voxics/lab/publish/batch.hpp). Provide
one immutable work description and one private output slot per original
member, an estimate of cost for each, and a synchronous executor. Slot
order is physical order. The executor can run jobs in another order.
Validate the complete new generation before installing any slot in the
consumer. Use [Ordinals](../../include/voxics/lab/publish/ordinals.hpp)
for dense source indices, never for arbitrary external identifiers.
The host must supply any native surface classification, history, spatial
index and admission decisions that its own builders need.

For a fixed address space, [assignBits](../../include/voxics/lab/publish/word_span.hpp)
sets or clears a contiguous range in a span of 64-bit ownership words.
Supply the logical capacity in bits, the first bit, the count and the new
value. Empty writes at capacity succeed. Invalid bounds leave the table
unchanged. Bit zero is the low bit of word zero. Boundary masks preserve
unrelated owners and padding. Keep a single writer for each touched word
even when adjacent ranges share only a boundary. The caller retains the
allocation, generation, retirement order and any separate ownership flags.

## Native primitives and resident surfaces

For cuts that leave several intervals of a single primitive, use the
header-only [partition](../../include/voxics/lab/publish/partition.hpp)
helper. The host keeps its own oriented or curved shapes, units, interval
endpoints and materials. A sparse 64-bit source ID can recur across
members. A source and its zero-based post-cut interval together must be
unique. The following describes an update after a solver has decided
which pieces move.

```cpp
namespace pub = voxics::lab::publish;
auto index = pub::selected(memberSizes, [&](std::size_t m, std::size_t k) {
    return pub::Key{groups[m][k].source, groups[m][k].interval};
});
pub::partition(index, [&](auto id) { return surviving.at(id).size(); },
    [&](pub::Key key, const pub::Destination* to) {
        const auto& piece = surviving.at(key.source).at(key.part);
        if (to) stageTransfer(key, piece, to->member, to->slot);
        else stageRemainder(key, piece);
    });
```

The callbacks run in increasing source and interval order. The original
member and traversal slot remain available for surface enumeration,
classification, pose dependencies and host-specific append order. Preserve
an entry even for a piece that emits zero vertices. A repeated encounter
of the same key can refer to the same shape. Distinct surviving intervals
need distinct coverage, even when their centres and local dimensions agree.
Only sources named in the selection are enumerated in this fast path.

For pure cuts or a complete snapshot, supply the full catalogue in
strictly increasing source order. Include a zero-length row for each
entirely removed source. The selected parts and the standing complement
are disjoint even when a source is split among several members.

```cpp
auto count = pub::partitionAll(index, rows.size(),
    [&](std::size_t i) {
        return pub::SourceRow{rows[i].source, rows[i].survivorCount};
    },
    [&](pub::Key key, const pub::Destination* to) {
        if (to) accountForMovingOrSecondary(key, *to);
        else addToStandingIndex(key);
    });
```

`count.standing + count.assigned` is the number of surviving intervals.
`count.empty` is the number of empty source rows. Keep earlier material,
cut volume, inactive sources and prior moving pieces in the host ledger.
For heterogeneous shapes, counts alone cannot establish mass or volume.
An empty selection is valid. Unknown or repeated keys fail. Use private
outputs until all callbacks have succeeded.

### Binding the outputs to the solver

The [binding helpers](../../include/voxics/lab/publish/binding.hpp) are
for hosts that supply another draw list, an authored mesh map or a set of
oriented shape slots. Validate a frozen revision before scheduling work.
Compare each output to the physical input, keeping the reference builder
independent of the proposed drawing data.

* `verifyDrawing(revision, physical, drawRevision, drawing)` checks the
  ordered keys in every group. This includes empty groups. A separate
  allocation with identical entries is valid. The underlying geometry,
  history and subdivision must also belong to that immutable revision.
* `verifyParents(index, assignments, resolve)` checks one sorted parent
  assignment per distinct moving source. Resolve from the original asset
  and the source's ancestry. Reject ambiguous or missing origins. Several
  split children can legitimately have the same original.
* `verifyColliders(keys, links, shapeCount, matches)` checks a one-shape
  per interval representation. Build the sorted keys independently from
  the physical complement. Links are sorted by key and point to slots in
  the host's collision array. Inside `matches(key, slot)` reconstruct the
  exact oriented interval and compare all axes, history and properties.
  Run this for each collision array that uses that representation.

Keep the old revision live on a mismatch or worker failure. An independent
test should also regenerate the ordered samples from the physical groups
and the original asset. Equal aggregate counts can hide an exchanged
parent, a missing patch or a reorder. `make publication-check` includes
negative controls for these bindings and two boards whose interior probes
require different colliders.

For a renderer that accepts ranges of immutable samples, record them in
authored order in a [SurfaceRanges](../../include/voxics/lab/publish/surface_ranges.hpp)
per part. Use `append(n)` for unconditional spans. Use
`append(n, blockerKey)` when exactly one other part would hide that span
if both were assigned to the same moving member. Use `skip(n)` for
previously authored samples removed by this cut. This advances the offset
in the immutable buffer without submitting the removed samples. Then
`page.visible(index, member, draw)` calls `draw(first,count)` for the
coalesced visible ranges, keeping sample order. A sibling moving away
exposes the interface immediately. This helper does not determine
visibility against the standing set. Keep a separate index for that set.

Resolve blockers using the original engine query, including its tie
rules. In a deletion-only change one can keep the original buffer and
evaluate the new cut predicates on its **original query sites**. This is
sound only if all surviving sites still have identical attributes and
order. A newly exposed surface may need entirely new vertices. Invalidate
a page if its sampling lattice, material, neighboring
intervals, occlusion candidates or cut queries could have changed.
Regenerate any surfaces depending on the final group, including fresh
interiors. Keep backing buffers alive through the last read of both
generations. If the host requires packed trees, account for producing
them as well. Timing a list of ranges alone only measures a consumer
that can actually draw them.

### What to carry into the next edit

A point can see a different neighbor and still have the same color
and position. Keep its first hit even if that neighbor currently lets
the point show. An edit that later transfers that neighbor will need
to revisit this point.

1. Assign stable site numbers within each source part. Keep separate
   bits for shown and blocked sites. Save the first-hit ID for each
   query with a hit, including hits on material that cannot hide the
   site today. Keep an inverse list of which parts read each ID.
2. Revisit old readers when a hit changes. For additions, use a
   conservative spatial lookup too. A new surface can become the
   first hit even where there was none before. Rebuild a part when
   its sampling grid or query rules change.
3. Use [replace_sites](../../include/voxics/lab/publish/first_hits.hpp)
   once per changed word, in order. Pass a valid-site mask for the
   tail and a written mask including sites that now have no hit.
   Merge the result with untouched words and update the inverse
   lists. The first surviving bit determines the order of each ID.
4. Use [splice_surface](../../include/voxics/lab/publish/surface_patch.hpp)
   per part. Old offsets refer to its previous visible sequence.
   Incoming offsets start at zero within the new slice. The result
   points directly to the backing pages. Supply a handle that keeps
   each page alive and identifies it unambiguously. Check the part,
   revision, allocation lengths and expected visible count separately.
5. Commit the new readers, pages, physical assignments and geometry
   together. Compare ordered point attributes and first hits with an
   independent full query in replay tests. A matching count alone
   cannot establish either result.

[A complete example](../../reports/prp05/mill/carry/README.md) replays
these steps on the same material recording as the volume audit.

## Version 1 exchange

ASCII whitespace separates fields. Use decimal numbers and a period for
the decimal point. A complete independent example follows. Cell 21 is
the first interior cell on row Y=1, Z=1. Cell 22 becomes a secondary chip
while 23 starts a separate rigid member. Both sides of a tile boundary
must expose their new faces.

```text
VOXICS_VOLUME 1
layout 5 3 3 -2 -1 -1 0.1 2
masses 2
1 0.5
9 1.25
sources 2
21 2 1 0
23 1 9 0
event 0 17 2
23 1 0 71 0
22 1 0 -2 0
end 17
```

| Record | Fields after the name | Meaning |
| --- | --- | --- |
| `layout` | X Y Z ox oy oz pitch tile | Padded dimensions, integer location of padded cell zero, edge length and fixed tile side in cells |
| `masses` | number of tags | Followed by tag and positive mass per cell, one pair per tag. Tag 0 means air, 1 through 255 are available |
| `sources` | number of occupied X runs | Each has first, length, tag and initial nonnegative owner |
| `event` | previous revision, next revision, number of transfers | Each transfer has first, length, expected owner, destination, secondary class |
| `end` | last revision | Required even if the input has no changes |

* Linear address `x + X * (z + Z * y)` uses zero-based padded coordinates.
  The lower corner is `(origin + (x,y,z)) * pitch`. Keep an empty cell at
  both ends of all three axes. A run stays inside one interior X row.
  Layouts are limited to 2²⁵ padded cells and 2²⁰ tiles. Provision a dense
  int owner table, a byte tag and one byte of scratch per lane per cell.
* Revision 0 describes the complete input. Each next revision must be
  greater than the preceding one. All rows in an event read the same
  preimage and their write ranges must be disjoint. Omitted cells retain
  their owner. Rows may arrive out of order.
* Owner 0 is standing material. Positive signed 32-bit IDs are mobile
  members. A mobile member can gain or lose part of its material in place,
  or retire entirely. The standing structure can also receive cells.
  -1 means air only. An ID at or below -2 names a unique terminal secondary
  recipient with a single parent and class. Class is zero for all transfers
  to nonnegative owners. In the Mill, class 0 is a cut, 1 a failed seam,
  2 an impact and 3 a small disconnected island.
* Secondary recipients retain the exact original sources and material
  masses in the ledger. The Mill uses its existing one-way granular
  simulation for their shapes and motion. In a volume replay the host
  owns any such effects. If a surviving shape needs a rigid collider and
  a full skin, give it a positive ID regardless of its size. Visual dust
  carries no additional mass.
* A single writer owns the volume. Read spans between calls. Retain a
  shared pointer to keep an immutable old skin or tree. An invalid source,
  missing material, duplicate assignment, stale revision, invalid recipient
  or failed geometry build rejects the whole change. Nothing is deferred
  to a later step.

## How to check a result

`--audit` visits the initial volume and every complete revision. It expands
each occupied box back onto the grid and marks each unit face once. A
six-neighbor reference checks orientation, material, exposed sides and
fracture caps. A second walk checks hierarchy leaves and bounds. A third
recounts the original tag of every source, including the cells routed to
each secondary recipient. `--receipt` writes one row per revision with
four 64-bit checksums of source assignments, rigid solids and mass
properties, ordered surfaces, and the inventory with secondary lineage.
Keep receipts separate from input. `--expect` fails on any missing,
different or extra row. Use a matching build and floating-point environment
for binary comparisons. The checksums are regression signals. The full
expansion is the coverage check.

Measure `--replay --repeat N` without checks. Each trial initializes a new
volume. The total timer brackets `apply` from validation through installation
and release of old resources. Ownership, products and collision index clocks
cover subintervals. Disk I/O, initial construction, audits, further simulation,
transforms to a later time, uploads and rendering are excluded. Inspect
[the measured live run](prp05-mill.md#material-ownership) for the wider cost.
Use `python3 scripts/report_mill_frames.py --enforce ready build/update.csv`
to require every recorded volume transaction to finish within 1000/60 ms.
For an interactive host, also [measure from input through the physical
commit and display](prp05-mill.md#measuring-a-cut-from-input-to-display).

To compare the physics against the earlier playable implementation, run
`python3 scripts/verify_mill_reference.py` with Git history present. It
compiles the same probe against `e93ee92` and the working tree on this
host. Rows contain tick, state, transformed parts and chips, pixel hash
(zero on unsampled frames), removed, shed, crushed, released, fractures,
failed bonds and awake bodies. Default coverage is 2,700 ticks at one,
two and four workers, including 238 image comparisons per run. The optional
`--plan` and `--ticks` switch to a different trial. `build/test_mill --full`
also tests physical overlap with an independent contact oracle and verifies
the original source of each fragment.
