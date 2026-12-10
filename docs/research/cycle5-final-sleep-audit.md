# Cycle 5 final six-body sleep audit

## Finding and scope

The final six awake bodies are **25, 61, 97, 133, 169 and 205**, all in island
25. At tick 360 they satisfy every instantaneous quiet predicate. The island
correctly remains awake because body 205 has only **0.36666666666666664 seconds**
of continuous quiet against the unchanged **0.4-second** requirement. Its last
physical speed violation occurs at tick 338. This explains the final sleep
state; it does not qualify the five-second gate or establish a later pass.

This is a read-only audit of frozen engine
`2b21edcf97fcdddf23c7404e686efdb93a9fd7fd`. All three Cycle 5 physical candidates
are exhausted. The audit changes no engine source, settings, test horizon or
acceptance rule. It runs the existing `infinite-plane-v2` fixture with 216 bodies,
seed `1448040521` and 360 ticks, including the benchmark's existing reset/replay.
The detailed observation window is ticks 240–360 inclusive.

The official full gate remains **FAIL**: 210/216 bodies sleep at both five and six
seconds, independent SAT reaches 26.870541 mm, and median/P99 physics cost is
41.033283/180.709089 ms. Those timings come from the
[official uninstrumented run](../../reports/cycle5-attempt3-gate1.json), not this
observer. The observer's logging and analysis timings are not performance data.

## Equivalence certificate

The [observation manifest](../../reports/cycle5-final-sleep-observation.manifest.json)
records source, object, binary and output hashes and certifies:

- All **360/360** forward state hashes equal the official run.
- Every non-timing field of the 360-row benchmark CSV is identical. Only the
  five measured cost columns are excluded: physics, broadphase, narrowphase,
  solver and independent oracle time.
- Reset/replay compares all 360 ticks bit-identically; the detailed forward and
  replay traces also match byte-for-byte.
- Production engine and benchmark source files remain unchanged.

Instrumentation reads predicate inputs and contact-cache matches immediately
after the production calculations. It walks union-find parents without path
compression and writes observations without modifying solver data. It compiles
isolated exported source and verifies the linked frozen object hashes against
the original candidate manifest. The observer returns exit code 1 because the
unchanged full gate fails, not because its equivalence checks fail.

The [analysis script](../../reports/cycle5-final-sleep-analyze.py) independently
reconstructs predicate failures from logged numeric inputs and checks them
against the engine's `quiet` result. It also checks every observed active
manifold's row/hit accounting against the official CSV before selecting this
six-body island. The complete derived values are in the
[summary JSON](../../reports/cycle5-final-sleep-summary.json); the
[island CSV](../../reports/cycle5-final-sleep-island.csv) contains all 726 per-body
predicate observations.

## Island state and exact blocker

The final contact links are `0–25`, `25–61`, `61–97`, `97–133`, `133–169`,
`169–205`; body 0 is the infinite static floor. Each link has four final cached
contacts. These bodies form one supported stack and share island sleeping.

The frozen sleep policy requires physical linear and angular speed below 0.05
m/s and rad/s, actual correction-path rates below the same respective limits,
both final-anchor and discovered penetration at most 3 mm, a valid discovery
envelope and static support. Every body must retain these conditions for the
island's minimum quiet time to reach 0.4 seconds. No predicate was changed for
this analysis.

| Body | Final linear speed (m/s) | Final angular speed (rad/s) | Final quiet timer (s) | Last failing tick in 240–360 | Last failing predicate |
|---|---:|---:|---:|---:|---|
| 25 | 0.00382423 | 0.01616975 | 3.00000000 | None | None |
| 61 | 0.01167327 | 0.01589612 | 2.56666667 | None | None |
| 97 | 0.01947468 | 0.01023626 | 1.43333333 | 274 | Physical angular speed: 0.05449395 rad/s |
| 133 | 0.02226122 | 0.01360201 | 1.01666667 | 299 | Physical linear speed: 0.05007910 m/s |
| 169 | 0.02188665 | 0.02216703 | 0.56666667 | 326 | Physical linear speed: 0.05333801 m/s |
| 205 | 0.02235562 | 0.01948246 | 0.36666667 | 338 | Physical linear speed: 0.05181570 m/s |

At tick 360, the largest actual correction rates among these six are 0.00225389
m/s and 0.01305262 rad/s. The largest final-anchor and discovered depths are
1.685417 and 1.689848 mm. All six have valid envelopes and support. Hence the
remaining final blocker is the continuous-quiet timer, not a hidden depth,
correction-motion or unsupported-island condition.

That final observation must not obscure the five-second requirement. At tick
300, body 205 still moves at **0.09314604 m/s**, with angular speed 0.05237200
rad/s and a zero quiet timer. Its linear velocity is
`(-0.07216594, -0.00059157, 0.05888897)` m/s: the motion is predominantly
horizontal. At the last violating tick, 338, its velocity is
`(0.04349117, -0.00617189, -0.02748260)` m/s.

