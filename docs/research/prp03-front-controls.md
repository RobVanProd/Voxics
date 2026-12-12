# A1: preserve the R9 contacts, not just the sleep count

[Live clocks and decision](prp03-front-live.md) · [Ordered stream receipts](../../reports/prp03/performance/a1-ordered.json) · [Physical matrix](../../reports/prp03/performance/a1-physical.json) · [Control evidence](../../reports/prp03/performance/a1-regression.json)

**Keep as a research-only opt-in. Strict Gate 1 remains failed.** No new physical differences found for the A1 impact frontier. In particular, this Performance checkout still fails three original transfer layouts exactly like R4B. It does not contain or evaluate the other track's proposed changes.

## Ordered contacts and impulses

A separate passive build copies each returned manifold as it enters the ordered merge, including empty calls and contacts later discarded for sleeping bodies. For every solver row it serializes the full contact, key/revisions, warm reaction and flags, restitution, slop, margin and offset, then each seeded and solved reaction. Worker callbacks write disjoint indexed slots, never an arrival-ordered log. The caller drains those slots in row order. No raw struct padding, timestamps or pointers.

| Per 360 ticks, per stream | Count |
|---|---:|
| Substeps | 1,440 |
| Pair calls | 63,861 |
| Ordered reduced contacts | 245,488 |
| Rows after 14,088 sleeping-contact discards | 231,400 |
| Serialized bytes | 95,981,920 |

Both R9 and A1, at 1, 2, 4 and 8 workers, first run and in-world reset/replay: all **16 streams** compared equal byte for byte. SHA-256 for each was `40721e3ed27ae17c623c06ed53b7bf155de039edd4e58a30e761369c48df990a`. A one-bit comparator control was detected. State hashes match every tick. Separate detached call replay checked all 6,157,251 raw SDF contact records (52,337 SDF pairs), reduced output and semantic counters, plus 11,524 analytic plane calls. The 324,364 raw plane inputs are counted, not individually exported. One-ULP and feature-ID mutations failed equality. No intrusive clocks are used for timing claims.

## Controls

* The 8 primary A1 observations plus 26 additional candidate runs matched the corresponding archived R9 fixed-work runs: all **12,240** non-clock rows (including workload, exact memory counters and state), all resets and 360-tick replays, 68 peak SAT/floor file hashes. First verify every historical bundle against its already-published receipt. Flip one bit in state-sequence checks at 0, 34, 300 and 360 for each run: all 136 negatives detected.
* Required layout: horizon at 1/2/4/8 workers, stock at 1/2/4/8, no-sleep at 4. All 216 settled by 140 on horizon; stock still has 210 asleep at 300 with 26.871 mm peak overlap. No-sleep has zero asleep throughout. Six compact controls (stock, one and four workers with horizon) and the 216-body four-worker observer matched all 19 archived traces, including caches. The separate regular column persisted asleep from 98 with the horizon and from 112 without it.
* Transfer: eight additional layouts, stock and horizon, plus the prespecified four-worker repeat of layout 1. R4B still passes 5/8 physically. Layout 1 (2715700530): peak 25.217914 mm, over 25 mm. Layouts 4 (3099365970) and 7 (3198647345): 198 asleep at 300, then 192 and 198 at 360. No reclassification or threshold change.
* Both the ordinary test invocation on the new build and the separate forced-horizon adapter passed 55 C++ tests and 10 Python checks each. The latter observed 156,743 steps over 38 test traces, with the old counts preserved. These are existing regressions only. The repeat-hit, miss and second-miss fixtures matched archived exact traces across two policy settings × one/four workers × two passes × three layouts (24 × 1,000 ticks). They do not themselves trigger a turnover seed.
* Controls used cooperative **shared** locks, not timing windows. 2026-12-12 13:10:12–13:24:04 UTC, in gaps and after the timed run. The additional gate processes consumed 807.80 child CPU seconds, ordered observations 168.17 s, excluding builds, ordinary/forced suites, and detached replays. No human intervention. The control driver initially applied the ordinary sleep-enabled check as well as the explicit no-sleep check. Corrected only this redundant validator and verified the **original** no-sleep capture. A pre-launch column check saw the last benchmark's temporary output and refused to start on that dirty checkout; waited for the clean tree. No timed samples replaced.

## Reproduction

Use clean R and F as [frozen here](prp03-front-candidate.md), with those two builds already made. HIST is the retained PRP‑02 build directory, specifically its [fixed-work matrix and controls](prp02-r9-controls.md#reproduce-full-challenges) and [pair export](prp02-cost.md#reproduce). The published fingerprints are verification receipts, not copies of the multi-gigabyte tapes. Run in fresh output directories; keep shared controls separate from clock comparisons.

~~~sh
p=reports/prp03/performance
python3 "$p/contact_audit.py" build/a1-contact --build "$R" "$F" \
  --run R1 F1 R2 F2 R4 F4 R8 F8 --publish build/a1-ordered.json
python3 "$p/physical_checks.py" build/a1-raw "$HIST" --output build/a1-physical.json
python3 "$p/a1_regression.py" "$F" build/a1-reg "$HIST" \
  --run columns suites repeated reduced pairs --publish build/a1-regression.json
~~~

Use the current control driver for fresh observations; the A1 engine tree itself remains frozen.
