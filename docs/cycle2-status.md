# Gate 1, Cycle 2 result — 9 December 2026

**Gate 1 FAILED. Cycle 2 has exhausted its three distinct fixes. Physics changes
are paused pending direction; Gates 2 and 3 remain unstarted.**

The archived tick-329 two-body case now passes its physical recovery and replay
checks. The requested schedule of one full geometry discovery per substep is
implemented and passes the component suite. The unchanged 216-body fixture
nevertheless fails under coupled impacts: it completes 40 of 360 ticks and
stops during tick 41 on an explicit position-correction motion-budget exception.
Correctness, completion, settling and performance remain open.

The measured final implementation is commit
`95100aeb7142123f23e12d4de225908e1a2c4587` on `research/gate1-baseline`.
Later commits preserve reports and reproductions, not a fourth physical fix.

## Evidence and scope

- [Full-pile acceptance JSON](../reports/cycle2-attempt3-gate1.json),
  [40 completed ticks of CSV](../reports/cycle2-attempt3-gate1.csv), and
  [source/binary manifest](../reports/cycle2-attempt3-gate1.manifest.json).
- [Final two-body regression output](../reports/cycle2-attempt3-two-pass-local.log)
  and [manifest](../reports/cycle2-attempt3-two-pass-local.manifest.json).
- [Attempt ledger](../reports/debug-ledger.md),
  [frozen Cycle 2 plan](cycle2-plan.md), and
  [historical Cycle 1 status](status-cycle1.md).
- [Remaining-failure reproduction guide](../reports/cycle2-remaining-failure.md).

The fixture is unchanged: 216 irregular Tier-1 chunks, 23,368 occupied dynamic
voxels, 0.1 m chunk voxels, the original floor, seed 1448040521, gravity, friction
0.7 and zero restitution. The outer tick is 1/60 s with two substeps, six velocity
sweeps and two position sweeps. Contact slop is 0.125h; base margin is 0.25h.
The eight-contact pair cap, sleep thresholds and 25 mm geometric tolerance are
unchanged. That tolerance is the original acceptance harness's explicit addition,
not a proved SDF error bound or a value supplied by the user.

## What the contact audit established

The original implementation already sampled exposed face centers and deduplicated
surface vertices. It did not query only occupied-voxel centers. In the archived
pair, its two shapes had 314 surface vertices and 310 face centers.

The target field had a demonstrated geometric bias: center-aligned interpolation
returned +50 mm at a true isolated-cube corner and +31.25 mm at a true edge midpoint
for h = 100 mm. One existing source sample was physically 14.146 mm inside the
opposing shape but read +5.856 mm in that field. Dense surface sampling still
found 294 physically interior points whose field values were positive.
See [the unchanged-code geometry audit](../reports/cycle2-geometry-audit.json).

Cycle 2 therefore changed the field as well as the search:

1. Field nodes now align with voxel boundaries at h/2 spacing. Values remain
   signed 8-bit samples quantized in physical h/4 increments. Occupancy bricks
   remain 8 by 8 by 8 geometric voxels. The finer field increases memory and bake
   work; it is not a free resolution change.
2. Original face and corner samples remain. A bounded local search over exposed
   face rectangles adds witnesses between them. Five seeds, finite iterations
   and backtracking make this a local search, not a global coverage proof.
3. The existing source-feature compatibility filter also checks exact-zero,
   nonpenetrating contacts. All negative contacts bypass that filter. This repairs
   a demonstrated case where side-facing zero-gap contacts displaced flat support.
4. Negative field queries project along the query's field normal to the first
   actual field-surface exit. A bounded traversal reports failure explicitly if
   no valid exit exists. The old local approximation could place a target anchor
   more than 6 mm inside actual geometry even when its reported residual equaled
   the existing solver slop.

The resulting interior distance is a **directional field-exit ray length**.
It is not Euclidean signed distance, SAT minimum translation, or the exact
gradient of a globally smooth constraint. Exterior queries retain their field
linearization. Those different quantities must not be subtracted and called
pure quantization error. Independent voxel SAT stays outside collision response.

## Archived tick-329 case: repaired local response

Discovery cannot change the overlap of two fixed shapes. The regression first
checks the unchanged pose, then runs a zero-gravity, zero-initial-velocity,
sleep-disabled recovery for 60 ticks with the normal solver settings.

| Measurement | Archived Cycle 1 pose | Final Cycle 2 candidate |
|---|---:|---:|
| Initial independent SAT overlap | 38.723826 mm | 38.723826 mm, unchanged |
| Initial retained contacts | 1 | 6 |
| Initial raw candidates | 1 | 8 |
| Initial contact-reported penetration | 10.339 mm, old field contract | 40.740853 mm, directional exit-ray contract |
| SAT overlap after one response tick | Not measured in the original static repro | **15.986507 mm** |
| SAT overlap at tick 60 | Not measured in the original static repro | **15.986507 mm** |
| First tick within frozen 25 mm bound | Not measured | **1**, with no later relapse |
| Final retained contacts | Not measured | 3 |
| Exact reset and deterministic replay | Separate full-pile evidence existed | **Pass; 60/60 hashes** |
| Full discovery passes per outer tick | 7 in the old solver | **2**, one per substep |
| Two-body median physics time | No like-for-like archived measurement | **0.149130 ms** |

