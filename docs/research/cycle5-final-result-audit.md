# Cycle 5 final result audit

## Verdict

The frozen final engine is `2b21edcf97fcdddf23c7404e686efdb93a9fd7fd`.
The six-cube prerequisite passes and all 22 component executables pass.
The 216-body Gate 1 test still **fails overlap, sleeping and physics time**.
All three authorized physical candidates have been used. This audit does not
authorize another repair or progression to Gate 2.

The audit read the existing CSV, JSON, source, binary and manifest evidence.
It did not execute a physics benchmark, change production code or change a
threshold. Its script performs 199 evidence-consistency checks. Those checks
all pass; that result means the reports agree with their recorded evidence,
not that Gate 1 passes.

Primary evidence:

- [Final full-pile JSON](../../reports/cycle5-attempt3-gate1.json),
  [CSV](../../reports/cycle5-attempt3-gate1.csv), and
  [run manifest](../../reports/cycle5-attempt3-gate1.manifest.json).
- [Final column JSON](../../reports/cycle5-attempt3-column.json),
  [tick CSV](../../reports/cycle5-attempt3-column-ticks.csv),
  [body CSV](../../reports/cycle5-attempt3-column-bodies.csv), and
  [run manifest](../../reports/cycle5-attempt3-column.manifest.json).
- [Component suite](../../reports/cycle5-attempt3-suite.json).
- [Machine-readable audit](../../reports/cycle5-final-result-audit.json) and
  [reproduction script](../../reports/cycle5-final-result-audit.py).

## Exact remaining gaps

The full-pile pass conditions remain those in the frozen
[benchmark source](../../apps/gate1_bench.cpp). In particular, the 4.5 ms
condition applies to the **maximum measured physics step**, not just P99.
The independent overlap limit is inclusive at 25 mm; the timing limit is
strictly below 4.5 ms. All 216 bodies must sleep by tick 300 and stay asleep
through the end of the 360-tick run.

| Check | Required | Measured | Verdict |
|---|---:|---:|---|
| Completed forward ticks | 360 | 360 | Pass |
| Independent voxel SAT overlap | ≤25 mm | 26.870541008421 mm | Fail: 1.870541008421 mm above limit |
| Occupied-corner floor intrusion | ≤25 mm | 6.022347430934 mm | Pass |
| Sleeping at five seconds | 216/216 | 210/216, 97.222222% | Fail: six awake |
| Sleeping at six seconds | 216/216 | 210/216 | Still six awake |
| Worst physics step | <4.5 ms | 198.809268 ms | Fail: 44.179837× the limit |
| P99 physics, reported separately | — | 180.709089 ms | 40.157575× 4.5 ms |
| Median physics, reported separately | — | 41.033283 ms | 9.118507× 4.5 ms |
| Exact baseline reset | Exact initial hash | Exact, 0.042514 ms | Pass |
| Replay after reset | 360 identical hashes | 360/360 reported matches | Pass |

The overlap peak occurs at tick 34, bodies 137 and 173. Its exact CSV value
agrees with the independently saved
[peak SAT pose](../../reports/cycle5-attempt3-gate1-peak-sat.json), including
state hash `3181779490748338551`. The limit is exceeded by 7.482164%.
The floor peak occurs at tick 35, body 26; its
[saved pose](../../reports/cycle5-attempt3-gate1-peak-floor.json) agrees with
the tick CSV and state hash `4611458411852970569`.

The stored-contact anchor residual reaches only 10.687298 mm. That is a
different measurement from the 26.870541 mm independent voxel overlap.
Frozen contact-anchor residuals cannot replace the independent SAT oracle
when deciding the gate result.

## The six-cube prerequisite now qualifies

The unchanged six-cube fixture reaches persistent sleep at tick 112,
1.866667 seconds. All six stay asleep through tick 360. Maximum SAT overlap
is 7.340305 mm and floor intrusion is 4.421018 mm. Both are below their
predeclared limits of 15 mm and 25 mm. The internal cache accepts 7,337 of
7,998 generated solver rows, **91.735434%**, above the strict 90% target.
Reset and all 360 replay comparisons pass.

