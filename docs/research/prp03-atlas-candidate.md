# PRP-03 Performance A2 — source freeze before live use

**Attempt 2 of at most 3. Not yet a live result.** [A1 live](prp03-front-live.md) saved time in two rare impact solves but left 240/240 measured crowded caller ticks late. There were no impact jobs to accelerate in 36–65. [P1f](prp03-atlas-screen.md) earned *one* candidate for that window: change the representation and scheduling of the repeated collision search, with the same A1 solver. Test in the actual engine, not in isolated queries.

### Build contract

* **R**: pristine R9 fixed work + R4B from [the baseline](prp03-performance-baseline.md).
* **F**: matching impact-front build from [A1](prp03-front-candidate.md).
* **G**: F plus [these immutable target stencils](../../src/research/fixed/atlas.hpp), [sample packets](../../src/research/fixed/atlas_samples.hpp) and [gather/ordered emission](../../src/collision.cpp). GCC x86-64 only, no global ISA changes. The live trial requires AVX-512F, DQ and VL and standard field arithmetic. Unsupported machines decline the research selector rather than benchmarking the wrong policy. Ineligible geometry, missing cells, unsafe normals or unavailable packets use the original scalar path. No changed cap, search tolerance, order of emissions, history, solver or time step. No Physics-track code.
* All additions are off by default. Use entirely separate objects: enabling G changes the CollisionShape layout. CMake exports the layout definition to consumers. For each eligible shape the vector capacity and vector object are in engine memory, including retained capacity after an edit. Named packet types can coexist on the stack (14,784 bytes per concurrent query in this build); these and compiler spills are outside the engine's existing capacity measure. Compare process RSS as well. The bank is built in setup, not free work.
* The [final native objects](../../reports/prp03/performance/atlas-ready.json) reproduce the adversarial comparison and all 360 rows of detached S work including exact ordered output. Benchmark SHA-256: `4184f99f2d77fedd22c816992e030797a40d90944ca04370da0733413edf592a`. Both native observers were probed without advancing any world, including wrong-mode and changed-object negatives. These are not qualification results.

### Frozen comparisons

Use clean isolated trees and the existing native gate with the original required 216 pieces, infinite plane, 1/60 s, four substeps, seed 1448040521, 360 ticks + reset/replay, R4B horizon, eight workers including the caller. Take the cooperative exclusive lock around the **entire** clock window. Twelve consecutive blocks, each arm once per block. Every ordering twice: RFG, FGR, GRF, RGF, GFR, FRG, GFR, RGF, FRG, GRF, RFG, FGR. No discarded observations, replacement samples or early success stop.

Use median paired **ratios** of per-process measurements; require at least 9 wins of 12 on each decision. Same tick-34 criterion as A1 for G/R (solver ≤.80 and caller <1). For crowded 36–65 demand **both G/R and G/F** show mean narrow phase ≤.93, mean whole caller ≤.95 and summed caller excess above 4.5 ms ≤.95. Also report actual clocks for tick 34, full and crowded distributions and tails, misses and consecutive debt. Distinguish inner physics from the whole caller. Only passing every complete physics tick below 4.5 ms and all original criteria could qualify the strict gate. A win on these engineering screens cannot substitute for that.

Require all primary 360-row physical records to match R9. The only allowed changes in non-clock primary columns for G are [prespecified S query counts](../../reports/prp03/performance/atlas-work.csv) and **exactly** 216 × (32,768 + 24) additional bytes (7,083,072) for bank storage. Compare ordered contacts across worker counts, reset, the original matrix, repeated hits, misses, transfer seeds, both ordinary and forced-horizon controls separately from timing. A changed physical trajectory is a rejection, even if a previously failing layout improves.

### Reproduce

Use the frozen clean roots for R, F and G. In G build all policies if repeating the preflight. The paired and control runner obtains the lock itself. The second command below needs the archived pair tape, not a fresh World step. A fresh label is required for each run.

~~~sh
p=reports/prp03/performance
make -j2 research-atlas research-front research-fixed build/gate1_bench build/cycle5_column_check
python3 "$p/atlas_ready.py" build/ready "$HIST/r5/export"
python3 "$p/atlas_qualification.py" build/a2-raw --reference "$R" --front "$F" --candidate "$G" \
  --block {0..11} --pack build/a2-pub
python3 "$p/atlas_qualification.py" build/a2-raw --candidate "$G" --control {0..25}
~~~

Use `make -j2 research-atlas` and `python3 scripts/run_gate.py --research-stencil-atlas --research-load-horizon --threads 8 --label LABEL` in G for a single native smoke run, not as a replacement for paired qualification.
