# R5I: isolate contact selection from field search

## Inputs

The [R5A dynamic witness tape](prp02-cost.md) permits replaying
**only** the reducer, no shape construction, field, floor or World.
52,337 SDF calls include 46,722 carrying history. 6,157,251 ordered
witnesses become 4,185,821 unique rows and then 199,787 final rows.
The largest pool is 157, so this trajectory does not exercise the
fallback above 256. Check every manifold word, including signs of
zero, and all recorded reducer counters (exact duplicate, omission,
history counts, area loss and ratio). Fault controls change a feature
and one anchor ULP. Compare exact raw SDF and call totals to R5A on
every tick. Time only the call, not the sequential file read or
output comparison. The two-stage [R5C reducer](prp02-arithmetic.md)
is the control, also the reducer in R5H.

## Variants

* **Bucket:** select the largest absolute component (earliest on a
  tie) for the six face directions. Among the diagonals, matching the
  signs independently maximizes each summand and therefore the rounded
  sum. But a tiny component can disappear during addition. Try clearing
  each negative sign bit in order from X to Z, keeping the earlier sign
  when the optimum remains exactly reachable with the best remaining
  signs. This recovers the original first maximum rather than assuming
  real-arithmetic uniqueness. A separate 1,216,000-vector test includes
  signed zeros, subnormals, near-decision ties and random unit directions
  against the original exhaustive order.
* **Coarse:** in the bounded 512-slot table, hash three signed-zero
  normalized anchor words rather than all ten scalars. Hash equality is
  never sufficient; still require exact full geometry equality. More
  clustering is possible on an adversarial common anchor.
* **Labels:** calculate bucket and class tags once per candidate, use the
  same tags in repeated correspondence scans. No pruning of candidates.
* **Groups:** labels plus a stable counting pass over the 14 × 3 cells,
  preserving original indices. Use spans over a single order buffer,
  not separately growing vectors. Bounded active bucket pointers.
* **Points:** precompute each candidate's two tangent coordinates
  once in its category. The basis is attached to the immutable first
  selected point of the bucket. Tangent projection order is unchanged.

At up to 256 candidates the combined approach uses at most 256 bytes
of tags + 2,048 bytes of indices + 4,096 bytes of tangent coordinates
on this system, plus counters and group metadata. Larger calls spill
to owned vectors. These costs are separate from the reported existing
history workspace, which has a different basis and cannot share these
points.

## Reproduce

After [R5H](prp02-projection.md#reproduction), choose new output
directories. The second screen re-links with the R5H projection variant
for its transfer controls; the timed reducer does not use field code.

```bash
set -eu
f=reports/gate1-columns; d=build/r5i; tape=build/r5/export
prepare() {
    m=$1; shift
    python3 "$f/reduce_variants.py" "$d" "$m" "$@" --base "$base"
    c++ -O3 -DNDEBUG -ffp-contract=off -std=c++20 -Iinclude \
        tests/test_manifold_priority.cpp "$d/$m/manifold.o" -o "$d/$m/priority"
    "$d/$m/priority"
    "$d/$m/reduce" "$tape" > "$d/$m/verify.out"
}
measure() {
    python3 "$f/pair_transfer.py" "$d" "$@"
    python3 "$f/reduce_matrix.py" measure "$d" "$@"
    python3 "$f/reduce_matrix.py" summary "$d" "$@" > "$d/results.json"
}
core() {
    python3 "$f/reduce_variants.py" "$d" prepare
    prepare base
    prepare groups groups
    prepare all bucket coarse groups points
    prepare layout coarse groups points
}
base=build/r5h/base
core
for m in bucket coarse labels points; do prepare "$m" "$m"; done
prepare packed bucket groups points
prepare binds bucket groups
c++ -O3 -DNDEBUG -ffp-contract=off -std=c++20 -I"$d/all" -Iinclude "$f/reduce_bucket.cpp" -o "$d/angles"
"$d/angles"
measure base bucket coarse labels groups points all packed binds layout
base=build/r5h/all
d=build/r5i2
core
prepare gp groups points
prepare cg coarse groups
prepare cl coarse labels
measure base groups gp cg cl layout all
```

## Selection

The [first screen](../../reports/prp02/r5i-reducer.json) favored
Coarse + Groups + Points (Layout). The [new paired
screen](../../reports/prp02/r5i-choices.json) showed Points did not
earn its extra array over the cheaper CG. Each number below is the
median ratio over eight fresh-process comparisons to that window's
control. Four forward/reverse pairs, 1 worker, identical inputs per
tick. Lower is better.

| Reducer | First | Follow-up |
|:--|--:|--:|
| Exhaustive R5C | 1.000 | 1.000 |
| Bucket | 1.086 | |
| Coarse | 0.918 | |
| Labels | 0.920 | |
| Groups | 0.894 | 0.884 |
| Points | 0.953 | |
| Bucket + Groups | 0.945 | |
| Bucket + Groups + Points | 0.908 | |
| Bucket + Coarse + Groups + Points | 0.856 | 0.856 |
| Coarse + Groups + Points | **0.797** | **0.814** |
| Groups + Points | | 0.865 |
| Coarse + Labels | | 0.847 |
| Coarse + Groups | | **0.819** |

The shorter angular search lost to the exhaustive 14 directions in
every comparison. Correctness alone did not earn its extra branches.
CG met the planned 10% saving and was within 2% of the best in the
follow-up, so keep CG and drop Points and Bucket. Repeated process
medians were 0.922 → 0.744 s for the reducer alone. CG used an extra
2,304 bytes of inline tag/index storage instead of 6,400 bytes with
Points. It matched all 11 priority tests and the transfer challenge,
including 200 large reducer controls, in the R5H transfer. The ordinary
R5C screen also matched that stream for the variants tested there. These measurements do not
establish live replay or absolute latency.

### Full-call confirmation

The complete [SDF calls](../../reports/prp02/r5i-confirmation.json)
with R5H projection and CG won four of four comparisons against R5H
alone. Per-run sums were 4.482 / 4.490 / 4.691 / 4.719 s vs
4.343 / 4.389 / 4.421 / 4.561 s, medians 4.591 → 4.405 s.
The 2.2–5.8% individual improvements are far smaller than the
reducer-only percentage. The expected next opportunity is patch work.

```bash
d=build/r5i3
for m in base cg; do
    mkdir -p "$d/$m"
    cp build/r5i2/"$m"/{collision.o,collision.cpp,manifold.o,manifold.cpp} "$d/$m/"
    c++ -Iinclude -Itests -Isrc -pthread -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
        -DPRP_ALTERNATIVE_WORK "$f/pair_replay.cpp" "$d/$m"/{collision,manifold}.o \
        build/{brickmap,world,plane,narrowphase_executor}.o -o "$d/$m/run"
    "$d/$m/run" "$tape" raw > "$d/$m/raw.out"
done
python3 "$f/pair_matrix.py" measure "$d" "$tape" base cg --repeat 4
python3 "$f/pair_matrix.py" summary "$d" "$tape" base cg --repeat 4 > "$d/results.json"
```
