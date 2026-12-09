# Cycle 4 final results audit

**Gate 1 remains FAIL.** The final run completes all 360 ticks and records an exact reset/replay, but the 216-body pile fails the sleeping, overlap, and timing requirements. The saved evidence passes this independent offline consistency audit: **284 checks passed, zero discrepancies remain**.

Final candidate: `b7853470860729a88fc20f7ca617a00122eb5614` on `research/gate1-baseline`. This audit reads saved evidence and evaluates static geometry only. It does not execute the engine, change physics, or advance a simulation.

## Evidence and method

Primary inputs are the final [CSV](../../reports/cycle4-attempt3-gate1.csv), [JSON summary](../../reports/cycle4-attempt3-gate1.json), [run manifest](../../reports/cycle4-attempt3-gate1.manifest.json), [component-suite record](../../reports/cycle4-attempt3-suite.json), and the [SAT](../../reports/cycle4-attempt3-gate1-peak-sat.json) and [floor](../../reports/cycle4-attempt3-gate1-peak-floor.json) peak snapshots. The audit also reads the matching Attempt 1 and Attempt 2 reports.

The [offline audit script](../../reports/cycle4-final-results-audit.py) produces [machine-readable metrics](../../reports/cycle4-final-metrics.json), including input SHA-256 values. Reproduce this data processing with:

```sh
python3 reports/cycle4-final-results-audit.py
```

The script independently recomputes timing statistics, sums, maxima, percentages, peak attribution, cap checks, architecture checks, source provenance, suite results, and trajectory comparisons. It also enumerates all occupied voxel pairs in each saved SAT peak, without the engine oracle's voxel-range culling, and all occupied corners in each saved floor peak.

### Provenance checks

- The final CSV has exactly 360 rows, ticks 1–360, with consistent 60 Hz simulation times. Every recorded numeric field is finite, and sleeping plus active bodies equals 216 on every row.
- All **34** engine, test, and application source SHA-256 values in the final benchmark manifest match the frozen commit. Attempt 1 and Attempt 2 match their respective 32 and 33 recorded source files.
- The final benchmark executable's current SHA-256 matches its run manifest. All **18** component executables likewise match their individual manifests; all recorded exit codes are zero. Their source hashes match the final freeze, and their recorded tracked worktrees contain no modifications.
- The final suite lists exactly the 18 programs in the frozen Makefile. The older suite records report 16/16 and 17/17 successes; Attempt 1 calls its aggregate flag `all_pass`, while later suites use `pass`.
- The benchmark's recorded exit code is **1**, consistent with its explicit failed gate and empty runtime fault field. Completion and gate qualification are separate recorded facts.

A narrow provenance omission remains in the manifest format: the source-hash enumerator does not include `reports/repro_floor.cpp`, which is the source of the legacy `repro_floor` executable. Its current bytes match the frozen tracked source, its recorded tracked worktree was clean, and its executable hash matches. The audit records the source SHA-256 separately. This executable prints a penetration measurement and returns success below its limit; it does not print a `PASS` label.

## Final gate measurements

All maxima below come from the complete forward run. Ground and SAT observations occur after each completed outer tick.

| Check | Final measurement | Result |
|---|---:|---|
| Completed ticks | 360/360 | Pass |
| Component executables | 18/18 | Pass |
| Exact reset | Recorded true; 0.067241 ms | Pass recorded |
| Exact replay | Recorded 360/360 matching state hashes; mismatch tick −1 | Pass recorded |
| Sleeping at five seconds | 4/216, **1.851852%** | Fail |
| Sleeping after six seconds | 5/216, 2.314815%; never all asleep | Fail |
| Independent voxel SAT overlap | **33.039355126 mm**, tick 357, bodies 46/10 | Fail: 25 mm limit |
| Stored-anchor residual | **30.423034684 mm**, tick 360 | Fail: 25 mm limit |
| Exact occupied-corner floor intrusion | **14.447889962 mm**, tick 337, body 28 | Pass: 25 mm limit |
| Physics median | **162.6716245 ms** | Above budget |
| Physics P99, nearest-rank | **228.444351 ms** | Above budget |
| Physics maximum | **252.143781 ms** | Fail: every step must be below 4.5 ms |
| Geometry discoveries | Four per tick, 1,440 total | Pass: one per substep |
| Mid-solver/final geometry queries and candidate refreshes | All corresponding counters zero | Pass |
| Maximum scalar position correction | 0.005 m | Pass within declared floating-point rounding |
| Maximum per-row body surface correction | 0.005 m | Pass within declared floating-point rounding |
| Maximum actual surface travel | 0.473729035 voxels/substep | Below two-voxel guard |
| Invalid/saturated/outside-band/projection failures | All recorded query error counters zero | Pass observed |

The independent SAT exceeds 25 mm on **36** sampled ticks; the stored-anchor residual exceeds it on **14** sampled ticks. Thus the remaining overlap failure is not limited to one isolated report maximum. The final maximum linear and angular speeds are 3.413148 m/s and 7.856306 rad/s. The full pile has not reached stable rest. Source: [final CSV and summary](../../reports/cycle4-attempt3-gate1.json).

