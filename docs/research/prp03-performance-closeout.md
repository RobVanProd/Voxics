# Voxics PRP-03 Performance: two architectural changes, strict Gate 1 not met

[Track contract](prp03-performance.md) · [Native clock results](prp03-atlas-live.md) · [Full distributions, misses and debt](prp03-atlas-tables.md) · [Callback CPU analysis](prp03-atlas-path.md) · [Qualification receipt](../../reports/prp03/performance/a2-verdict.json)

**Keep A2 as a research-only opt-in. Do not announce a timing pass, change defaults or merge it with the Physics track.** All four engineering screens passed. All **360/360** crowded caller ticks across twelve A2 processes were still late. The single worst A2 call was 91.995 ms at tick 83, with no extra counted work and no established cause. No sample was removed. No result for a game frame, Rob's CPU or a console.

The references below are the actual R9 fixed-work build, A1 (impact frontier), and A2 (same frontier plus the shape stencil bank). Each uses R4B physics. Same Dot Cloud host, eight workers, twelve balanced triplets of fresh native processes, all 12,960 original tick rows reconstructed and checked. Times here are **milliseconds**. Typical entries are medians across the 12 relevant process statistics. Tails and counts pool individual ticks.

| Measurement | R9 | A1 | A2 |
|---|---:|---:|---:|
| Tick 34 solver | 5.769 | 3.780 | 4.007 |
| Tick 34 collision, broad + narrow | 8.180 | 8.196 | 7.177 |
| Tick 34 caller | 14.227 | 11.982 | 11.202 |
| 36–65 caller mean | 13.324 | 13.820 | 12.205 |
| 36–65 caller p95 / p99 / max | 18.446 / 30.072 / 39.702 | 18.066 / 29.836 / 45.144 | 15.815 / 24.116 / 33.634 |
| 1–360 caller p95 / p99 / max | 13.301 / 17.611 / 39.702 | 13.420 / 16.248 / 46.305 | 11.639 / 14.794 / **91.995** |
| Full caller ≥4.5 ms, of 4,320 | 1,077 | 1,075 | 1,059 |

The [first attempt](prp03-front-live.md) avoided guaranteed-zero matrix work inside two consecutive, dependent impacts. The [second](prp03-atlas-candidate.md) changed how independent collision field samples are stored and evaluated. It did not speed up the solver relative to A1. It cost an additional 7,083,072 bytes of accounted engine storage on the 216-body layout. GCC x86-64 with AVX-512F/DQ/VL and standard field arithmetic is required for this research option. No global ISA change; the fallback matters.

