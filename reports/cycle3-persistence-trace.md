# Cycle 3: frozen persistence and motion trace

## Finding

The tick-37 failure is a **speculative-contact reduction defect**. The future
penetrating features were already present before integration, with small positive
gaps. The area selector discarded them while keeping points separated by more
than 100 mm. Merely making penetrating candidates outrank speculative candidates
does not address this case: all 189 admitted candidates were separated at the
actual discovery pose.

A cold two-body dynamic reproduction now isolates the defect. Starting with the
recorded tick-36 poses and velocities of bodies 156/192 and zero occupied-voxel
overlap, one unchanged physics tick produces **38.228603 mm independent SAT
overlap**, **45.909657 mm fresh SDF contact depth**, and **zero retained contact
depth**. No floor, surrounding load, imported warm cache, or static penetration
pose is needed to reproduce that contact miss.

The tick-41 body-28 exception is a cumulative correction bound, with substantial
contributions from both floor and body-64 contacts. The tested two-, three-, and
four-body subsets do **not** reproduce that exact exception. They cannot establish
that the proposed floor and priority repair will remove it in the full pile.

## Scope and integrity

The engine source for every diagnostic in this report is frozen commit
`95100aeb7142123f23e12d4de225908e1a2c4587`. The instrumentation script exports that
revision into `/tmp/voxics-cycle3-persistence-95100ae`; it does not edit production
engine files. It adds observation hooks and a diagnostic subset copier. Fresh
read-only collision queries are distinguished from actual solver discoveries.

One traced full-fixture replay reproduced all **40/40 archived state hashes**,
with **zero difference in every archived independent SAT result**, followed by
the exact original exception:

```text
CCD_BUDGET_EXCEEDED: actual body=28 substep=1 stage=position cumulative_surface_travel=2.03697 voxels/substep; limit=2
```

The initial fixture hash also matches `9926884330063492863`. After this verified
replay, the same process stepped twelve captured subsets once each. A separate
executable built against uninstrumented frozen source reproduced the cold
two-body result through the public API and verified exact reset plus 1/1 replay.
The instrumentation timings are not performance evidence. No solver settings,
motion limits, contact limits, physical thresholds, or material values changed.

Evidence:

- `cycle3-persistence-trace.jsonl`: targeted candidate, reduced-manifold, current
  retained-witness, correction, and movement-charge events.
- `cycle3-persistence-analysis.json`: extracted tables and cluster summaries.
- `cycle3-persistence-clusters.json`: complete initial voxel maps, poses,
  velocities, cache mode, and one-tick results for twelve subsets.
- `cycle3-persistence-verification.json` and `cycle3-persistence-run.log`:
  archived-prefix and exception checks.
- `cycle3-persistence-provenance.json`: source, helper, binary, and output hashes,
  compilation commands, and exact diagnostic run counts.

## Tick 37: admission succeeds, reduction loses the impending support

Negative separation denotes penetration. Body IDs below are the original full
fixture IDs. Substeps are zero-based.

At substep 0, actual discovery admits 22 separated candidates and reduces them to
four. Their gaps are 5.831704, 41.180996, 18.834623, and 11.088645 mm. After the
first integration, those retained source witnesses remain separated by
0.818354, 7.311244, 0.879359, and 2.244911 mm. The first substep has no penetrating
fresh manifold for this pair.

At substep 1, actual discovery admits **189 candidates**, all separated. Of
these, **110 lie within the unchanged 25 mm base contact margin**. Their normals
fall in one bucket. The old four-per-bucket extremum selector retains these rows:

| Feature | Gap at discovery, mm | Gap after integration, mm |
| --- | ---: | ---: |
| `9223372036854776544` | 0.818354 | 1.052529 |
| `18218612304874036441` | 106.493497 | 79.593231 |
| `9223372036854775834` | 109.448410 | 90.538925 |
| `6801943405912091678` | 101.375536 | 101.470521 |

All four remain separated after integration. Their current-pose refresh is not
inventing a false negative distance: it queries those same selected source
witnesses correctly. The missing information is at other source locations that
the reducer discarded. The pair never receives position correction during this
tick, because the retained source witnesses do not expose its true overlap.

Six exact feature IDs in the final penetrating fresh manifold were present in
the admitted list before integration:

| Feature | Admitted gap, mm | Final fresh depth, mm | Retained at discovery |
| --- | ---: | ---: | --- |
| `9223372036854776658` | 5.204784 | 41.627860 | No |
| `356` | 7.317813 | 32.372036 | No |
| `354` | 8.762982 | 29.358711 | No |
| `958` | 5.889065 | 28.968383 | No |
| `116` | 7.311244 | 31.040457 | No |
| `1082` | 3.002011 | 26.284623 | No |

The other two final rows are optimized patch minima whose source positions and
hashed feature IDs moved. The patch identity provides the useful comparison:

| Patch | Earlier admitted witness gap, mm | Final fresh depth, mm | Earlier witness retained |
| --- | ---: | ---: | --- |
| `848` | 5.220035 | 52.737614 | No |
| `256` | 8.042646 | 43.816755 | No |