The initial and final returned negative-query anchors also pass independent
exposed-rectangle boundary checks. Broad planar support tests retain valid
support extrema. A true edge or corner contact is allowed fewer contacts; the
code does not fabricate a support polygon for every pose.

## Two-pass solver and component validation

Each substep discovers contacts once, applies warm impulses once, solves
velocities, integrates, and runs the existing two position sweeps. Every retained
source witness queries the current opposing field during correction and final
reporting. Cache reuse checks normal compatibility and projects friction into
the current tangent plane. Position corrections do not enter the velocity cache.

Final residual telemetry describes **freshly queried retained witnesses**, not
the maximum over a newly discovered full manifold. The independent physical
tests remain necessary to detect other features. Cumulative motion accounting
includes integration and every position correction, using translation length
plus body radius times rotation-vector length. It can overestimate path length;
it is not the net displacement of the body center.

The existing two-voxel motion limit now checks this actual accumulated bound.
A separate sufficient discovery-envelope check counts excess motion and blocks
sleep eligibility for affected bodies. It does not force new discovery, certify
feature coverage, or prove that the larger two-voxel budget is safe.

All seven component executables pass on the final source: math, brickmap,
collision, world, independent overlap oracle, the new Cycle 2 geometry regression,
and the floor reproduction. The earlier missing-feature case ends with zero
independent overlap. In the sleep-disabled stack test, tail speed is
9.64742e-15 m/s, tail angular speed 2.06584e-14 rad/s, and lower-body drift
1.3982e-7 m. These small scenes do not establish pile stability.

Two test-contract corrections are recorded separately in the ledger: capture the
baseline before comparing its canonical hash, and test actual vertical intrusion
rather than equating it to an oblique exit-ray length. Neither changes physics,
acceptance thresholds, or the three-attempt count. The original failed logs remain.

## Frozen full-pile result: failed and incomplete

| Check | Measured result | Interpretation |
|---|---:|---|
| Completed ticks | **40 / 360** | 0.666667 s; abort during tick 41 |
| Sleeping at 5 seconds | **Not reached** | Cannot report a five-second sleeping percentage |
| Sleeping after tick 40 | 0 / 216 | Early-run observation only |
| Maximum independent dynamic overlap | **48.535154 mm** | Fails 25 mm; tick 37, pair 156/192 |
| Maximum covered-floor intrusion | **37.147117 mm** | Fails 25 mm; tick 40 |
| Maximum retained-feature residual | **28.723404 mm** | Also fails 25 mm; different measurement scope |
| Physics median / P95 / P99 / maximum | **10.336294 / 72.880311 / 74.541835 / 74.541835 ms** | Completed 40-tick prefix only |
| Contact-bearing ticks, median | **34.474416 ms** | 22 ticks; every one exceeds 4.5 ms |
| Dynamic-contact ticks, median | **44.367408 ms** | 18 ticks; derived from the same CSV |
| Peak simultaneous contact rows | **1,643** | Across all active body pairs; pair cap remains eight |
| Full discoveries per completed tick | **2** | Requested schedule implemented |
| Exact scene reset | **Pass, 0.081603 ms** | Captured canonical state restored |
| Replay | **40/40 completed hashes match** | Full 360-tick replay is not qualified |
| Peak engine-accounted memory | **59,002,664 bytes / 56.269 MiB** | Reported allocation accounting |
| Peak process resident memory | **61,120,512 bytes / 58.289 MiB** | Process measurement |
| NaNs, complete floor crossings, escaped pad centers | None observed in completed ticks | No claim beyond the measured prefix |

The explicit stop is:

```text
CCD_BUDGET_EXCEEDED: actual body=28 substep=1 stage=position
cumulative_surface_travel=2.03697 voxels/substep; limit=2
```

Here `substep=1` is the second substep. The guard includes the proposed correction
before applying it. The partially advanced world is not a completed tick, and its
timing/counters are absent from the 40-row CSV. At h = 0.1 m the reported bound is
about 0.203697 m, including rotational contribution and possible out-and-back
corrections. This is not a claim that the center translated 20 cm in one update.

The first SAT tolerance failure occurs at tick 37, before the motion guard abort.
Raising the guard would therefore not turn this result into a pass.

### Timing and telemetry limitations

