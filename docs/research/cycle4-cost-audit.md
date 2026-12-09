# Cycle 4 cost audit: frozen Cycle 3 physics

## Finding

**Interior SDF projection is the dominant measured hotspot.** A frozen 216-body,
90-tick prefix attributes 76.38% of its sampled executable CPU time to
`CollisionShape::projectInside` itself. Trilinear field evaluation is second at
14.75%, and manifold reduction is third at 2.72%. These are exclusive sampled
function costs, not estimated savings and not shares of the uninstrumented
675 ms median.

No production source, fixture setting, acceptance limit, or physical method
changed for this audit. The separate copied implementation is engine
`9fd6f799d169abea537dab08078f99f4d43c4667`. This is profiling research before the
new Cycle 4 candidate, not a physical fix or an acceptance run.

## Measured top three

| Rank | Function / work | Sampled self time | Share of attributed samples | Profiled entries |
|---:|---|---:|---:|---:|
| 1 | `CollisionShape::projectInside`: certified finite zero-tile search and projection bookkeeping | **34.79 s** | **76.38%** | 11,332,465 |
| 2 | `CollisionShape::evaluateField`: trilinear scalar, gradient, symmetric gradient, and field-brick access | **6.72 s** | **14.75%** | 97,433,372 |
| 3 | `reduceContacts`: exact aliases, normal grouping, ordering, and extremal support selection | **1.24 s** | **2.72%** | 113,081 |

Together these account for 93.85% of the printed sampled shares. The next
function is `traceFirstExit`, at 0.78 s / 1.71%. Bidirectional surface/patch
traversal itself accounts for 0.65 s / 1.43%, excluding its callees. The field
evaluation row includes calls from projection as well as discovery/optimization;
it must not be added to an inclusive projection time.

The profile contains **4,555 samples at 100 Hz**, representing **45.55 seconds**
in the executable's sampled address range. Setup, independent SAT validation,
ground observations, reset, and replay were disabled for profiling. Shared
library work, profiling overhead, and time when the process was not running are
not fully attributed by this histogram. The table is therefore labelled as a
share of attributed executable CPU samples.

Raw evidence: [function flat profile](../../reports/cycle4-profile-frozen90.flat.txt),
[full gprof output](../../reports/cycle4-profile-frozen90.gprof.txt),
[raw gmon data](../../reports/cycle4-profile-frozen90.gmon), and
[derived audit](../../reports/cycle4-profile-analysis.json).

## Physical equivalence and sampling scope

The copied benchmark enables GNU profiling only immediately around each forward
`World::step` and disables it immediately afterward or on an exception. It does
not supply any simulation input. It retains the normal reset/replay path but
leaves profiling disabled during that replay.

The instrumented binary uses GCC 14.2.0 with the production `-O3 -DNDEBUG
-std=c++20 -ffp-contract=off` settings, plus `-g -pg -no-pie`. It runs one thread
on an AMD EPYC 9V74. The binary hash, exact command, source hashes and profiling
hook changes are preserved in the [run manifest](../../reports/cycle4-profile-frozen90.manifest.json)
and [copy manifest](../../reports/cycle4-profile-prepare.manifest.json).

All **90 state hashes** and all **53 non-timing CSV columns** match the original
archived prefix exactly: **4,770 matching observations**. That comparison
includes independent SAT overlap, floor observations, contact counts, candidate
counts, probe counts, and geometric error counters. Reset is exact and all
90 replay hashes match. There is no physics exception in this prefix.

The program returns exit code 1 because 90 requested frames do not qualify the
360-frame gate and its acceptance conditions remain unmet. This is expected for
the diagnostic prefix. It does not qualify five-second sleeping or a full run.
The first 18 ticks have no contacts; the profile includes 72 contact-bearing
ticks and 68 ticks with dynamic-body contacts.

The complete process took **107.211594 seconds**, including setup, forward run,
observers, reset and replay. Its profiled forward physics timers sum to
49,817.684816 ms, with 49,498.302311 ms charged to narrowphase. These instrumented
wall times are diagnostic only. They are not substituted for the original gate
timings, and no instrumentation-overhead percentage is inferred from a separate
earlier run.

### Profiler limitations that remain visible

The function-level flat and call-graph commands succeed without errors. The
optional line-level view fails with:

```text
gprof: somebody miscounted: ltab.len=25546 instead of 24340
```

No line-level timings are used. The error is preserved in
[the line-profile error file](../../reports/cycle4-profile-frozen90.line-flat.stderr.txt).
An independent check of the raw histogram against ELF function ranges finds
3,479 samples inside `projectInside` and 124 inside `reduceContacts`, matching
their flat-profile times exactly. It finds 670 samples inside `evaluateField`,
versus 672 assigned by gprof; two samples fall at symbol/bin attribution
boundaries. That difference is 0.02 seconds at the recorded sampling rate.

The optimized call graph also contains misleading labels for some compiler
outlined code: for example, a discovery path is propagated through a symbol
labelled `World::memoryBytes`. Consequently this audit does not use propagated
inclusive call-graph times to partition discovery versus refresh. It uses the
three large, separately identifiable function ranges for the hotspot ranking
and the engine's own exact work counters for phase counts.