For patch 848, the final optimized source point is body 192 local
`(0.09380293027270697, 0, 0.37471383620111454)`. Querying this *same final point*
at the earlier pose gives a positive 5.671052 mm gap. Immediately after
integration it gives -52.737614 mm. Thus some patch-minimum movement occurs,
but the broader contact region and six other exact source features were already
known. This is not solely a new feature caused by coupled position correction.

The decisive stage trace is:

| Stage, substep 1 | Fresh depth, mm | Retained depth, mm | Fixed final source gap, mm |
| --- | ---: | ---: | ---: |
| After discovery | 0 | 0 | +5.671052 |
| After integration | 52.737614 | 0 | -52.737614 |
| After position iteration 0 | 52.737614 | 0 | -52.737614 |
| After position iteration 1 | 52.737614 | 0 | -52.737614 |
| Before final reporting | 52.737614 | 0 | -52.737614 |

The second-substep COM translations are 8.469224 mm for body 156 and
30.369817 mm for body 192. The trace did not record the exact expanded discovery
margin, so this report makes no numerical claim about that margin. It does show
that all six discarded exact source features were already inside the ordinary
25 mm base margin; a larger admission margin alone cannot recover their loss
during reduction. The cold subset records two discovery-envelope exceedances,
which remain visible diagnostics rather than a continuous-collision guarantee.

### Consequence for the first repair hypothesis

The proposed strict penetrating / near-speculative / farther-speculative order
directly addresses the observed reduction choice. Using the existing base
margin as the near boundary adds no new distance threshold. In this trace,
110 nearer candidates would prevent the three 101–109 mm rows from displacing
available nearer support candidates.

This is a supported hypothesis, not a proof of success: four near support extrema
may still miss a moving local minimum. Current-pose queries of retained source
points cannot discover a different source point. Candidate 1 must pass the
captured incoming-pair test before it can be credited with fixing the defect.

## Minimal dynamic reproduction and regression contract

`tests/fixtures/cycle3_incoming_pair.hpp` reconstructs the two original voxel
maps, exact grid origins, orientations, linear velocities, and angular velocities
through the public `World` API. It starts with an empty contact cache and has no
floor. The original downward speed of body 192 is 5.886000 m/s; it is not an
artificial impulse added to make the reproduction fail.

`cycle3-persistence-pair-repro.cpp` is a **frozen-failure reproducer**: a successful
exit means that the archived wrong result was reproduced. Its measured output is
preserved separately in `cycle3-persistence-pair-repro.log`:

| Measurement | Frozen uninstrumented result |
| --- | ---: |
| Initial independent SAT overlap | 0 mm |
| Independent SAT overlap after one tick | 38.228603 mm |
| Fresh manifold penetration after one tick | 45.909657 mm |
| Retained witness penetration after one tick | 0 mm |
| Fresh manifold rows | 8 |
| Full geometry discoveries | 2 |
| Maximum charged surface motion | 0.668106 voxels |
| Discovery-envelope exceedances | 2 |
| Initial snapshot reset | Exact |
| Replayed state hashes | 1/1 exact |

`tests/test_cycle3_cluster.cpp` has the forward correctness contract for the
repair: zero initial SAT overlap; finite state; independent SAT and fresh
manifold penetration at most 25 mm after tick 1 and at every tick through tick
60; exact initial reset; and 60/60 replay hashes. It retains the original solver
configuration and contains no plane-helper dependency. The root agent owns its
candidate build and execution; the diagnostic work does not claim it passed.

## Tick 41: attribution of the body-28 motion guard

The guard accumulates each applied or proposed translation norm plus bounding
radius times rotation-angle norm within one substep. This is a conservative
cumulative surface-path bound, not net COM displacement. The hook records the
charge before the guard and before the corresponding pose update. Therefore the
last charge is rejected and is **not applied**.

For body 28 in substep 1, the charge groups are:

| Source | Calls | Translation sum, mm | Rotation-bound sum, mm | Total bound, mm |
| --- | ---: | ---: | ---: | ---: |
| Velocity integration | 1 | 0.988677 | 1.244494 | 2.233171 |
| Floor pair 0/28 | 4 | 28.666207 | 67.089444 | 95.755651 |
| Body pair 28/64 | 8 | 32.246392 | 73.462104 | 105.708495 |
| **Total including rejected charge** | **13** | **61.901276** | **141.796041** | **203.697317** |

The first floor correction uses an oblique normal
`(0.397418, -0.769504, 0.499922)` and a 34.204087 mm penetration. A later vertical
floor feature, `9223372036854776786`, has penetration 23.241869 mm when corrected
in iteration 0, then 39.847865 mm when reached again in iteration 1. Corrections
against body 64 occur between these floor visits and include side and nearly
vertical normals. This shows the coupling that consumes the movement budget.
It does not establish a unique causal correction: the trace does not sample the
floor feature after every intervening pair-64 row.