The benchmark reports no full-body crossing below the infinite floor and no nonfinite body state. Its floor-tunneling flag means every occupied corner lies below the plane at a sampled state. Neither that flag nor the end-of-tick SAT observations prove continuous absence of tunneling between samples.

### Reset and replay evidence scope

The frozen benchmark resets the world, compares its canonical state hash to the initial hash, then advances the same number of completed ticks and compares every resulting hash to the forward hashes. The saved record says all 360 comparisons succeeded and records no first mismatch. The source, manifest, and final log agree with that result.

Only the forward per-tick hash stream is archived in the CSV. There is no separate second replay stream to compare offline. This audit verifies the recorded check and its implementation; it does not claim to have independently rerun or reconstructed the complete dynamic trajectory.

## Independent peak reconstruction

The saved peak snapshots match the CSV tick, state hash, depth, and body attribution. Their voxel masks match the immutable benchmark fixture reconstructed from seed `1448040521`, including the orientation RNG draws consumed between chunks.

| Saved geometry | Independent offline enumeration | Recomputed depth | Difference from saved depth |
|---|---:|---:|---:|
| Attempt 2 SAT, tick 339, bodies 64/100 | 12,312 occupied cube pairs; 15 SAT axes | 32.460272151 mm | 0.0 m |
| Attempt 2 floor, tick 332, body 25 | 824 occupied corners | 14.691420657 mm | 0.0 m |
| Attempt 3 SAT, tick 357, bodies 46/10 | 11,232 occupied cube pairs; 15 SAT axes | 33.039355126 mm | 0.0 m |
| Attempt 3 floor, tick 337, body 28 | 856 occupied corners | 14.447889962 mm | 0.0 m |

The final deepest overlapping voxel pair is body 46 voxel `(3,0,4)` against body 10 voxel `(3,4,4)`. Forty-three occupied cube pairs overlap at that frozen pose. For the floor maximum, body 28 voxel `(0,0,3)` has a lowest corner at world `(2.14791189854028, -0.014447889962174077, 3.2676493596794898)`.

These reconstructions use stored occupancy and transforms with ordinary box SAT and plane distances. They use no SDF, contact manifold, or solver state. The sidecars are **static geometric reproductions**: they omit the contact impulse cache and neighboring bodies, and cannot reproduce the dynamic cause of the failure by themselves. Data and exact witness coordinates are retained in the [audit metrics](../../reports/cycle4-final-metrics.json).

## Architecture, correction, and wake accounting

Every CSV row reports four geometry discoveries, zero candidate refresh passes, zero candidate refresh evaluations/admissions/contacts, zero retired candidate-pool storage, and zero position/final SDF or analytical refresh queries. Per-row correction maxima obey both 5 mm caps within the same 64-epsilon rounding allowance used by the gate.

The final run records:

| Counter | Value |
|---|---:|
| Contact-driven wake events | 8 |
| Wake-event ticks and counts | 242: 2; 283: 2; 297: 3; 305: 1 |
| Discarded sleeping contact rows | 3,823 across 95 outer ticks |
| Peak staged-manifold capacity | 403,760 bytes |
| Generated solver contact rows | 1,899,050 |
| Peak simultaneous contacts | 1,532 |
| Position-only corrections | 2,388,754 |
| Algebraic position-anchor updates | 3,798,100 |
| Algebraic final-anchor updates | 475,202 |

The [wake regression log](../../reports/cycle4-attempt3-check-cycle4-wake.log) records the separated-neighbor case with 73/73 replay matches and the speculative-impact/support case with 31/31 matches. The test also checks that a shared floor does not wake an unrelated island. These establish the targeted wake-policy correction; they do not establish convergence of the 216-body pile.

A significant diagnostic remains: **158,089 body/substep discovery-envelope exceedances**, with a maximum ratio of **11.563095**. Actual motion stays under the separate two-voxel hard guard. These are different bounds. Satisfying the hard guard and per-row correction caps does not prove that accumulated movement stays inside the tighter initial contact-discovery envelope. The maximum accumulated correction rates reach 1.937477 m/s of translation and 11.665760 rad/s of rotation. The present evidence does not isolate one cause of these events, so this audit makes no new solver diagnosis.

## Fair comparison of all three candidates

All three reports use the same explicit infinite-plane fixture, 216 bodies, 23,368 dynamic voxels, RNG seed, initial canonical state hash, 60 Hz outer step, four substeps, four velocity iterations, two position iterations, 1.5 mm slop, 0.25 relaxation, 5 mm correction caps, friction 0.7, and zero restitution. All run single-threaded on the reported AMD EPYC 9V74 with compiler 14.2.0 and the frozen build flags.

