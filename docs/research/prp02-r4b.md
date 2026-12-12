# R4B: full pile and transfer controls now pass together; speed still fails

**Research option only, not a qualified game build.** All **216 pieces**
slept continuously from tick 140 (2.333 s) through 360. Peak independent
occupied-cube overlap was **22.510046 mm** (limit 25). Both repeated
impacts passed with the original displacements, including the test that
rejected R4A. But 101 steps still reached or exceeded 4.5 ms with eight
workers. Passing the physics part does not qualify Gate 1.

[Mechanism and prerequisite suite](prp02-horizon.md) ·
[Full matrix](../../reports/prp02/r4b-matrix.json) ·
[Control and job census](../../reports/prp02/r4b-compare.json) ·
[No-sleep check](../../reports/prp02/r4b-nosleep.json) ·
[Motion bounds](../../reports/prp02/r4b-motion.json)

## Observations

Unchanged infinite-plane-v2 seed, four substeps. Each configuration had
exact initial reset and 360/360 matching replay hashes at each worker
count. The 1, 2, 4 and 8 worker trajectories matched within configuration
on all hashes and non-timing, non-storage fields. The fresh stock
controls reproduced the original archived failures. Independent 4-worker
observer outputs match the gate each tick, including solver counts, SAT
and contact activity. Three reduced runs match corresponding full-world
body and cache projections. The tapped full run matches the direct run.

| Frozen 216-body control | Stock | R4B |
|---|---:|---:|
| Sleeping at ticks 300, 360 | 210, 210 | 216, 216 |
| Occupied SAT peak at 34 (mm) | 26.870541 | 22.510046 |
| Floor intrusion at 35 (mm) | 6.022347 | 6.022347 |
| Max solver depth at 34 (mm) | 10.687298 | 10.687298 |
| Max actual motion per substep (voxels, cap 2) | 0.363891 | 0.363891 |
| Forecast overrun body/substeps | 791 | 795 |
| Warm / solver rows | 435,155 / 471,118 | 207,799 / 231,400 |
| Warm fraction | 92.37% | **89.80%** |
| Pair calls | 129,980 | 63,861 |

The decline in warm reuse is real. The separate six-cube test, where
the greater-than-90% condition applies, achieved 90.983%. R4B seeded 133,736 retained
rows including 131,684 correspondences. Of 5,591 attempted slow solves,
5,566 six-link and 4 five-link jobs succeeded; 21 exhausted the bounded
solver, falling back without partially applying the seed. No shorter
job applied. All five impact jobs succeeded (two at tick 25, one at 31,
two at 34). Interaction, motion, finite-state, floor, correction caps,
discovery and zero geometry refresh checks passed. The distinct hash
domain means cross-configuration hash equality is neither expected nor
claimed.

**Try to break the interpretation.** Disabled sleeping through all 360
ticks at 4 workers: not one body slept. The maximum physical speed over
ticks 301–360 fell from 0.226334 to 0.004970 m/s and angular speed from
0.247507 to 0.011664 rad/s. Maximum SAT in that tail fell from 4.405 to
1.960 mm. The result is not just the sleep flag; it still takes 8,622
accepted load solves in that last second without sleep.

[Between-phase diagnostic](prp02-motion.md) repeated on R4B, ticks 1–40
only. The net four additional forecast overruns comprise 778 shared,
17 new and 13 removed events. Bounds on peak dynamic overlap were
23.588–23.637 mm after rounding the endpoints; the maximum witness was
immediately after integration at 35.0. Floor stayed below 9.429 mm.
No overlap indicated on 11,216,811 unqueried intervals, none unresolved.
The same queried but rowless 0.356 mm event persists on 10/46 at 24.0.
This depends on piecewise interpolated poses and numerical assumptions,
not a general continuous collision guarantee.

## Cost and bottleneck

One fresh serial pair per worker count, reversing order at each count;
all 360 steps, independent SAT timer excluded. Shared cloud AMD EPYC,
GCC 14.2.0, Release. Times in milliseconds. Median averages the central
samples; P99 nearest rank. Some maxima include large host delays;
the timing test is **not** passed by ignoring them.

| Workers | Mode | Median | P95 | P99 | Max | Active median | Steps ≥4.5 |
|---:|---|---:|---:|---:|---:|---:|---:|
| 1 | stock | 38.752 | 127.753 | 138.012 | 158.264 | 38.752 | 288 |
| 1 | R4B | 0.709 | 115.119 | 135.771 | 232.566 | 54.321 | 118 |
| 2 | stock | 18.580 | 66.654 | 77.264 | 86.377 | 18.580 | 275 |
| 2 | R4B | 0.699 | 62.708 | 70.432 | 75.472 | 33.421 | 117 |
| 4 | stock | 11.794 | 37.755 | 41.036 | 42.088 | 11.794 | 276 |
| 4 | R4B | 0.738 | 39.361 | 42.157 | 44.280 | 17.475 | 105 |
| 8 | stock | 8.693 | 24.352 | 26.030 | 66.560 | 8.693 | 246 |
| 8 | R4B | 0.700 | 24.717 | 29.235 | 35.708 | 14.092 | 101 |

The eight-worker all-tick cost falls from 3,856 to 2,070 ms mainly
because the pile rests sooner. Over the same **first 100 ticks**, both
miss the cap 77 times. Total 1,668.83 → 1,644.73 ms; narrowphase
1,313.93 → 1,223.41 ms for 64,053 → 56,349 pair calls; solver
295.68 → 372.40 ms. Across the run, R4B's solver **alone** costs
≥4.5 ms on 48 ticks, and time outside narrowphase does so on 56.
A faster collision kernel alone cannot eliminate this observed miss.
One-worker max worsened, and P99 at eight workers worsened too.

## Reproduction

Use [prerequisites](prp02-horizon.md#reproduce). In the clean checkout
keep the matrix separate from every other benchmark and compilation.
Diagnostic runs after the matrix are not timing evidence.

```sh
set -e
f=reports/gate1-columns
d=build/r4b
m=build/prp02-r4b
python3 "$f/live_matrix.py" prp02-r4b --horizon
"$d/observe" full 4 --research-load-horizon > "$d/reduced/full-4.trace"
python3 "$f/live_gate.py" "$m" --observations "$d/reduced" --horizon > "$d/matrix.json"
python3 "$f/rubble_probe.py" "$d/with-pile" --run "$d/research" --horizon \
  --full-trace "$d/reduced/full-4.trace" > "$d/compare.json"
python3 "$f/motion_capture.py" "$d/motion" --horizon
python3 "$f/motion_audit.py" "$d/motion" "$m" > "$d/motion.json"
mkdir "$d/nosleep"
for mode in stock block; do
  flags=()
  if [[ "$mode" = block ]]; then flags=(--research-load-horizon); fi
  lab=prp02-r4b-nosleep-$mode
  rc=0
  python3 scripts/run_gate.py --threads 4 --no-sleep --label "$lab" "${flags[@]}" || rc=$?
  test "$rc" -eq 1
  mv reports/"$lab"* "$d/nosleep/"
done
python3 "$f/no_sleep.py" "$d/nosleep" --label prp02-r4b-nosleep --horizon > "$d/nosleep.json"
```

To verify the two solver-related miss counts, use the block-8 CSV and
count rows with solver_ms ≥4.5 and physics_ms − narrowphase_ms ≥4.5.
Timings and manifest metadata vary; do not require those digests to
match in a fresh environment. All 8 official gate exits remain 1.