The overall column timing median of 0.014822 ms includes long periods in
which every body is asleep. The 93 contact-active ticks have a 4.096922 ms
median and 6.648452 ms P99. The small-case correctness pass therefore does
not establish the full-pile time target, nor an active physics cost below
4.5 ms. The all-row cache denominator includes initial and cold rows;
zero-row windows report no hit ratio rather than counting sleeping ticks as
successful cache reuse.

The component manifests end before the column run starts; the passing column
run ends before the full-pile run starts. The audit verifies that ordering
from the recorded timestamps. The suite includes the original geometry
regressions and the new normal-admission, cache, position-integration and
persistence checks. The previously documented motion-guard fixture repair
remains visible in the [position coherence audit](cycle5-position-coherence-audit.md).

## Comparison with the Cycle 4 final run

The comparison is to measured engine
`b7853470860729a88fc20f7ca617a00122eb5614`, using the original
[Cycle 4 JSON](../../reports/cycle4-attempt3-gate1.json),
[CSV](../../reports/cycle4-attempt3-gate1.csv), and
[manifest](../../reports/cycle4-attempt3-gate1.manifest.json).

Both runs report the same AMD EPYC 9V74 CPU, GCC 14.2.0 compiler,
single-thread execution, infinite-plane-v2 fixture, seed 1448040521,
216 bodies, 23,368 occupied dynamic voxels, and initial state hash
`11370402964725632251`. Their numeric solver settings match: 60 Hz fixed
ticks, four substeps, four velocity iterations, two position sweeps,
1.5 mm slop, 0.25 position relaxation, both 5 mm correction caps, 0.05-voxel
contact margin, friction 0.7, zero restitution, and the two-voxel travel guard.
The algorithms differ as recorded in the Cycle 5 implementation audits.

| Metric | Cycle 4 final | Cycle 5 final |
|---|---:|---:|
| SAT peak | 33.039355 mm | 26.870541 mm |
| Floor peak | 14.447890 mm | 6.022347 mm |
| Sleeping at 5 s | 4/216 | 210/216 |
| Sleeping at 6 s | 5/216 | 210/216 |
| Median physics | 162.671625 ms | 41.033283 ms |
| P99 physics | 228.444351 ms | 180.709089 ms |
| Total forward physics | 54,370.611945 ms | 22,003.160557 ms |
| Narrowphase share | 95.944361% | 96.757236% |
| Total solver rows | 1,899,050 | 471,118 |
| Total SDF queries | 363,253,138 | 140,968,278 |
| Peak owned engine allocation | 57,604,892 bytes | 57,851,494 bytes |

The measured median falls 74.775390%, P99 falls 20.895794%, and total
forward physics time falls 59.531152%. These are whole-run outcomes.
They cannot be attributed solely to a faster narrowphase implementation:
the amount of active work changes substantially as bodies sleep. Solver-row
count falls 75.191912% and SDF-query count falls 61.192826%.

| Ticks | Cycle 4 median physics | Cycle 5 median physics | Cycle 4 mean active bodies | Cycle 5 mean active bodies |
|---|---:|---:|---:|---:|
| 1–60 | 51.569810 ms | 55.604867 ms | 216.00 | 216.00 |
| 61–120 | 162.538566 ms | 152.824813 ms | 216.00 | 199.00 |
| 121–180 | 169.434708 ms | 77.867822 ms | 216.00 | 95.10 |
| 181–240 | 167.570364 ms | 40.646871 ms | 215.97 | 45.50 |
| 241–300 | 161.368312 ms | 18.471207 ms | 212.77 | 22.40 |
| 301–360 | 157.791750 ms | 4.754753 ms | 211.78 | 6.00 |

During the first 60 ticks, with all bodies active in both runs, Cycle 5's
median is higher. This is not a controlled comparison of identical contact
work, because the trajectories and contact sets differ. It does show why the
full-run 74.8% decrease is insufficient evidence for a per-pair speed claim.
No host-load or CPU-frequency control was recorded. In the final second,
even the remaining six active bodies have a 4.754753 ms median and 8.190376 ms
P99. Performance remains a separate unresolved problem.

## Cache, geometry and motion accounting

