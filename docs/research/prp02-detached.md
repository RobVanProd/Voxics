# R5B: exact aliases and order-preserving selection on detached calls

No changed result entered the simulator. This is a comparison on the
[fixed R4B call tape](prp02-cost.md), not an engine benchmark or a third
live attempt. Wall times are serial query-only, so the results cannot
simply be divided by the number of workers.

## Three independent hypotheses

1. **Alias.** The table lives for one direction of one fresh pair.
   Remember successful non-recovered samples, then try their incident
   corners or centers when a patch finishes. The half-grid feature ID
   only suggests a slot. Require identical source coordinate words
   (including signed zeros) and the same exposed normal mask. The same
   relative transform and expression then give the same target point.
   Copy geometry with the *new* patch ID, preserving raw order, admission
   and later priority checks. Rejected, recovered, absent or conflicting
   entries use the full path. A 4 KiB table plus three strides is enough;
   large indices fall back. No probes charged for a successful reuse.
2. **Table.** For at most 256 raw candidates, replace allocator-backed
   hash nodes with 512 open-addressed 16-bit indices. Hash collisions
   still require exact numerical geometry equality. Original insertion
   order and canonical lowest ID (including its sign-of-zero tiebreak)
   remain. Larger sets use the original reducer.
3. **Select.** No need to stable-sort a whole class to get its first
   point. Rotate the first depth minimum to the front, preserving order
   among all others. Resolve positive score ties by the original depth
   and feature comparison, then by traversal order. Preserve the score
   threshold and every floating-point expression, including projected
   area. Hoist projections of already-selected points out of the inner
   loop. No changes to priority, history, response or contact caps.

## Results

| Isolated variant | First sweep SDF seconds | Reverse sweep SDF seconds | Relative savings |
|---|---:|---:|---:|
| Reference | 7.529 | 7.339 | — |
| Alias only | 6.682 | 6.414 | 11.3–12.6% |
| Table only | 7.239 | 7.038 | 3.9–4.1% |
| Select only | 7.188 | 7.003 | 4.5–4.6% |
| Table + select | 6.758 | 7.012 | 4.5–10.2% |
| All three | 5.856 | 6.287 | 14.3–22.2% |

[Machine receipt](../../reports/prp02/r5b-pair-variants.json).
No selective reruns. The ranges are observed paired differences, not
confidence intervals. All three individually cleared the 3% screen,
but their differences do not add reliably. No proof of frame times.
Alias alone saved 1,903,030 full probes and 6,851,679 projection probes
(29.1%, exceeding the 10% work prediction). Combined field dispatches
fell from 78,655,499 to 69,900,790. Every variant reproduced all
6,157,251 raw SDF witnesses and all 63,861 reduced pair outputs on
the recorded response; no fewer candidate rows, changed contact sets
or alternative physics are being compared.

The separate challenge includes six unseen shape pairs at different
resolutions, including sparse, L-shaped, hollow and perforated objects;
rotations, boundary and adjacent representable points; exact and
near-duplicate geometry, equal scores and depth/feature ties; masks,
signed zero, table collisions, overflow and the large-set fallback.
Its 960 two-direction test calls, 73,728 query records and 2,195
additional reducer calls emitted 44,778,446 bytes per variant with
identical SHA-256
`f1697289cca35fabc109d66d1dda78e95b124d1dc1c1f7fe909f20e08495b6c3`.
This includes 139 explicit overflow failures and 612 invalid-gradient,
saturated, unavailable or projection-failure counts, **not** claims
that all these inputs are physically admissible. The changed-work
check excludes probe and pruning counts from semantic equality but
checks their accounting. Three standalone test executables also passed
on the combined detached objects. No alternative stepped a World.

## Reproduce

After the [R5A preparation](prp02-cost.md#reproduce), with a fresh
output directory and no competing benchmark:

```bash
set -eu
f=reports/gate1-columns; out=build/r5b; tape=build/r5/export
mkdir -p "$out"
prepare() {
    target=$out/$1; shift
    python3 "$f/pair_detached.py" "$target" "$@"
    "$target/run" "$tape" raw > "$target/raw.out"
}
prepare ref
prepare alias alias
prepare table table
prepare select select
prepare reduction table select
prepare combo alias table select
modes="ref alias table select reduction combo"
python3 "$f/pair_matrix.py" measure "$out" "$tape" $modes
python3 "$f/pair_matrix.py" summary "$out" "$tape" $modes > "$out/results.json"
python3 "$f/pair_transfer.py" "$out" $modes
for t in collision cycle6_queries manifold_priority; do
    c++ -Iinclude -Itests -O3 -std=c++20 -DNDEBUG -ffp-contract=off -pthread \
        "tests/test_$t.cpp" "$out"/combo/{collision,manifold}.o \
        build/{brickmap,narrowphase_executor,plane}.o -o "$out/combo/$t"
    "$out/combo/$t"
done
```

The generated files are build-only copies of hash-pinned sources.
Timings and digests of timing-bearing files vary on reproduction.
