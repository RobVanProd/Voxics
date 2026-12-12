# R5H: certify the same projection with less work

[Prior census](prp02-residual.md) · [Ablation](../../reports/prp02/r5h-projection.json)
· [Detached builders](../../reports/gate1-columns/pair_exact.py)

The three changes target different pieces of the projection cost.

* **Single.** Keep the original first exit and tolerance. Consider the
  original padded search indices only if their extents indicate one
  possibly intersecting grid plane. Check the outer planes on both
  sides of every axis: the point must be strictly between them and
  their squared distances must each exceed the squared radius. By
  monotonicity every more distant parallel plane is excluded too.
  That leaves at most one candidate orientation and one plane index.
  On it, exactly one tile can contain the projection; even a neighboring
  tile adds a tangential component outside the radius. Look up the
  same sorted zero-and-sign certificate for that tile, require a
  successful boundary kind, and evaluate the same squared distance.
  Any uncertain case, tie, missing certificate or unavailable sign
  takes the existing ordered search. No occupancy-based normal.
* **Axial.** Only when two components of the selected verification
  normal are exactly zero, replay the one nontrivial crossing-time
  sequence. Sample the snapped crossing and the next open interval.
  The emitted point needs no additional lookup only if it has exactly
  the same three binary64 words as that already-checked crossing.
  Otherwise evaluate it too. Any failed fast check falls back to the
  full trace. No substitution of the initial normal or approximate
  axis threshold.
* **Compact.** Probe only value and availability for the ray and
  emitted-point checks. Same address formula, owner, node order,
  scalar and clamp fallback. Report all actual lookups. This does
  not alter the derivative used for response.

Single reduces tile candidates from 11,644,166 to 4,015,567 on the
R5C input, without removing scalar probes. Axial reduces projection
probes from 16,678,610 to 13,575,888. The smaller compact probe interface
alone changes neither count. None of these counts is a latency estimate.

## Initial screen

Single-worker SDF seconds over 52,337 dynamic calls. No observer, tape
processing, analytic floor, shape setup or live response in the clock.

| Ablation | Forward / reverse s | Ratios to R5C |
|:--|--:|--:|
| R5C | 5.121 / 4.872 | 1 / 1 |
| Single | 4.902 / 4.954 | 0.957 / 1.017 |
| Axial | 4.852 / 4.775 | 0.947 / 0.980 |
| Compact | 4.740 / 4.938 | 0.926 / 1.014 |
| Single + axial | 4.675 / 4.754 | 0.913 / 0.976 |
| All three | 4.500 / 4.693 | 0.879 / 0.963 |

No single change passed the 3% screen in both directions. The combined
variant did, but two pairs of changes had not yet been measured. A
fresh leave-one-out comparison is needed to distinguish a useful
combination from extra complexity.

## Fixed-input confirmation

[Four fresh passes](../../reports/prp02/r5h-confirmation.json)
included all three leave-one-out controls. The combined path had
the lowest median and beat R5C in every comparison. One simpler
variant was faster in one pass; do not infer a universal ranking.

| Variant | Median SDF s | Times faster than R5C, out of 4 |
|:--|--:|--:|
| R5C | 5.003 | — |
| Single + axial | 4.757 | 3 |
| Single + compact | 4.620 | 4 |
| Axial + compact | 4.636 | 4 |
| All three | **4.481** | **4** |

Carry the combination to the next detached screen. This is shared
cloud timing and repeated sampling of the same work, not a new scene,
a measured live gain or a strict maximum-tick pass.

## Controls

The reference, five initial alternatives and two additional pairings matched all raw witnesses,
reduced outputs and semantic counters in the original sequence, and
the separate 44,778,446-byte transfer challenge (SHA-256
`f1697289cca35fabc109d66d1dda78e95b124d1dc1c1f7fe909f20e08495b6c3`).
The existing independent projection test passed 1,724 queries per mode
including 777 interior oracles, sparse owners, edits/reset, axis ties
and ordered errors. The scalar suite passed its 13,632 comparisons and
250 full-trace checks per mode. No altered response drove a World step.

## Reproduction

Use the [R5A build and tape](prp02-cost.md#reproduce). Fresh output:

```bash
set -eu
d=build/r5h; f=reports/gate1-columns; tape=build/r5/export
modes='base single axial compact both all'
for m in base single axial compact; do python3 "$f/pair_exact.py" "$d" "$m" "$m"; done
python3 "$f/pair_exact.py" "$d" both single axial
python3 "$f/pair_exact.py" "$d" all single axial compact
for m in $modes; do
    "$d/$m/run" "$tape" raw > "$d/$m/raw.out"
    for t in projection_cache cycle6_queries collision; do
        c++ -Iinclude -Itests -Isrc -pthread -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
            "tests/test_$t.cpp" "$d/$m"/{collision,manifold}.o \
            build/{world,brickmap,plane,narrowphase_executor}.o -o "$d/$m/$t"
        "$d/$m/$t"
    done
done
python3 "$f/pair_transfer.py" "$d" $modes
python3 "$f/pair_matrix.py" measure "$d" "$tape" $modes
python3 "$f/pair_matrix.py" summary "$d" "$tape" $modes > "$d/results.json"

d2=build/r5h2
for m in base both all; do
    mkdir -p "$d2/$m"
    cp "$d/$m"/{run,collision.cpp,collision.o,manifold.cpp,manifold.o,raw.out} "$d2/$m/"
done
python3 "$f/pair_exact.py" "$d2" single_compact single compact
python3 "$f/pair_exact.py" "$d2" axial_compact axial compact
# Repeat the three test commands above with d=$d2 for these two new modes.
for m in single_compact axial_compact; do "$d2/$m/run" "$tape" raw > "$d2/$m/raw.out"; done
python3 "$f/pair_transfer.py" "$d2" base single_compact axial_compact
modes='base both all single_compact axial_compact'
python3 "$f/pair_matrix.py" measure "$d2" "$tape" $modes --repeat 4
python3 "$f/pair_matrix.py" summary "$d2" "$tape" $modes --repeat 4 > "$d2/results.json"
```