The full pile reports 435,155 accepted warm rows out of 471,118 total rows,
**92.366456%**. The audit recomputes that denominator from every completed
forward tick, including cold and zero-impulse rows. Exact matches contribute
431,527 and geometric matches 3,628. The seven cold-miss buckets plus warm
hits equal all solver rows on every tick. This is an accepted correspondence
metric; it does not assert that each copied impulse remains the exact force
needed after later rows act. The historical Cycle 4 cache used a different
correspondence algorithm, so its raw hit fraction is not used as an equivalent
coherence comparison here.

All 360 ticks report exactly four discoveries, one per substep. Candidate
refresh passes, candidate-pool work, position-stage SDF queries, final-stage
SDF queries and analytical-plane refresh queries remain zero. The per-tick
architecture and correction-cap flags all pass. Recorded maximum scalar
correction and actual surface-motion correction are both 5 mm. The frozen
position integration changes actual body motion as documented in the
[position audit](cycle5-position-coherence-audit.md); it does not relabel
temporary per-row motion as physical motion.

The predicted/actual travel metric peaks at 0.365594 voxels per substep;
actual accumulated surface travel alone peaks at 0.363891. Both remain below
the active two-voxel guard. The complete run has no CCD-budget exception.
However, **791 body-substep discovery-envelope exceedances remain across
13 ticks**, with maximum envelope ratio 4.588869. That smaller envelope is a
sufficient motion allowance tied to the discovery margin. Exceeding it is
recorded and prevents sleep eligibility for the affected tick; it is not the
two-voxel guard. A passing travel guard therefore does not prove complete
contact discovery or continuous collision detection.

The benchmark checks position, orientation and both physical velocities for
finite values on every completed tick and reports no nonfinite state. The
audit also finds only finite numeric CSV values. The floor-tunneling check
specifically detects an entire occupied chunk passing below the plane.
Independent floor intrusion and SAT sample completed-tick poses. These
observations should not be described as a proof against every possible
between-tick tunneling event. No projection failure is reported, but the
independent overlap failure still stands.

## Provenance, reset and sanitizer limits

The final gate manifest's 38 source-file hashes match the frozen Git blobs;
the column manifest's 45 tracked source/observer/script hashes also match.
All 22 component manifests name the same frozen commit, their tracked source
hashes agree, and the still-present executables match their recorded binary
hashes. The four column output hashes match its manifest. The peak pose
values and state hashes agree with their corresponding CSV rows.

The older gate wrapper records launch-time source and binary hashes. It does
not hash output files or repeat a source check at run completion. This audit
records hashes of the available raw evidence without claiming that those
hashes existed at measurement time. The column wrapper does record before/
after source and binary consistency and output hashes. Untracked Python
bytecode entries in wrapper manifests are excluded from Git-blob comparisons;
all tracked source entries are checked.

Reset/replay success comes from the actual benchmark's reset and 360 runtime
hash comparisons. The source confirms that procedure, and the published
counts and flags are consistent. The full-pile output does not serialize a
separate second replay trace. This read-only audit did not rerun it and makes
no broader cross-platform or cross-compiler determinism claim.

The focused persistence test passed ASan and UBSan on the frozen
`tests/test_cycle5_persistence.cpp` and `src/manifold.cpp`. The first default
run failed because LeakSanitizer cannot operate under the environment's
`ptrace` setup. The preserved retry used `ASAN_OPTIONS=detect_leaks=0`, keeping
address and undefined-behavior checks enabled. This is **not a leak-check
pass, a sanitized World run, or a sanitized 216-body benchmark**. The exact
scope and GCC bounds-warning review are in the
[bounds audit](../../reports/cycle5-attempt3-bounds-audit.md),
[failed default log](../../reports/cycle5-attempt3-persistence-sanitized.log),
and [successful targeted log](../../reports/cycle5-attempt3-persistence-asan-ubsan.log).

To repeat this evidence audit while the frozen build outputs are present:

```sh
python3 reports/cycle5-final-result-audit.py
```

The script hashes and reads artifacts, reads Git blobs, and writes its JSON
audit. It never invokes an engine executable. Publication can preserve this
checkpoint and the remaining failures; further physical work needs a new
bounded authorization.
