# Independent exact-field reuse coverage

The optional completed-halo builder from the
[fracture profile](fracture-field-reuse-result.md) was tried on
six further abstract game masks. The [frozen protocol](field-corpus-protocol.md)
set coverage and resource bounds before testing. This adds an opt-in
regression and diagnostic only; no field, collision, replay, runtime
default, or workflow rule changed.

## Exactness and work

The two builders produced identical occupancy data, field tables,
**3,640,896 stored signed node bytes** (including halos), surface
data, and all projection tiles, rows and planes. Direct exact
comparisons of **9,062** public sampled queries included reported
normals, gradients, numeric status and internal query counts.
The corpus contains **1,633** negative-coordinate probes, of which
916 returned valid samples, plus actual exposed faces, edges and
corners and positive/negative signed brick seams. The previous
native two-release batch tape remains the independent dynamics
anchor: field bytes and the resulting old native CSVs still match.

| Mask | Padded field regions / bricks | Actual distance calls, reference → reuse | Pinned paired medians, reference → reuse |
|---|---:|---:|---:|
| Empty | 0 / 0 | 0 → 0 | 0.76 → 0.69 µs; no useful timing claim |
| Isolated voxel | 1 / 64 | 110,592 → 46,656 | 5.25 → 2.87 ms |
| Separated islands | 4 / 388 | 670,464 → 270,720 | 80.28 → 37.86 ms |
| Jagged outline | 1 / 432 | 746,496 → 268,736 | 205.68 → 87.46 ms |
| Holed volume | 1 / 647 | 1,118,016 → 392,256 | 281.80 → 111.42 ms |
| Filled multi-brick volume | 1 / 576 | 995,328 → 351,424 | 241.04 → 93.68 ms |

A separate scratch-only count of executed tree-distance calls
matched the independent enumerator for every mode and shape. The
production builder has no diagnostic counter installed by this test.
Elapsed medians use twelve alternating pairs per shape on one pinned
cloud CPU, outside clocked setup and direct comparisons. They are
shape construction, **not** complete fixed-step or fracture runtimes.
The empty control has no stored field nodes and its sub-microsecond
medians are dominated by measurement noise; do not compare their ratio.

The separated mask checks **four disjoint padded field regions**,
so there can be no cross-region copies. Individual regions still
contain neighboring bricks because the existing pad and halo are
part of even a single voxel's field. Treat this as a practical
low-cross-region-overlap fixture, not a claim that few of its stored
nodes overlap within a region.

## Storage and remaining limit

The named retained storage is identical between construction
policies. Across the corpus, the holed mask peaked at **647 field
bricks**, **1,118,016 stored node bytes**, and **1,877,008 owned
bytes** for one collision shape. The jagged mask peaked at **14,226
projection entries** (12,912 tiles, 1,268 rows and 46 planes) with
**206,656 bytes** of owned projection capacity. These are limits
observed across this bounded corpus, not process RSS, transient
construction scratch, or a maximum for bigger game assets. Reusing
bytes requires no new stored entries or world cache.

This pass found no mismatch to fix. The remaining issue is **cold
collision-field creation on less trivial geometry**: the larger
toy masks still take roughly 94–111 ms even with reuse on this CPU.
Here “cold” means a newly built field, not cold CPU caches.
Before any broader production decision, measure the residual
unique-distance and certificate work across a genuine edit sequence,
and only then consider a locally invalidated rebuild with byte-exact
full-rebuild parity. This test does not qualify real-time performance,
defaults, or the historical timing gate.

## Reproduce

```sh
bash scripts/run_research_correctness.sh
build/research-correctness/test_field_reuse_corpus corpus.csv
taskset -c 2 build/research-correctness/test_field_reuse_corpus --profile paired.csv 12
```

Choose an available CPU for the optional Linux pin. The corpus CSV
records stable field/sample fingerprints, direct coverage counts,
projection/field entries, and named owned capacity. The paired timing
CSV records tested order and per-mode observed allocation.
