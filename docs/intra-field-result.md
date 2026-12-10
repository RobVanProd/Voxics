# Optional independent work within one native collision field

The [frozen experiment](intra-field-protocol.md) compared the existing
four-worker independent-fields policy to an explicit single-release node
policy. It leaves the default field builder, native fracture decisions,
contact rules, sleep policy, and the strict Gate 1 workflow unchanged.

## Exact decomposition

The serial exact builder already copies overlapping halo nodes from
completed negative face neighbors in X/Y/Z priority. Before parallel work,
the submitter assigns the same Z/Y/X brick IDs and records available
predecessors. The samples the serial path did *not* copy form a rectangular
complement inside each brick. Each worker resolves those coordinates
against the same immutable exposed-face tree and occupancy and owns all
its output bytes. The submitter drains the work, copies the same
predecessor rectangles in the original order, and creates the same
projection certificate. A predecessor ID is always lower, so its complete
halo is ready when needed. Missing face neighbors and disconnected padded
regions have the same behavior as before.

There are at most 64 queued chunks per field and no extra worker pool.
The new setting uses intra-field jobs only for two newly built shapes
(one retained and one detached). The two field phases use the same
executor consecutively, without nested dispatch. Multiple-release batches
keep the prior parallel-across-shapes path; no-release has no field work.
The caller's original World, ID assignments, and one stock physics step
remain transactional. New temporary storage is one descriptor per
allocated brick; peak host RAM was not measured.

## Measured in the native World

Both policies used the same prior exact halo/tree-bound mode, four total
workers and the same pinned four CPUs. Setup and reset were outside the
clock; 12 alternating warm pairs per row. Nearest-rank P95 for 12 samples
is the largest observed value, not a reliable bound.

| Layout | Releases | Prior to nodes median, ms | Prior to nodes sample P95, ms |
| --- | ---: | ---: | ---: |
| Small | 0 | 0.024 to 0.018 | 0.032 to 0.101 |
| Small | 1 | 6.86 to 5.59 | 8.11 to 6.96 |
| Small | 2 | 9.46 to 9.47 | 11.42 to 14.33 |
| Larger jagged/holed | 0 | 1.54 to 1.65 | 1.97 to 5.00 |
| Larger jagged/holed | 1 | 51.95 to 32.91 | 65.05 to 44.03 |
| Larger jagged/holed | 2 | 59.72 to 62.38 | 82.70 to 79.92 |

The larger single release cut the median paired cost **36.1%**, exceeding
the frozen 20% target. A separate scratch count found the same **415,616**
exact distance evaluations in either mode and four actual workers over
two dispatches (118 assigned chunks total). There is no algorithmic reduction
in distance evaluations. Small single release used the same 126,720
evaluations in either mode. Neither the unchanged double-release path nor
zero-work controls qualify as a speed gain; tails vary, including the 5 ms
larger no-release outlier. These numbers are **native release-step** times
dominated by cold field construction, not whole-game FPS, an isolated
per-shape duration or a strict timing-gate pass.

All raw signed bytes, occupancy and projection/surface data match the
previous modes over the six-shape corpus and the measured reaction pieces.
The 9,062 signed/sparse surface queries and prior native tapes are exact;
the extended 240-tick native regression compares restored and reverse-input
runs at one and four workers. A scratch-only failure injection made two
chunks fail, observed all 56 scheduled chunks drain, got the lowest failing
index, left the caller hash, tick and shapes unchanged, then replayed to the
same result using the same World/executor. The cold field probe is not
compiled into the engine.

## What is already in use

The builder already extracts exposed voxel faces rather than internal
faces. Its tree uses tight descendant face bounds; the engine also uses
surface groups and transformed body bounds to reject distant queries.
Sleeping skips work on settled bodies in the stock step, but cannot skip
building a new field when a voxel edit changes the geometry. This pass
uses thread-level work sharing; explicit SIMD or a SIMD speedup was not
verified. It preserves the existing sparse padded band, exact queries,
and one logical body per piece. A future profile can test whether tighter
*internal* spatial blocks avoid work in the padded areas, but there is no
measurement here that establishes those areas as the next largest cost.
No physical pre-split or contact seams are proposed.

## Reproduce

    bash scripts/run_research_correctness.sh
    bash reports/intra-field/run.sh /tmp/voxics-intra-field 2,3,4,5 12

Use any four allowed CPUs. See the [measured summary](../reports/intra-field/summary.csv).
The probe and timing runner are scratch-only tools; this is not a CI timing
qualification. The new option remains off by default.
