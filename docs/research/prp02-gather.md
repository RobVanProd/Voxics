# R5W2: isolate buffering from the witness packet

The [four-point routine](prp02-sample-quad.md) did not clear
the serial threshold, but its gather-only control did. Was that
paid for by AVX2 and the R5T witness, or by deferring work
until after a short run of in-bounds tests? Compare both to
the same generic R5L discovery. The plain variant uses the
original generic field function even in the tail, with no
AVX2 flag. The gather variant retains the prior R5T witness
and AVX2 flag; neither variant vectorizes across positions
explicitly.

[Plain control](../../reports/gate1-columns/gather_plain.py)
· [Parallel timing receipt](../../reports/prp02/r5w2-gather.json)

Build from R5W artifacts. Both buffered variants match R5A
raw and reduced outputs, original probe counts and sparse
challenges. Use the R5K two process orders, four passes per
mode for each worker count. This is pair dispatch only;
it excludes history construction, CPU response, integration
and the other pieces of a real frame.

```bash
set -eu
f=reports/gate1-columns; d=build/r5w
python3 "$f/gather_plain.py" "$d/base" "$d/plain"
"$d/plain/run" build/r5/export raw >"$d/plain/raw.out"
python3 "$f/pair_transfer.py" "$d" base plain
python3 "$f/alias_variants.py" transfer "$d" base plain
dest=build/r5w2
python3 "$f/dispatch_replay.py" build "$dest" "$d/base" "$d/plain" "$d/gather" build/r5x/flag build/r5x/wave
modes='base plain gather flag wave'
python3 "$f/dispatch_replay.py" measure "$dest" $modes
python3 "$f/dispatch_replay.py" summary "$dest" $modes >"$dest/results.json"
```

The [adaptive queue](prp02-queue.md) and its flag-only control also
met the serial screen, so they are included in the same paired
comparison. The 8-worker paired thresholds are 3% for plain and
5% for explicit AVX2 with three of four wins on both crowded
and all-tick means, and no regression in either median of
1-worker means.

## Fresh dispatch results

Per-tick milliseconds. Median over four comparable passes;
means on the crowded window (36–65) or all 360 ticks as
labeled. The three tails use all ticks at eight workers.
Only "Largest" is an individual observation.

| Mode | 1w crowded | 8w crowded | 8w all mean | P95 | P99 | Max | Largest @ tick |
|:--|--:|--:|--:|--:|--:|--:|--:|
| base | 56.969 | 8.222 | 1.625 | 7.789 | 9.471 | 12.745 | 15.878 @ 65 |
| plain | 57.634 | 7.972 | 1.625 | 7.959 | 9.080 | 12.159 | 13.326 @ 62 |
| gather | 55.696 | 8.784 | 1.803 | 8.506 | 11.258 | 21.155 | 42.148 @ 69 |
| flag | 57.016 | 8.320 | 1.667 | 8.102 | 10.196 | 12.895 | 14.896 @ 78 |
| wave | 54.367 | 7.862 | 1.607 | 7.743 | 9.351 | 13.773 | 36.853 @ 86 |

| Mode | Paired 8w crowded ratio (wins) | Paired 8w all ratio (wins) |
|:--|--:|--:|
| Plain | .969651 (3/4) | 1.018867 (2/4) |
| Gather | 1.060140 (2/4) | 1.099721 (1/4) |
| AVX2 flag | .995543 (3/4) | 1.025901 (0/4) |
| Wave | .966883 (4/4) | 1.012047 (1/4) |

Medians of paired ratios can differ from ratios of medians.
The wave arm won all four crowded comparisons but **not enough**
for the 5% floor; it won only one full-sequence comparison. The
plain control met the 8-worker crowded threshold but failed the
full window and was slightly slower at one worker. None meet
the preregistered criteria. Keep the **generic R5L** kernel as
the preferred discovery component. Move the question to the
unmeasured gap between kernel setup and solver rows, not further
packet tuning on these same samples.