GNU's [flat-profile documentation](https://sourceware.org/binutils/docs/gprof/Flat-Profile.html)
defines self time as time in the function alone; its descendant-inclusive
per-call field uses call-graph propagation. GNU also documents that
[sampled times have statistical error](https://sourceware.org/binutils/docs/gprof/Sampling-Error.html).
The percentages above describe this sampled workload; they are not precise
per-pair clocks or a guarantee about a future implementation.

## Where the repeated work comes from

The original uninstrumented 90-tick prefix measures 49,590.365843 ms of physics,
of which 49,299.705802 ms is narrowphase (**99.413878%**). Its counters match the
profiled run exactly:

| Recorded work, first 90 ticks | Count |
|---|---:|
| Full geometry discovery passes | 180 |
| Stored-candidate refresh sweeps | 450 |
| Stored-candidate evaluations | 7,325,306 |
| Total raw field probes | 160,266,010 |
| Discovery field probes | 58,330,573 |
| Position field probes | 81,494,265 |
| Final-report field probes | 20,441,172 |
| Included projection probes | 129,871,360 |
| Tested zero-face tiles | 21,671,850 |
| Raw discovery candidates | 2,927,471 |
| Duplicate geometries removed across all passes | 3,045,088 |
| Optimized exposed patches | 1,941,771 |
| Patch search limit/stall hits | 727,321 |

Position and final reporting account for **63.603903% of the field-probe count**
in these 90 frames. Across the complete saved 260-frame prefix they account for
**57.347261%**, with discovery still performing 220,336,557 probes. These are
work-counter fractions. They are not time fractions: the counters mix direct
stored int8 node reads and interpolated field evaluations, and those operations
have different costs.

`projectInside` enumerates candidate half-grid zero tiles inside a verified
first-exit radius. Its loop checks the radius and current closest distance,
reads up to four field nodes for a candidate tile, checks signs on either side,
and verifies the final exit and anchor. It repeats that work for admitted source
points during discovery and again for the old candidate/selected-row refresh
paths. The 8-contact active cap does not bound how many candidates are queried
before reduction.

`reduceContacts` accounts for a much smaller self cost, although removing the
old pool refreshes also removes their repeated duplicate/hash/order/area work.
The frozen broadphase totals only **17.414346 ms** across the 90 frames. General
broadphase optimization is not supported as the first cost target by these
measurements.

## Is projection needlessly performed inside patch optimization?

**No: the current code already defers it.** In frozen `collide`:

1. Its local `query` calls only `CollisionShape::evaluateField`.
2. Five deterministic seeds and all projected-descent/backtracking probes use
   `field_value` and `field_gradient`; they do not call `querySdf` or `projectInside`.
3. The final raw probe uses the exact stored source-point transform, then
   `emit` invokes `projectInside` once for the corner or optimized witness.
4. That result supplies status, response distance and normal, the target anchor,
   admission, and the depth/normal data used by reduction. Those results are
   consumed and cannot simply be discarded.

The apparent repeated final raw evaluation is also not automatically removable:
the search uses `origin + u*edge_u + v*edge_v`, whereas emission uses
`relative.apply(stored_source_point)`. The source explicitly retains the latter
to avoid different floating-point rounding at a zero boundary. Removing it would
need a separate equivalence argument and measured candidate, not an assumption.

The older refresh path calls `querySdf`, which performs both field evaluation
and interior projection. Removing those position/final geometry queries is the
user-authorized architectural change; adding another full-pool reselection would
increase precisely the work measured here. No optimization was implemented by
this audit. Any later effort to reduce the remaining discovery projection cost
must preserve SDF geometry and admission/normal correctness and must be measured
on the new candidate's actual trajectory.

## Reproduce the audit

The preparation script refuses to overwrite its destination or manifest. Use a
new directory and evidence label for a new invocation. The archived invocation
used:

```sh
python3 reports/cycle4-profile-prepare.py \
  --repo "$PWD" \
  --destination /tmp/voxics-cycle4-profile-frozen \
  --manifest reports/cycle4-profile-prepare.manifest.json
```

In that frozen directory, the build command is:

```sh
g++ -O3 -g -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic \
  -ffp-contract=off -pg -no-pie -Iinclude -Itests \
  src/brickmap.cpp src/collision.cpp src/manifold.cpp src/plane.cpp src/world.cpp \
  apps/gate1_bench.cpp -o gate1_profile
```

The run manifest records the exact 216-body/90-frame/seed command and copied
gmon file. The function profile can be regenerated without executing physics:

```sh
gprof -b -p /tmp/voxics-cycle4-profile-frozen/gate1_profile \
  reports/cycle4-profile-frozen90.gmon
```

The analysis script independently compares the archived observations, reconciles
work counters, parses the flat profile, and checks the top function ranges:

```sh
python3 reports/cycle4-profile-analyze.py \
  --repo "$PWD" \
  --binary /tmp/voxics-cycle4-profile-frozen/gate1_profile \
  --output /tmp/voxics-cycle4-profile-review.json
```

No post-change performance result is claimed here. Cycle 4 must measure the
redirected implementation's full 360-tick fixture separately.