After iteration-1 feature `356` in pair 28/64, the accumulated charge is
198.343220 mm, or 1.983432196 voxels. The next row, feature
`9223372036854776054`, has a 21.251244 mm penetration and proposes 2.335345 mm
translation plus 3.018752 mm rotation bound. Its additional 5.354098 mm raises
the accumulated charge to 203.697317 mm, or **2.036973172 voxels**, and throws.
The exception does not arise from one 200 mm correction or a high integration
speed at this instant.

The analytical floor path targets the incorrect floor normal and missing support
selection. It may prevent the accumulated deformation of the trajectory before
tick 41. However, body-body position corrections themselves still contribute
105.708495 mm to this frozen substep's bound. The proposed first repair does not
add manifold discovery after these corrections or change their coupling. That
remaining risk must be assessed on the changed trajectory, not assumed away.

## Subset results and limits of causal reduction

The diagnostic copier preserves exact selected body state. Warm cases also
preserve contact-cache entries and links internal to the subset; cold cases omit
the cache. Dropped outside bodies and their loads are genuinely absent. All cases
below complete one tick without the original guard exception.

| Starting tick / original bodies | Cache | Initial SAT, mm | Final SAT, mm | Fresh depth, mm | Retained depth, mm |
| --- | --- | ---: | ---: | ---: | ---: |
| 36 / 156, 192 | Warm | 0 | 38.228603 | 45.909657 | 0 |
| 36 / 156, 192 | Cold | 0 | 38.228603 | 45.909657 | 0 |
| 36 / 120, 156, 192 | Warm | 0.040237 | 35.784202 | 43.118229 | 0 |
| 36 / 120, 156, 192 | Cold | 0.040237 | 35.784951 | 43.114907 | 0 |
| 36 / 84, 120, 156, 192 | Warm | 1.513294 | 40.780496 | 43.012933 | 2.056021 |
| 36 / 84, 120, 156, 192 | Cold | 1.513294 | 40.817698 | 40.869859 | 2.064521 |
| 40 / 28, 64 | Warm | 35.787888 | 11.638461 | 12.853933 | 12.853933 |
| 40 / 28, 64 | Cold | 35.787888 | 11.638461 | 12.853933 | 12.853933 |
| 40 / 0, 28, 64 | Warm | 35.787888 | 23.657267 | 26.483201 | 14.286592 |
| 40 / 0, 28, 64 | Cold | 35.787888 | 23.977005 | 24.867535 | 13.991204 |
| 40 / 0, 28, 64, 100 | Warm | 40.879514 | 39.257465 | 45.628339 | 21.514732 |
| 40 / 0, 28, 64, 100 | Cold | 40.879514 | 43.170388 | 65.598787 | 20.858349 |

The tick-37 two-body failure is verified dynamically and does not depend on warm
starting. The tick-41 subset inputs already contain overlap, and removing the
surrounding loads removes the exact motion-budget exception. The four-body case
still violates the overlap tolerance, but it is not a minimal reproduction of
the original guard. Full warm-cache contents are reconstructed by the verified
replay and copier; the JSON records cache counts and body inputs, not serialized
warm impulses. The public cold two-body fixture needs no private cache import.

## Eight-row capacity conflict

Actual solver discoveries reach **nine penetrating normal buckets**. The first
such event occurs at tick 34, substep 1, pair 7/43. The maximum is nine both over
the completed 40-tick prefix and including partial tick 41. There are 90 actual
discovery calls with more than eight penetrating buckets **including partial
tick 41**; the instrument did not separately count completed-prefix overflow
calls. Diagnostic fresh-query calls do not contribute to this counter.

The user now requires the deepest penetrating point from every active bucket to
survive an eight-row cap. These frozen inputs demonstrate a real capacity
conflict. A changed trajectory might avoid it, but the implementation must report
the conflict explicitly if encountered. Silent omission or a hidden cap increase
would violate the new contract.

## Primary-source research

- Erin Catto, [Solver2D](https://box2d.org/posts/2024/02/solver2d/), describes
  reusing contacts with body-local anchors during substeps as an approximation.
  This supports distinguishing a correct refresh of an old anchor from coverage
  of the current contact region. Voxics's current SDF refresh is its own method;
  it is not identical to Box2D's stored-normal separation update.
- Macklin et al., [Small Steps in Physics Simulation](https://matthias-research.github.io/pages/publications/smallsteps.pdf),
  section 4.2, discusses missed contacts when trajectories change after a single
  collision phase and describes margins and contact refinement as ways to
  address that risk. It supports monitoring the discovery envelope. It does not
  establish that Voxics's current finite source sample set or reducer is complete.
- Erin Catto, [Contact Recycling](https://box2d.org/posts/2026/10/contact-recycling/),
  uses relative movement and rotation to decide when cached contact data remains
  useful. A contact's age alone is not a geometric validity test. This informs a
  possible later persistent-manifold validity repair if the measured first
  candidate still loses features; it does not justify adding more full discovery
  passes without a measured need.

The evidence supports correcting selection before general narrowphase speed
work. It leaves new-feature coverage under changing orientation and coupled
position corrections as explicit remaining risks. No claim about the full
216-body completion, sleep percentage, or performance follows from these small
diagnostics.