This run used one simulation thread on an **AMD EPYC 7763**, GCC 14.2 and
`-O3 -DNDEBUG -std=c++20 -ffp-contract=off`. Cycle 1 ran on an EPYC 9V74. The
different hosts, trajectories and run lengths prevent a controlled whole-pile
speedup claim. These are shared-sandbox CPU measurements, not target gaming
hardware or rendered frame-time measurements.

Eighteen of the 40 ticks have no contacts, which reduces the prefix median.
P99 equals the maximum with only 40 samples. Narrowphase accounts for 94.35% of
aggregate full-tick time: mean narrowphase 20.755039 ms, mean entire tick
21.996810 ms. The independent overlap oracle costs another 34.1785 ms over the
prefix and runs outside the engine timer. All production collision and solver
work stays inside that timer. Setup/baking costs 8,181.673178 ms separately.

Completed ticks record 6,179,941 raw field probes, including 968,368 projection
probes; these are inclusive counts, not additive categories. There are 496,448
surface-patch searches and 131,019 search-limit/stall hits. Such a hit is a
diagnostic, not proof of a missed collision. Contact reduction omits 65 normal
groups in total. Discovery-envelope exceedances occur 508 times, at most once per
body per substep; they first appear at tick 24. The largest completed-tick
envelope ratio is 7.35007. These show limits under load but do not alone identify
which mechanism caused a particular overlap. Completed ticks have no reported
projection failures; that does not certify their contacts' completeness.

## Remaining failure and next decision

Read the [remaining-failure guide](../reports/cycle2-remaining-failure.md) for the
exact exported poses, guard reproduction, hash checks and read-only diagnostics.
The two-body recovery success does not establish that retained contacts remain
adequate as many stacked bodies push and rotate one another during a substep.
At tick 40, the freshly queried retained constraints themselves still reach
28.723404 mm penetration. Thus the coupled correction is not satisfying all
retained constraints at the final pose. Repairing missing features alone has not
been shown sufficient to restore coupled convergence; missed earlier contacts
could still be an upstream cause of the final residual. The world-global
retained maximum and any particular pair's SAT depth are not directly
interchangeable measurements.

The unchanged-code export reproduces all 40 completed hashes and per-tick SAT
results. At the worst completed pose (tick 37, pair 156/192), a fresh discovery
finds **109 candidates, reduced to eight contacts**, with **52.737614 mm** maximum
exit-ray depth and no omitted normal groups for that pair. Each of the eight
returned target anchors lies on the independently checked actual voxel boundary;
each returned ray length agrees with a direct boundary ray along that normal.
The world's retained-feature maximum at that tick was only 20.399820 mm.
Therefore fresh discovery can see a deeper constraint than the retained set
reports. This exported case does not reproduce the old erroneous-anchor defect.
It does not establish when the deeper feature appeared or why an earlier
manifold failed to retain adequate constraints; tracing the coupled correction
remains the next required investigation.

A separate [static floor-support audit](../reports/cycle2-floor-support-audit.md)
finds that body 26's deepest occupied corner, 37.147117 mm below the floor top,
is absent from its fresh reduced manifold. The only exactly vertical retained
floor normal has positive separation, +1.871096 mm. That query reports zero
omitted normal groups, which does not establish that it preserved the needed
support extrema within each group. The pre-reduction candidate list was not
captured, so the precise admission or discard stage remains unproved. This audit
uses only exported geometry and source inspection; it performs no world steps
or engine queries.

Field-exit direction, contact reduction, local-search coverage, changing source
features and correction coupling remain distinct hypotheses to test.

The next bounded cycle, if authorized, should begin with that recorded failure:
establish whether fresh contacts at the failing pose detect the geometry, then
trace the correction rows that consume body 28's motion budget and reopen other
support constraints. Preserve the smallest contact cluster that retains the
failure; isolating two bodies may remove the load that caused it. Compare full
candidates, the reduced manifold, retained rows and fresh geometry after the
relevant corrections. Test a specific remedy against those reproductions before
rerunning the pile. Keep the
same tolerance, sleep requirements and independent validator. Merely increasing
the motion budget or parallelizing the existing work would not establish correct
geometry or stable settling.

General swept/rotational CCD, incremental field rebuilds after edits, structural
connectivity splitting, equilibrium/failure, blast propagation, stress rendering
and the interactive map remain incomplete. The brickmap, mass/inertia updates,
queued actions, dirty reset and deterministic headless test infrastructure remain
available. Claude API credits were not used.

## Reproduce

```sh
make -j2
make test
python3 scripts/run_gate.py --label local-cycle2-gate1
```

The gate command intentionally returns nonzero for this candidate. Use a new
label; the runner refuses to overwrite evidence. See the failure guide for the
smaller standalone reproduction. The Make/GCC path is verified. CMake files are
supplied but CMake was unavailable here, so that build path is unverified.
Replay claims apply to the same compiler/build; cross-platform identity is
unverified.
