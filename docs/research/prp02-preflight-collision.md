# R8A: native C++ collision preflight

**Preparatory sources, not a live candidate.** The separate integration
build remains disabled by default. No World was stepped; the rest of
the execution policy and the combined candidate freeze must follow
before live testing. This is not a new benchmark.

[Runner](../../reports/gate1-columns/preflight_collision.py) ·
[Receipt](../../reports/prp02/r8a-collision.json) ·
[Previous paired-query check](prp02-public-query.md)

## What was incorporated

* Private build selector in [selection.hpp](../../src/research/fixed/selection.hpp).
  The original class sizes and public methods are unchanged. The
  ordinary build keeps its full projections, standard containers
  and original work accounting. Both share the same search loop.
* Search using [exact patch evaluation](../../src/research/fixed/patch_field.hpp),
  the [same-feature-position alias](../../src/research/fixed/sample_alias.hpp)
  and [certified tile](../../src/research/fixed/exit_cell.hpp).
  One projection scalar helper replaces the two draft copies. Pair
  projection shortcuts require nearest arithmetic and field creation
  plus bounded dimensions and scale. The public query path does not
  take them. Keep the original normal, validity, failure and fallback
  behavior. Surface patches and fixed samples are still searched.
* The optional [reducer](../../src/manifold.cpp) keeps exact geometry
  comparisons. For ≤256 raw candidates a 512-slot table cannot fill.
  Larger pools retain map lookup. Class labels and indices spill
  to dynamic arrays above 256 unique candidates. A stable first
  depth minimum plus an explicit depth/feature score tie-break
  retains original insertion order for residual ties. History still
  sees all unique candidates.

## Tests against the original controls

Both builds returned the reference public query image (393,216
results, including diagnostic words in four rounding modes). Both
matched the raw-on and raw-off sparse challenge: 960 directional
pairs, 73,728 field queries, 2,195 reductions, 200 large fallbacks,
139 expected overflows and 612 invalid cases. All three standalone
components passed: collision, sdf_boundary and cycle6_queries.
GCC 14 reported its existing sort warning for a four-slot floor
trial in the linked, unstepped World code.

All 6,157,251 dynamic raw witnesses and all 63,861 reduced dynamic
and plane calls matched the original R4B tape. One changed feature
and one ULP in an anchor were caught. Original workload reproduces
78,655,499 field probes. The fixed path reproduces the R5L
56,030,176 probes. Per-tick workload fields are checked separately
for each mode; clock readings are excluded. These are work counters,
not elapsed-time estimates.

## Reproduce

The original instrument scripts have frozen source requirements.
In a separate checkout at **530ae797759b47872b5cb9b6b9953b3d67354b69**
(the last research revision before native collision edits), follow
[the recovery commands](../../reports/gate1-columns/recover_join.sh)
through R5L raw replay. Copy the original build/r5/export/{calls,
witnesses}.bin, build/r5/raw.out and build/r5l2/lookup/raw.out
to the same relative paths here, without copying object files.
Use the source revision of this preflight for the linked objects.

~~~sh
set -eu
f=reports/gate1-columns/preflight_collision.py
d=build/r8/a
python3 "$f" original "$d"
python3 "$f" fixed "$d"
python3 "$f" report "$d" >"$d/proof.json"
~~~

The recorded build used --stage build/r8/stage for the same C++
files in their staging directory, with original and fixed compiled
concurrently. It links the rest of the original library for setup
and fixture helpers; only the collision and reducer units changed.
No replay outputs flow into a later input. Fresh build paths or
compiler versions can change binary hashes; do not relax semantic
or work checks.
