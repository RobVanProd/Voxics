# P1d — does a compact spatial query program have enough work?

[Passive study](../../reports/prp03/performance/atlas_census.py) · [per-tick counters](../../reports/prp03/performance/p1-atlas.csv) · [summary](../../reports/prp03/performance/p1-atlas.json) · [A1 sanitizer receipt](../../reports/prp03/performance/a1-asan.json)

The [decision table](prp03-lattice-screen.md) removed many cheap starting probes but missed the timing screen. New premise: instead of proving that the first search probes can be skipped, **compile the shape once**. Store a hot central cell and all eight quantized nodes in a single word. Use a masks-only program across independent moving searches in the current direction of a pair. Each still needs its original value, slope, backtracks, final transformation and output slot. The [old packet](prp02-queue.md) compacted and fed a queue on every trial, using separate brick addresses and gathers. This experiment would compact once, before the first moving trial, and carry the original per-lane descent control over the same transposed field.

### Passive counts, not timings

Instrumented A1's unchanged scalar discovery on 63,861 recorded pair inputs. Check raw and reduced witnesses, semantic counters, the complete untimed tick work records of the detached B reference, and agreement with [R5S](prp02-wave.md). Initial driver rejected because it also required the archived *pre-R9* workload. Corrected the observer to require the current R9 work counts, not a change to any query. A second instrument with a weaker central-derivative predicate reproduced all initial columns.

* 103,032 directions. 3,741,438 patch searches. 1,367,746 take at least one actual line trial; 14,443,260 trials, 10,465,007 accepted. 11,569,924 trials use the same interpolation stencil as the preceding trial of that patch. This **does not** imply equality of their fractional coordinates, field values or derivatives.
* Restrict all three transformed patch coordinates over the unit square to the open interval (−3,13) in half-cells with a 1e−8 guard. A 16³ atlas then covers 14,420,684 trials, including 6,101,908/6,108,062 in the crowded window. The bank costs 32,768 bytes per eligible shape at eight bytes per cell, 6.75 MiB for 216 banks. Need to account for construction, ownership and capacity. Check addresses again at lookup; never use the measured coverage to waive an error check.
* Compact only once by retaining the nonstationary searches in original order. Process each group until the last active lane finishes. Charge every tail lane, not only full packets. On 36–65, 45.43% of width-eight and 62.10% of width-four lane slots would be occupied. Even an ideal schedule subject only to total trials and longest individual search per direction is bounded by 70.19% at eight. No cost of compaction, central checks or refilling is charged in this **count**, not a speedup.
* Central degeneracy is the trap. For each accepted negative trial check all eight central differences on each of three axes in the original halo. Requiring an axis with eight strictly positive or eight strictly negative differences leaves **3,864,572** calls unresolved. Every one of those cells did have an axis with one weak sign and at least one nonzero difference. That alone is insufficient for the actual point; 550,806 such trials lie within 2⁻¹¹ of at least one cell face. A useful certificate can mark contributing corners for weakly signed axes and require a nontrivial **interpolation weight** on at least one. If uncertain, fall back. Never guess a normal or drop a query based on these frequencies.

Proceed only as a detached preflight. A new real timing comparison and controls against R9 are required before deciding whether this deserves a second live attempt. The strict gate remains open.

### Additional A1 sanitizer checks

The [frozen A1](prp03-front-candidate.md) build with ASan, UBSan and libstdc++ assertions passed 12 selected CTests. Four-worker 216-body primary, 360 ticks plus reset and replay under instrumentation: no diagnostics, all non-clock CSV columns and both peak geometry records identical to measured A1. Exit 1 was the expected strict clock failure. LeakSanitizer is not supported by this traced environment; explicitly disabled. No timing inference.

### Reproduce

For the passive observer use the same A1 source, with the unchanged detached B log from [the lattice experiment](prp03-lattice-preflight.md). The scripts require GCC, CMake for sanitizer checks, Python 3 and clean output locations.

~~~sh
r=reports/prp03/performance
python3 "$r/atlas_census.py" build/atlas-audit "$HIST/r5/export"
cmp build/atlas-audit/atlas.csv "$r/p1-atlas.csv"
# From A1 source; use the path to the scripts at this milestone
bash "$TOOLS/asan_probe.sh" >build/asan-check.log 2>&1
python3 "$TOOLS/asan_receipt.py" build/prp03-asan build/asan-check.log \
    "$A1_RESULTS/prp03-a1-pair-h-4-0-f" build/asan-note.json
~~~