Across the window, all six are simultaneously quiet on ticks 251–253,
262–265, 279–282, 291–294, 303–309, 315–320, 329–336 and 339–360. Only the
last interval lasts 22 consecutive ticks; the recorded final timer is still
below the required value. No tick beyond 360 was simulated or inferred to pass.

Per-body predicate failure counts over this window are:

| Body | Physical linear | Physical angular | Actual correction angular | Other predicates |
|---|---:|---:|---:|---:|
| 25 | 0 | 0 | 0 | 0 |
| 61 | 0 | 0 | 0 | 0 |
| 97 | 2 | 2 | 0 | 0 |
| 133 | 14 | 9 | 2 | 0 |
| 169 | 44 | 10 | 0 | 0 |
| 205 | 63 | 10 | 0 | 0 |

A tick can violate more than one predicate, so these columns are not disjoint
tick counts. The complete tick spans and exact values are in the summary.

## Contact-cache validity

During ticks 240–360, the six-body island generates **11,616 solver rows**
across the existing four substeps per tick. **11,020 rows match a valid prior
contact**, a true all-row rate of **94.869146%**; 10,338 of those matches carry a
positive cached normal impulse. History-hint retention is not substituted for
an actual warm-start hit in these counts.

All **596** cold rows fail the existing both-anchor correspondence guard.
Their closest otherwise compatible prior rows have maximum local-anchor
distances from **17.011389 to 261.779265 mm**, beyond the unchanged **5 mm**
limit. None has a previous row with the same feature ID. Accepted associations
are one-to-one. There are no revision, kind, normal, separation, absent-pair or
one-to-one-conflict misses in this selected island/window.

| Pair | Warm matches / generated rows | Final cached rows |
|---|---:|---:|
| 0 / 25 | 1,892 / 1,936 | 4 |
| 25 / 61 | 1,911 / 1,936 | 4 |
| 61 / 97 | 1,840 / 1,936 | 4 |
| 97 / 133 | 1,895 / 1,936 | 4 |
| 133 / 169 | 1,797 / 1,936 | 4 |
| 169 / 205 | 1,685 / 1,936 | 4 |

All 24 final cached rows refer to current shape revisions and have unit normals,
finite nonnegative normal impulses and tangential impulses within the frozen
friction bound. This validates the observed cache state; it does not prove
that current support selection and force distribution are optimal.

Immediate cold misses are not necessary for the late physical velocity
violations. At tick **337**, body 205's speed exceeds the quiet limit at
0.05497240 m/s while **96/96 island rows** and **16/16 top-pair rows** are warm.
At tick 338 its speed still exceeds the limit while all 16 top-pair rows are
warm; the island has 94/96 hits. Other top-body speed failures with 96/96 island
hits occur at ticks 268, 299, 321, 323 and 324. These are observational controls,
not proof of a particular solver repair. Earlier correspondence changes,
support geometry and coupled force redistribution can affect later motion.
No additional physical candidate or widened guard was tested.

## Reproduction and saved state

The [observer generator](../../reports/cycle5-final-sleep-observe.py) records the
exact isolated export, compile and 360-tick command. Its archived instrumented
source is available as
[world](../../reports/cycle5-final-sleep-world.cpp) and
[benchmark](../../reports/cycle5-final-sleep-bench.cpp). The generator protects
existing evidence by refusing to overwrite its output/export paths. Full causal
reproduction remains the unchanged **216-body fixture from tick 0**, with the
frozen engine, seed and settings recorded in the manifest.

The [final awake-pose JSON](../../reports/cycle5-final-sleep-observation-awake-pose.json)
preserves the floor and six bodies at tick 360, including occupancy, transforms,
mass/inertia, materials, velocities and sleep timers. It is suitable for static
geometry inspection. It is explicitly **not a causal restart**: surrounding
bodies and complete World state are not captured. The separate final cache
rows are observed evidence, not an invented restart cache.

The compressed detailed trace is
[`cycle5-final-sleep-trace.jsonl.gz`](../../reports/cycle5-final-sleep-trace.jsonl.gz)
(2,732,946 bytes, SHA-256
`567830b736f7572f59a291227c4508c07745753b17f26b17c31308430f207ada`).
Its 20,904 lines include matching forward/replay halves. The uncompressed trace
stays in ignored build storage. Derived analysis can be regenerated without
compiling or advancing the simulation:

```sh
python3 reports/cycle5-final-sleep-analyze.py
```

The result remains a failed Gate 1 checkpoint. Further engine work requires the
user's next direction under the three-attempt limit; Gates 2 and 3 remain blocked.