| Measurement | Attempt 1: solver/fixture redirect | Attempt 2: exact projection cache | Attempt 3: contact-driven waking |
|---|---:|---:|---:|
| Frozen source | `49cec93` | `804f7cd` | `b785347` |
| Completed ticks | 360 | 360 | 360 |
| Components passed | 16/16 | 17/17 | 18/18 |
| Recorded exact replay | 360/360 | 360/360 | 360/360 |
| Sleeping at five seconds | 1/216 | 1/216 | 4/216 |
| Final sleeping | 3/216 | 3/216 | 5/216 |
| Maximum SAT overlap, mm | 32.460272 | 32.460272 | 33.039355 |
| SAT samples above 25 mm | 19 | 19 | 36 |
| Maximum floor intrusion, mm | 14.691421 | 14.691421 | 14.447890 |
| Maximum stored-anchor residual, mm | 19.674031 | 19.674031 | 30.423035 |
| Physics median, ms | 411.238535 | 160.020804 | 162.671625 |
| Physics P99, ms | 474.797819 | 198.580491 | 228.444351 |
| Physics maximum, ms | 729.904341 | 219.776201 | 252.143781 |
| Forward physics total, ms | 136,572.639068 | 53,318.790322 | 54,370.611945 |
| Narrowphase share | 98.346803% | 95.844997% | 95.944361% |
| Reported engine peak, bytes | 55,458,252 | 57,208,140 | 57,604,892 |
| Process peak RSS, bytes | 58,793,984 | 60,215,296 | 60,395,520 |

Inputs: [Attempt 1](../../reports/cycle4-attempt1-gate1.json), [Attempt 2](../../reports/cycle4-attempt2-gate1.json), [Attempt 3](../../reports/cycle4-attempt3-gate1.json), with their corresponding CSVs and manifests.

The cache comparison is strong: **360/360 state hashes and all 21,960 observations across 61 non-cost columns match exactly** between Attempts 1 and 2. The excluded columns are elapsed times, memory, and work counters that the cache changes. The observed median speedup is 2.569907 times while physical output stays identical.

Attempt 3 first differs from Attempt 2 at tick 241 and differs on 120 subsequent state hashes. It increases the five-second sleeping count from one to four and passes the targeted wake regression, but its observed maximum SAT overlap and stored-anchor residual are worse. Its measured median is 1.656547% higher than Attempt 2. There is one timing run per candidate and the trajectories differ, so this percentage is an observation, not a statistically established performance regression.

### Memory and counter comparability

The cache owns 1,706,688 bytes of vector capacity over 216 shapes, excluding embedded vector objects that are already counted in the shape size. It contains 132,048 boundary tiles and zero unavailable-sign tiles in this fixture. Final cache construction records 41,472,000 considered tiles, 42,280,038 node reads, 264,096 scalar probes, and 461.097454 ms of setup work. Cache setup lies outside forward physics timings.

Attempt 3 adds the named transient staged-manifold capacity to its engine-memory metric. Its persistent engine peak after subtracting that per-tick staging is **57,208,140 bytes**, equal to Attempt 2's reported persistent peak. The maximum persistent and maximum staging values occur at potentially different ticks, so their independent maxima should not simply be added. Process RSS includes additional transient allocations and allocator overhead.

`projection_face_tests` changes meaning in Attempt 2: it counts visited cached certificates, including radius/depth rejections. Attempt 1 counts dense-grid candidates after the radius/depth filter. Their totals are not comparable measures of equivalent operations. The saved reports state this distinction explicitly.

## Timing breakdown and remaining scope

These phase percentages are ratios of summed phase times to summed physics time, not averages of per-tick percentages. Observers, serialization, setup, reset, and replay are outside these forward physics totals.

| Final phase | Total over 360 ticks, ms | Mean per tick, ms | Share of physics |
|---|---:|---:|---:|
| Broadphase | 171.961800 | 0.477672 | 0.316277% |
| Narrowphase, including staged discovery bookkeeping | 52,165.536154 | 144.904267 | 95.944361% |
| Solver and final sleep/cache bookkeeping | 1,967.535143 | 5.465375 | 3.618747% |
| Remaining measured tick overhead | 65.578848 | 0.182163 | 0.120615% |
| **Physics total** | **54,370.611945** | **151.029478** | **100%** |

The standard median averages sorted samples 180 and 181. P50/P95/P99 use nearest-rank; for 360 samples P99 is sorted sample 357. This explains the small difference between median 162.6716245 ms and P50 162.669153 ms. The gate itself uses the **maximum**, with a strict `<4.5 ms` criterion. In the final run, 337 of 360 ticks meet or exceed 4.5 ms, P99 is 50.765411 times that budget, and maximum is 56.031951 times it.

The measured non-narrowphase remainder alone averages **6.125211 ms**, with median **6.5507365 ms**. Even removing all measured narrowphase time from these samples would not demonstrate the 4.5 ms budget for the existing trajectory. This arithmetic is a bound on the recorded phase split, not a performance prediction for a different implementation.

A threading-only conclusion is unsupported. Independent overlap, continued motion, failure to sleep, and frequent discovery-envelope exceedances remain alongside the speed gap. The earlier [cost audit](cycle4-cost-audit.md) measured the old dense projector's function hotspots before the cache existed; those function percentages must not be presented as a fresh profile of this final implementation.

**No new physical experiment or fix is authorized by this audit.** The final evidence is internally consistent, the three-candidate cycle is complete, and Gate 1 remains blocked before Gate 2.
