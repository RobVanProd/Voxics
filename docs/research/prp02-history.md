# R5Q: two streams, one impulse epoch

R5P measured 0.44 ms per crowded tick inside cache maintenance.
Can the same cache be built by a sorted merge, without a tree node
allocation per contact at every substep?

## Contract

At this boundary the old cache and hydrated constraints are
already sorted by full physical feature key. Carry an old reaction
only if both endpoints are static or asleep, the pair was not
queried, and both shape revisions match. Bring in new reactions
only at or inside the original margin. Preserve link observation
even for an outside-margin row. A conflicting key must raise the
same duplicate error; a vanished contact must not survive from an
earlier round. The two candidates both merge these ordered inputs,
one into a hinted map, one into an ordered vector. Both release
the old owner inside the timed transition.

[Ordered history](../../reports/gate1-columns/ordered_history.hpp)
· [Separate map oracle](../../reports/gate1-columns/history_challenge.cpp)
· [Measured results](../../reports/prp02/r5q-history.json)

Immutable range reads are key comparisons, not arithmetic matches.
The vector variant reserves up to old size + new rows, with both
old and new allocations present during the merge. This trades
node churn for a contiguous transient buffer. It is only an
**intra-step** proposal. It does not change the representation of
the public step boundary cache, state hash, snapshot or rollback.

## Adversarial controls

A standalone, two-pass map implementation checked 4,096 generated
cases against each candidate. 1,633 succeeded; 2,463 deliberately
conflicted and had to reject without replacing the old map.
2,101,698 range checks covered hits, misses and feature gaps.
Of the old entries the oracle rejected 46,768 for stale revision,
74,290 for previous query, 38,437 for motion and carried 21,029;
the categories are first-match. 50,893 fresh rows were exactly at
margin and 50,905 one representable value beyond it. Signed zeros
are checked by encoding all 13 stored values in each entry.
A separate reversed-key append had to fail on the vector.

The wider [R5P replay](prp02-post.md) also checks actual pre/post
boundary data, including the coupled initializers' history reads.
It excludes all pair queries and hydration, which may see different
lookup costs. The pre-call map-to-vector conversion and the final
public map are outside the timed interval; both are needed in a
live build.

## Reproduce

Use the verified R5P inputs and hybrid run:

```bash
set -eu
f=reports/gate1-columns; d=build/r5q; t=build/r5p/export
mkdir -p "$d/hybrid"
cp build/r5p/hybrid/{run,verify*.out} "$d/hybrid/"
for m in hinted flat; do
    python3 "$f/history_variants.py" "$m" "$d/$m"
    for n in 1 8 2 4; do
        "$d/$m/run" "$t/post.bin" "$n" >"$d/$m/verify$n.out"
    done
done
c++ -std=c++20 -O3 -DNDEBUG -ffp-contract=off -Wall -Wextra -Wpedantic \
    -Iinclude "$f/history_challenge.cpp" -o "$d/check"
"$d/check"
python3 "$f/post_matrix.py" measure "$d" "$t" build/prp02-r4b hybrid hinted flat --repeat 6
python3 "$f/post_matrix.py" summary "$d" "$t" build/prp02-r4b hybrid hinted flat --repeat 6 >"$d/results.json"
```

## Timing and decision

Median crowded-window time in ms per nominal tick across six
interleaved processes. Whole-response ratios use *paired* run
times, not ratios of the two unpaired medians.

| At 8 workers | Cache only | Complete response | Paired ratio | Wins |
|:--|--:|--:|--:|--:|
| R5P hybrid | .426 | 2.662 | 1 | — |
| Hinted map | .388 | 2.664 | .975 | 3/6 |
| Ordered vector | .141 | 2.566 | .904 | 4/6 |

The vector passes the 5%/5% median rule (one-worker .989);
the map does not. At four workers the vector won all six, median
ratio .926. Eight-worker quiet-only ratio .482 and whole-run
ratio .799 over the entire recorded response.

**Provisional only:** the 8-worker crowded ratios range .588–1.066,
and the two unpaired 8-worker medians differ by less than 5%.
One 1-worker pair regressed 26%, despite the overall median. A
separate confirmation is warranted before accepting the extra
data structure. No change to the World.
