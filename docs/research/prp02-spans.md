# R5Y2: pass a view of earlier contacts instead of copies

[Span helper](../../reports/gate1-columns/prior_span.hpp)
· [Independent challenge](../../reports/gate1-columns/span_challenge.cpp)
· [Serial staging receipt](../../reports/prp02/r5y2-spans.json)

Combine the [two sorted-index controls](prp02-front.md)
that improved the crowded staging measurement but missed the
whole-window bar. Combined uses the earlier sorted vector as
the query membership set and merges active pairs with prior
history ranges once, then copies each range to scratch. View
removes the copy and passes a pair of read-only iterators and
reference proxies to the original guarded matcher. The cache
and its iterators must remain unchanged until the last pair
has been consumed. The shared order is full cache key, not
feature ID alone.

All five modes matched all 360 ticks of counters and all 1,440
substeps of query and row checks. In addition to the 20 existing
negative tests, every mode rejected an injected duplicate
physical identity with `DUPLICATE_CONTACT_CACHE_FEATURE`.

A second harness sampled 4,096 independent maps of up to 120
body pairs each. All 368,407 queried and 123,113 absent membership
checks agreed with set lookup. Checking against the compiled R4B
matcher gave 315,133 matching successful cases and 53,274 identical
exceptions under oversize or invalid histories. Eligible matches
covered 496,664 warm and 763,463 cold rows. All 315,133 deliberately
corrupted successful outputs failed equality.

## Reproduce

Same original exports and compiler as R5Y. Fresh build:

```bash
set -eu
f=reports/gate1-columns; d=build/r5y4
modes='map ordered ranges combined view'
for m in $modes; do
    python3 "$f/front_variants.py" "$d/$m" "$m"
done
python3 "$f/front_matrix.py" check "$d" $modes
for m in $modes; do
    if "$d/$m/run" build/r5p/export/post.bin build/r5/export/calls.bin verify duplicate \
       >/dev/null 2>"$d/$m/dupe.log"; then exit 1; fi
    grep -x DUPLICATE_CONTACT_CACHE_FEATURE "$d/$m/dupe.log"
done
c++ -std=c++20 -O3 -DNDEBUG -ffp-contract=off -Iinclude -Itests -Isrc -I"$f" -I"$d/view" \
    "$f/span_challenge.cpp" build/{brickmap,world,plane,collision,manifold,narrowphase_executor}.o \
    -pthread -o "$d/challenge"
"$d/challenge"
python3 "$f/front_matrix.py" measure "$d" $modes
python3 "$f/front_matrix.py" summary "$d" $modes >"$d/results.json"
```

## Selection

Same timing limitations as R5Y. Milliseconds, medians of six
serial process means with pair order alternated by process.
Phase columns are for ticks 36–65; all is 360 ticks. Ratios
are median paired total times vs Ordered, with number of wins.

| Mode | All | Crowded | Broad | Staging | Wake | Hydrate | Sort | All ratio | Crowded ratio |
|:--|--:|--:|--:|--:|--:|--:|--:|--:|--:|
| map | 0.3337 | 1.1941 | 0.3458 | 0.2241 | 0.0037 | 0.4961 | 0.1235 | 1.0039 (3) | 1.0565 (2) |
| ordered | 0.3195 | 1.0880 | 0.3039 | 0.2029 | 0.0038 | 0.4603 | 0.1231 | 1.0000 (0) | 1.0000 (0) |
| ranges | 0.2936 | 0.9258 | 0.2835 | 0.1766 | 0.0049 | 0.4498 | 0.0069 | 0.8997 (5) | 0.7964 (6) |
| combined | 0.2777 | 0.9056 | 0.2965 | 0.1242 | 0.0040 | 0.4620 | 0.0079 | 0.8902 (6) | 0.7858 (6) |
| view | 0.2738 | 0.8377 | 0.2962 | 0.1143 | 0.0037 | 0.4112 | 0.0075 | 0.7993 (6) | 0.7074 (6) |

All three alternatives cleared 8% median and 5/6 paired wins on
both windows. **View** had the best paired ratios. Combined was
within 3% of its absolute whole-window time, but not the crowded
time. Carry View to a joined front-end check, not live promotion.
The ranges-only comparison also improved relative to the earlier
run. The map control slowed, too. These are small absolute gains
on a shared host; do not combine unpaired medians across runs.
