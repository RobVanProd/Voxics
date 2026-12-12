# R5Y: between the geometry and solver clocks

The [dispatch measurement](prp02-dispatch.md) begins with
prepared pair inputs. The [response measurement](prp02-post.md)
begins with sorted, warm-started solver rows. Their sum is not
the cost of a frame. Replay the work at either end of geometry
using two independent exports of the unchanged R4B trajectory.

[Harness](../../reports/gate1-columns/front_replay.cpp)
· [Source extraction](../../reports/gate1-columns/front_variants.py)
· [Options](../../reports/gate1-columns/front_options.py)
· [Receipt](../../reports/prp02/r5y-front.json)

## Can the frozen states legitimately be joined?

The post tape records a body after discovery, before any new
inertia calculation, gravity or impulse. On this specific
R4B run contact wakes are zero in the independently recorded
CSV. No object is edited, and floor support is off. Therefore
discovery may change neither the recorded pose nor the body's
sleep flag/timer here. **Not true of general scenes.** Reject
any nonzero wake trace and check every regenerated body's
travel, row, cache, pose, velocity, path and physical group
against that same substep's immutable post input. Reload the
next substep from disk, never from the test result.

Recreate the 23,368 occupied cells from the original seed and
validate shape revisions, unit and radius. Derive bounds with
the original surface-voxel arithmetic rather than constructing
new distance fields. At the start of each tick, reconstruct
links from distinct retained cache pairs. Include them in the
candidate graph across all four discoveries. Check the complete
ordered pair set against both exports, including skipped and
empty substeps. A different graph producing identical ordered
queries would not be observable through this check.

For each pair build both unrounded transforms, discovery and base
margins and prior identity hints. In checked runs compare each
word to the R5A call record. **Do not run collision.** Supply
that call's original selected manifold instead. Merge in pair
order, test waking, compute cache matches, restitution, rotated
offsets, warm impulse transport and row order. Compare the
whole resulting row packet against R5P, and all 19 printed
counter/aggregate fields including warm sums as binary64
against the original CSV. Wrong-transform, wrong-margin,
wrong-prior-feature and wrong-row injections must each fail
at the expected comparison, not simply crash.

## Limits and controls

Serial only. The timed record omits exact input-word comparison
at the injection point but requires materialized query inputs;
output words and counters remain checked outside the clock. It
does not include shape/fixture setup, disk reads, reconstructing
the initial cache, the geometry kernel, per-contact telemetry
of that kernel, parallel dispatch, solve, integration or sleep.
The staging phase includes a copy of the recorded manifold, and
all decoder memory remains resident. This is an isolated
comparison, not a phase to add to another benchmark. In
particular paired clocks do not predict parallel scaling.

| Mode | Difference |
|:--|:--|
| Map | Original ordered tree cache; baseline extracted loops |
| Ordered | R5Q sorted contiguous history; same physical key order |
| Local | Ordered + one reusable previous-row vector, order each cohort before appending another |
| Ranges | Local + merge sorted pair/history lists once before query setup; reuse the index at hydration |
| Vector | Local + move the already sorted query list instead of reinserting all its pairs into a tree |
| Fixed | Vector + capacity-checked 8×8 inline correspondence edges in place of a per-manifold heap allocation |

Every eligible pair is unique and sorted by (a,b); all solver
rows in its cohort begin with those key fields. Concatenating
locally sorted cohorts therefore produces the same global key
order. The original adjacent-key duplicate exception is retained.
An inline buffer needs at most 64 slots because the original
matcher rejects either input count above eight before writing
edges. No tolerance or tie-breaking rule changes.

## Reproduce

Requires R4B Make objects, R4B single-worker matrix CSV and
R5A/R5P tapes. Matching SHA-256 pins and the source hash are
checked. Use a fresh build directory.

```bash
set -eu
f=reports/gate1-columns; d=build/r5y2
modes='map ordered local ranges vector fixed'
for m in $modes; do
    python3 "$f/front_variants.py" "$d/$m" "$m"
done
python3 "$f/front_matrix.py" check "$d" $modes
python3 "$f/front_matrix.py" measure "$d" $modes
python3 "$f/front_matrix.py" summary "$d" $modes >"$d/results.json"
```

The additional [adversarial cache test](../../reports/gate1-columns/front_challenge.cpp)
compares the generated matcher with unchanged compiled R4B object
code, using the private test accessor only. It never invokes a
World step. Add after building the fixed variant above:

```bash
c++ -std=c++20 -O3 -DNDEBUG -ffp-contract=off -Iinclude -Itests -Isrc -I"$f" -I"$d/fixed" \
    "$f/front_challenge.cpp" build/{brickmap,world,plane,collision,manifold,narrowphase_executor}.o \
    -pthread -o "$d/challenge"
"$d/challenge"
```

## Results and decision

All six modes agreed over 63,861 pair inputs, 245,488 retained
contacts (14,088 discarded as sleeping), 231,400 hydrated solver
rows and 207,799 warm starts. All 24 mutations failed in their
expected place. The generated fixed-capacity matcher agreed with
the compiled reference on 51,897 valid cases and 13,639 matching
exception categories and texts. All 2,048 dense 8×8 tie cases
matched; every valid case detected an assignment or distance
mutation.

Clock values in milliseconds: medians of six process means
with alternating process order. All uses 360 ticks. The other
phase columns and crowded total use ticks 36–65. Local ordering
counts in hydration; the sort column still includes global
duplicate detection. Ratios are paired vs Ordered with wins
in parentheses; medians of phases need not sum to the median
total. The receipt includes P95/P99/max for each window.

| Mode | All | Crowded | Broad | Staging | Wake | Hydrate | Sort | All ratio | Crowded ratio |
|:--|--:|--:|--:|--:|--:|--:|--:|--:|--:|
| map | 0.2938 | 1.0567 | 0.2863 | 0.2124 | 0.0036 | 0.4486 | 0.1112 | 1.0772 (1) | 1.0786 (1) |
| ordered | 0.2762 | 0.9915 | 0.2586 | 0.1867 | 0.0034 | 0.4321 | 0.1108 | 1.0000 (0) | 1.0000 (0) |
| local | 0.2789 | 0.9247 | 0.2784 | 0.1892 | 0.0035 | 0.4471 | 0.0068 | 1.0057 (3) | 0.9294 (5) |
| ranges | 0.2541 | 0.8641 | 0.2634 | 0.1533 | 0.0035 | 0.4298 | 0.0068 | 0.9404 (6) | 0.8614 (6) |
| vector | 0.2638 | 0.8731 | 0.2594 | 0.1416 | 0.0038 | 0.4559 | 0.0072 | 0.9375 (4) | 0.8938 (6) |
| fixed | 0.2762 | 0.9485 | 0.2596 | 0.1689 | 0.0039 | 0.5092 | 0.0074 | 0.9996 (3) | 0.9710 (5) |

**No individual variant cleared the 8% and five-win bar in both
windows.** The sorted ranges reduced the crowded mean by about
14% paired but the whole mean by only 6%. Inline edges failed
to help; avoid their larger stack footprint. The range and
vector variants remove different searches and both beat the
crowded threshold. Test their interaction and a direct view of
a sorted prior cohort, with a separate sorted-data challenge.
The raw clocked staging result is less than a millisecond on
average. It cannot close the observed discovery gap by itself.