The strict threshold is **every complete physics tick below 4.5 ms**, not full-run mean time with sleeping ticks. A2 still produced 80–90 consecutive late calls per run. [Separate probes](prp03-atlas-path.md) indicate why another scheduling pass is not justified: even giving away all non-callback work, barriers and 1 µs per callback leaves every measured crowded tick late under a fixed-cost model. Dynamic field pairs consume 87% of the measured callback CPU there. Reserve the [third attempt](../gate1-plan.md#bounded-debugging) until an exact detached architecture demonstrates enough savings **including its own costs**, and can account for the non-collision work. No Gate 2 development.

## Qualification: preserving the R9 outcome, including its failures

* [Physical controls](../../reports/prp03/performance/a2-physical.json): the 12 primary A2 runs and 26 additional native runs match 13,680 R9 physical rows, 76 peak-file fingerprints, all resets and 360-tick replays. All 152 single-bit sequence negatives were detected. The three probe counts and exact charged bank storage are work changes, not trajectory changes. The primary probe counts match the predeclared detached replay row by row. For additional layouts the counts are reconciled against dispatch and total counts, not predicted independently.
* Required pile at 1/2/4/8 workers: all 216 asleep from tick 140, peak independent occupied-cell overlap 22.510046 mm. The stock control still has 210 at 300 and 26.870541 mm peak. Forced awake: zero sleeping. On the eight **original** transfer seeds, horizon still passes only **5/8**. Layout 1 reaches 25.217914 mm; layouts 4 and 7 have 198 asleep at tick 300, then 192 and 198 at 360. This is the intended negative control for unchanged physics, not a claim to have solved the other track's problem.
* [Ordered streams](../../reports/prp03/performance/a2-ordered.json): both passes at 1, 2, 4 and 8 workers match the [R9 reference](prp03-front-controls.md#ordered-contacts-and-impulses). Each 95,981,920-byte stream covers all 1,440 substeps, 63,861 pair calls, 245,488 reduced contacts, 231,400 solver rows including warm, seeded and solved reactions. The ordering is by batch index, not completion time.
* [Regression receipts](../../reports/prp03/performance/a2-regression.json): the separate pair replay checks 6,157,251 raw dynamic witnesses from 52,337 SDF pairs, the reduced output, and the same 11,524 plane calls. The 324,364 raw plane inputs are counted, not individually exported. The 19 compact/full traces and all 24 × 1,000-tick repeated-hit and miss traces matched. Regular column control: persistent sleep at 98 with horizon and 112 without. Both ordinary and corrected forced-horizon suites passed 55 C++ and 10 Python tests each. All 156,743 monitored steps across 38 forced traces retain the earlier event counts.
* [ASan + UBSan](../../reports/prp03/performance/a2-asan.json) with assertions: 12 selected C++ regressions, then a complete four-worker world, exact reset, replay, peaks and all 360 release non-clock rows. Leak detection was disabled. The world exited 1 as expected for the unchanged timing failure. Sanitizer clocks are not benchmark samples.
* The 26 additional native gate processes took 700.43 child CPU seconds and the four ordered observations 77.79, excluding builds, other suites and replays. They used cooperative shared locks, outside the primary timing window. UTC timestamps in the receipts. No human intervention.

## A failed observer was retained, not counted as a pass

The first ordinary suite passed. The first forced-horizon copy passed only 54/55 C++ tests: its extra assertion aborted in the existing [support-cascade control](../../tests/test_gate2_support_cascade.cpp#L300). That test intentionally switches to downward rounding to invalidate a cache. The observer wrongly required stencil eligibility even when [the engine explicitly rejects non-nearest rounding](../../src/collision.cpp#L28).

[Reproduction](../../reports/prp03/performance/a2-rounding.json): leave the test object and all five linked archives byte-for-byte unchanged. Add the same diagnostic print to both temporary World wrappers. Both observed precisely one downward step with stencil unavailable and all other policies enabled. The original assertion aborted (signal 6). The corrected observer requires eligibility **if and only if** the rounding mode is nearest on this supported host. It completed all 5,774 control steps. Then rebuild and rerun the entire ordinary and forced suites in new directories. Reuse the original successful column receipts. No compiled candidate source, original test, simulation rule, limit or primary timing was changed.

## Reproduction

From this report checkout, first cross-check the committed receipts and reconstruct the primary clock CSVs. These are consistency checks, not a substitute for native replay.

~~~sh
p=reports/prp03/performance
python3 "$p/atlas_verdict.py" | cmp - "$p/a2-verdict.json"
python3 "$p/atlas_tables.py" | cmp - docs/research/prp03-atlas-tables.md
~~~

Use the three [clean frozen roots](prp03-atlas-live.md#source-clock-and-processing-identity) and [primary and 26 control commands](prp03-atlas-candidate.md#reproduce). For the retained R9 tapes and ordered reference see [A1 reproduction](prp03-front-controls.md#reproduction); the multi-gigabyte inputs are not embedded in a receipt. Keep control runs away from live clock windows.

~~~sh
TOOLS="$PWD/$p"
python3 "$p/atlas_controls.py" build/a2-ordered.json --ordered "$G" build/a1-contact build/a2-contact
python3 "$p/atlas_controls.py" build/a2-physical.json --physical build/a2-raw "$HIST"
python3 "$p/a1_regression.py" "$G" build/a2-reg "$HIST" --atlas \
  --run columns suites repeated reduced pairs --publish build/a2-regression.json
(cd "$G" && bash "$TOOLS/asan_probe.sh" --atlas >build/a2-san.log 2>&1)
python3 "$p/asan_receipt.py" "$G/build/prp03-asan-atlas" "$G/build/a2-san.log" \
  build/a2-raw/prp03-a2-pair-h-4-0-g build/a2-asan.json
~~~

To diagnose the historical observer specifically, use the [earlier driver](https://github.com/RobVanProd/Voxics/blob/7bbb9dc547233531e4d53d7ffa576110a53a14f6/reports/prp03/performance/a1_regression.py) with an isolated copy of G and `--atlas --run suites` (expected abort in its forced copy), then run `python3 "$p/atlas_rounding.py" OLD_OUTPUT/forced FRESH_DIRECTORY`. This negative is not a step in normal qualification.
