# PRP-04 · collision coverage record

Cloud-only. Opened 2026-12-12 14:34 UTC. [Study brief](prp04-collision-coverage.md).
On `research/prp04-collision-coverage`, start from Physics A
[19cf1d0](https://github.com/RobVanProd/Voxics/tree/19cf1d0e0eaa0c6264dc205747450642602de650)
(tree 5d27875b2f9d05edde94df09ff2dec283d452945); the launch brief
is 5da4303820ae9b230723a970d49d0af291406890 (tree
77074b4485f00dca889c18720d8121f3afe07383). No throughput work integrated,
no PRP-03 attempt consumed, no default activation, no timing exemption.
This log distinguishes frozen-state replay from an actual gate attempt.

## C0 · reserve and preregister before modifying code

* Known layouts: mandatory plus i0…i7 and h0…h7. h2, h3, h6 and h7
  failed [the last sealed challenge](prp03-physics-A.md#fresh-challenge)
  and are now known. i5 has 0.011324 mm clearance. Preserve all current
  passes. Disable sleeping to distinguish support failure from an actual
  moving body. Do not convert rest into a sleep-count optimization.
* **Unseen** c0…c7: first four bytes, big endian, of SHA-256 of ASCII
  `Voxics/PRP-04/Collision/Coverage/{i}` for decimal i = 0 through 7.
  No observations of these layouts until the candidate is frozen and
  its known controls assessed. Report both arms; no tuning on these.
* Reproduce h6 157/193 on the native Research A entry point. Compare
  every state to the old A receipts. Probe separate captures only if
  they agree with the native history. Bound and trace the failing
  event substep by substep, not just the peak tick. Recheck h2, h3 and
  i5; h7's late motion is not presumed to share a cause with h6.
* Hypotheses to separate: (a) the field never represents the collision,
  (b) the feature samples do not cover the true crossing, (c) valid
  outward directions are lost during certification, (d) the manifold
  reducer loses valid candidates, (e) a present row under-responds. Use
  occupied-cell geometry independent of the signed-distance probes,
  and separately account for speculative, penetrating, invalid, reduced
  and solved contacts. More iterations cannot solve an absent row.
* Detached alternatives must respect material geometry, mass, inertia,
  support and unilateral constraints. No bounding-box response, oracle in
  the simulation, relaxed normal tests, forced rest, magic drag, increased
  row budget, special layouts or changed time/acceptance limits. Include
  separated and sliding controls, not merely a selected impact.
* Freeze every justified live design before its first gate run. At most
  three distinct new engine proposals per authorized study. Disclose all
  failures. Compare each eligible candidate to A, preserving repeat-hit,
  miss, wake, no-sleep, suite and geometric controls; 1, 2, 4 and 8 worker
  reset/state parity, native 216 × 360 trials. Every full tick must be
  below 4.5 ms for a timing pass. Separate timed sessions from diagnostics.
  No claim about gameplay or dedicated hardware; no Gate 2 or promotion.

## C1 · h6 loses the direction, not just the sample

**No gate attempts.** Rebuilt the unchanged, opt-in A entry point
(`--research-fixed-work --research-linked-rubble`, four workers) on
[bbd9a4b](https://github.com/RobVanProd/Voxics/tree/bbd9a4b564411a27ddbd9866becf00058cd26f53).
The executable SHA-256 starts `d26f34565369`, identical to A. Every one
of 17 initial + 360 state sequences, native reset replay, peak, physical
verdict and sleep count matched A (13/17 physical, no timing pass).
A separate read-only build recorded the search and matched the
same full trajectories for h6, h2, h3, i5, i1 and h7. No test probe
returns any geometry, impulses or decisions to a running World.

### Anatomical mismatch: h6 157/193

We independently transformed all occupied cube centers, projected
them on each local axis and all nine cross products, and maximized
the minimum penetration over all pairs. Negative depth below means
a separating gap. The substep number following the dot is zero-based.

| Substep | Start → corrected, mm | Field queries | Rejected speculative / penetrating | Min projected cone error | Raw → kept |
|---|---:|---:|---:|---:|---:|
| 36.2 | −28.229 → −0.729 | 919 | 8 / 0 | 5.425° | 0 → 0 |
| 36.3 | −0.729 → 26.754 | 894 | 59 / 0 | 5.298° | 0 → 0 |
| 37.0 | 26.754 → 52.277 | 1,079 | 78 / 32 | 5.165° | 0 → 0 |
| 37.1 | 52.277 → 79.755 | 2,063 | 59 / 82 | 5.795° | 0 → 0 |
| 37.2 | 79.755 → 80.889 | 2,850 | 53 / 112 | 0° | 3 → 2 |
| 37.3 | 80.889 → 76.423 | 2,911 | 72 / 125 | 0° | 6 → 4 |

All 18 independent depths (before, integrated, corrected) match the
prior probe to 1e−12 m. There is no invalid gradient, saturation or
failed exit in the first four calls. The projected and, where relevant,
original field directions fail the five-degree incident-cone test
**before** reduction. The first kept rows at 37.2 forecast only 1.592 mm
inward depth. An extra solver iteration cannot restore a missing row.

At 36.3 two real **open edge interiors** provide a different direction.
The active axis crosses local X on 157 cell (1,4,0) with local Z on 193
cell (1,0,0). Exactly one of four quadrants is solid at each edge. The
closest points are 21.423 and 20.967 mm from the nearest endpoint.
Their common perpendicular lies in both outward cones; their world
anchors differ by that normal times 0.729 mm to 5.2e−16 m. Relative
closing speed is 6.593 m/s, forecasting 26.740 mm penetration in
1/240 s. The first uncorrected observation is 26.743 mm.

**Falsification:** The original in-range source witnesses come as close
as 0.070 and 1.497 mm to those two points. Even *at* the independently
recovered coordinates, the public interpolated field directions miss
their source cones by **39.18° and 37.89°**. Densely checking 256
open-segment midpoints each way gives 147 + 256 valid in-range
queries, **zero** admitted. This rules out that sampling strategy, not
every possible witness. Widening the cone is unjustified. Test a
two-sided sharp edge witness on actual exposed geometry, including
re-entrant and misaligned negatives, without consulting the validator.

### Separate failure classes

| 34.3 case | Raw / kept | Free forecast, raw / kept mm | Integrated → corrected mm |
|---|---:|---:|---:|
| h2 | 140 / 4 | 24.737 / 1.096 | 25.783 → 25.681 |
| h3 | 128 / 4 | 25.913 / 1.422 | 25.357 → 25.326 |
| i1 | 135 / 4 | 28.175 / 9.022 | 24.364 → 24.330 |
| i5 | 134 / 4 | 24.402 / −0.287 | 25.031 → 24.989 |

These four calls have witnesses. The maximum free forecast can
understate or overstate actual penetration. Neither the h6 empty-pair
hypothesis nor activating whenever one forecast crosses 25 mm explains
this set. Keep i5 as a hard near-pass control.

The fastest late bodies in h6 and h7 contact **only the floor** on
301–360, not the h6 missed pair or a linked tower. Their velocity changes
balance contact impulse plus gravity to 1e−8 N·s. Body 211 travels
−274, −105, +52 mm, reaching 1.118 m/s at 339; body 216 travels
+110, −69, −47 mm, reaching 1.187 m/s at 304. These are real late
motions. This is not proof early interactions had no influence on them.

### Evidence

[Native trials](../../reports/prp04/coverage/c1-base.json) ·
[Pair and motion traces](../../reports/prp04/coverage/c1-probe.json) ·
[Independent field resampling](../../reports/prp04/coverage/c1-field.json) ·
[Reproduce](../../reports/gate1-columns/prp04_c1.sh) with
`bash reports/gate1-columns/prp04_c1.sh` on this checkpoint. 14:35–14:42
UTC, 12 Dec 2026. Native trials used 352.05 child CPU-s including
replay, plus 88.30 CPU-s for six passive captures; no timing or
unseen-layout claims. No human intervention. The local trial commit ID
differs from the connector commit above; their tree hashes are identical.

## C2 · search the actual exposed edges, not a smoothed field normal

**Detached only.** No source/option change and no live attempt.
14:43–14:54 UTC. 239.73 CPU-s across 17 passive captures; every
initial and 360-tick state sequence matches A. Each census line is a
dynamic pair at one substep, not a unique pair or a game frame.

* 1,072,282 dynamic calls → 77,392 empty (zero raw **and** zero kept)
  → 60,913 both awake → 1,366 with at least one normal rejected
  → 681 with free reach above the base contact margin; 137 of those
  above a distance-field quantum. Reach is the substep times relative
  center speed plus both angular speeds times their radii. It bounds
  instantaneous normal closing travel before other impulses or
  acceleration, **not** displacement after a solve. Another 9,182
  high-reach rejected-normal calls are **not empty**: excluded here.
* One implementation enumerates exposed edges with exactly one occupied
  quadrant. Another uses unique face/edge incidence masks from the
  existing surface patches. A segment must have two genuine outward
  normals, the opposing edge nonparallel, and both closest points more
  than a margin from either endpoint. Require positive or zero gap
  within the margin, the perpendicular strictly inside both support
  cones, and approach fast enough to traverse the gap. No SAT feedback,
  no extra queries or widened cones. Oversized geometry (>512 faces per
  shape) is unsupported, never partially scanned.
* Across 681 captures the second implementation screened 6,852,715
  segment pairs; 2,366 passed direction and gap checks, 38 had an
  interior witness, 16 approached, **five** predicted a crossing.
  Counts and the five witnesses agreed with independent occupied
  geometry (largest absolute coordinate/normal/speed/time difference
  2.67e−15 in native units). All five matched when bodies swapped and
  after common translation. Each rejected equal velocity, separation,
  tangent-only motion, insufficient approach and too-small margin.
  All 15 nonempty 2×2 sections passed seam/convexity checks, including
  both diagonal conventions and all re-entrant orientations. A 600-face
  shape returned unsupported without emitting a point.

| Case / event | Pair | Gap, mm | Forecast inward, mm | Corrected inward in A, mm |
|---|---|---:|---:|---:|
| h0 45.3 | 123/129 | 0.529 | 3.518 | 3.600 |
| h3 49.2 | 202/203 | 0.452 | 1.205 | 1.307 |
| h6 36.3 | 157/193 | 0.729 | 26.740 | 26.754 |
| i1 48.0 | 206/212 | 0.745 | 2.141 | 2.160 |
| i5 136.2 | 140/141 | 1.609 | 0.480 | 0.572 |

Only h6 crosses a quantum (0.25 × smaller voxel size) on this
screen. Test a conservative fallback for a single unambiguous sharp
crossing on an empty pair at that scale. This is a decision to narrow
exposure, **not** a general no-tunneling proof. The screen is blind to
deep existing penetration, closed/skewed endpoints, slow and sleeping
pairs, and lost witnesses in nonempty manifolds. Test those latter
losses separately. Do not infer actual contact response or speed from
this screen.

[Events, corpus receipts and observed corrected depths](../../reports/prp04/coverage/c2-cases.json) ·
[Independent agreement](../../reports/prp04/coverage/c2-mask.json) ·
[Reproduce after C1](../../reports/gate1-columns/prp04_c2.sh).

## C3 · the missing row can help; the same late seed cannot

**Detached, one tick only.** 14:55–15:01 UTC; 41.01 child CPU-s on
five projections plus compilation. The only live World was unchanged
Physics A. Copy its 216-body state and impulse history just before
tick 36 (h6) or 34 (the other layouts). Generate the four substeps of
the A solver from the pinned source and run on disposable data, dropping
final cache publication, sleep, tick advance and any later feedback. No
pending events or sleeping bodies. The unmodified branch matched all
217 poses and linear and angular velocities exactly at tick end in each
case; native hash prefixes match C1. SAT and energy are read-only
telemetry. Neither the FNV prefix nor the current engine was changed.

Four arms: 0 = A; 1 = single, positive-gap sharp crossing from C2 on an
otherwise empty, fast, valid, speculative-only dynamic rejection;
2 = alert the existing component seed if four closed but compressing
points predict less than the slop while a currently omitted point
inside the base margin is closing by more than one quantum;
3 = both. The sharp geometry joins the normal solver before hydration,
with its own key class. The alert changes no contact slots. Each
admission arose from the state (no target ID or target time test).
Values are the **tick-end maximum across all dynamic pairs**, mm:

| Case | A | Sharp | Alert | Both |
|---|---:|---:|---:|---:|
| h6, 36 | 26.754 | 10.858 | 26.754 | 10.858 |
| h2, 34 | 25.681 | 25.681 | 27.303 | 27.303 |
| h3, 34 | 25.326 | 25.326 | 25.208 | 25.208 |
| i5, 34 | 24.989 | 24.989 | 24.989 | 24.989 |
| i1, 34 | 24.330 | 24.330 | 24.330 | 24.330 |

The h6 row was added at 36.3. It carried **452.312 N·s** normal and
144.833 N·s tangential impulse (inside the friction disk). Its own
pair had no positive measured overlap afterward; 120/156 became
the worst pair. Six connected bodies changed, none outside that stack.
Full mechanical energy decreased by 1,668.36 J more over that tick than
in A. Surface travel rose from 0.310 to 0.335 voxel (cap 2.0); the
estimated reach allocation was exceeded in **both** runs (peak ratio
1.772 → 1.886). This telemetry vetoes sleep for affected bodies and
is **not** the hard travel cap. It limits any extrapolation to later
steps. The independent i5 *uncorrected* depth still reaches 25.031 mm,
as in C1.

**Reject the late alert:** although both affected components accepted
the seed and mechanical energy fell more, h2 got worse and h3 stayed
above 25 mm. An impulse on existing closed points does not necessarily
constrain the opposite, approaching edge. Test a causal intervention
earlier before considering a combined proposal. A better h6 step is
not evidence about tick 37 or sleep at tick 300. No live attempts.

[Projection receipts and ablations](../../reports/prp04/coverage/c3-projection.json) ·
[Reproduce](../../reports/gate1-columns/prp04_c3.sh).

## C4 · intervene while the patch is still rolling, not afterward

2026-12-12, 15:16 UTC. Still Physics A only; **no live attempt**.
A diagnostic used the failing pair's label to test *when* a component
initialization could help. All numbers below are whole-scene worst
independent dynamic voxel overlap, mm, end of tick 34. Only the start
state was retained; no projected state was stepped a second time.

| Developer case | A | Forced 34.0 | Forced 34.1 | Forced 34.2 |
|---|---:|---:|---:|---:|
| h2 | 25.681 | 17.327 | 25.088 | 17.327 |
| h3 | 25.326 | 24.541 | 24.377 | 20.398 |
| i1 | 24.330 | 9.686 | 9.686 | 21.966 |
| i5 | 24.989 | 24.976 | 21.925 | **27.539** |

So, even restricting attention to this small panel, indiscriminately
shifting the alert one substep earlier is not safe. The alternative in
C4b is label- and clock-free. Look for a rolling four-point patch:
all represented gaps within margin, at least one still positive, some
points opening and some closing, inward forecast depth and opening
travel both within the slop. Its fastest qualifying omitted SDF point
is moving more than a field quantum in a free substep, but is forecast
to remain separated, inside the base margin. Request the existing
component impulse seed on the **retained** constraints. No insertion,
truncation, extra pass, oracle data or motion edits.

The 17 full **passive** runs reproduced every A state. From 693 compact
arrivals, 390 had both velocity signs. 44 retained a positive forecast
gap and bounded opening (before the final inward-slop test). Projected
all represented ticks plus every tick 34 and h6 tick 36. There were
29 front requests in 20 of 30 disposable ticks, and one sharp fallback
in a different tick. Every null mode reproduced the native poses and
velocities; detections were cross-checked at onset. All complete tick
energy balances stayed negative, including potential (least loss:
20,981.93 J); this is not a per-contact work certificate.

* **29/30** projected ends under 25 mm, with no new threshold failures.
  h2 and h3 fell to 17.327 and 20.398 mm respectively. The mandatory
  tick fell from 22.510 to 20.904. i5 kept its 24.988676 mm peak, but
  **25 other bodies changed**. i0 tick 34 worsened 18.399 → 18.888.
* The remaining failure was h6 **34**, not 36: a different pair,
  **129/165**, 28.211 → 28.010. The sharp event two ticks later cannot
  fix this. Isolate first arrival of that pair before the freeze.
* Computed in the cloud, child CPU-seconds: 32.959 localized, 248.369
  passive, 248.907 projections. Compilations separate. The held-back
  c layouts remain unseen. This is **not** 29 full gate passes.

[Forced offset receipts](../../reports/prp04/coverage/c4-lead.json) ·
[Paired cases](../../reports/prp04/coverage/c4-panel.json) ·
[Commands](../../reports/gate1-columns/prp04_c4.sh).

## C5 · the small patch can support a moment, but has no spare point

2026-12-12 15:20 UTC. Physics A only. No live variants tested yet.
The other h6 impact at 34.0 has 10 raw records but only three distinct
retained locations, all closing from outside margin, with 9.428, 11.737
and 21.449 mm gaps. Two carry the first impulse. An early component
initialization on this pair alone reduces its final 28.211 mm to 1.416
or 1.739 mm at 34.0 or 34.1. Waiting until 34.2 leaves 28.010 mm.

Challenge C4 with a distinct *first-touch* request, eligible only
without contact history. Require the entire reduced patch to be outside
the base margin, within a quantum, and forecast to cross during this
free substep. Require projected doubled triangle area greater than margin
squared and fastest travel plus margin greater than one quantum.
Compare the minimum spanning support (three, hence no redundant vertex)
with accepting four as well. No constraints inserted by this request.

Full passive A scan: 99 cold events (13 three-point) and 29 rocking
events. Each observer reproduced A for 361 states including baseline.
Project **every** implicated tick, all tick 34s and h6 tick 36. Prefix,
null arm, previous C4 results, motion, and first request tuple(s)
rechecked. Recomputing later substeps within a disposable tick may remove
or create further requests; the full arm does not read the A event log.

| Detached rule | Tick ends over 25 mm | Requests | Body-state differences vs A, summed over 57 trials |
|---|---:|---:|---:|
| A | 5 | 0 | 0 |
| C4 | 2 | 29 | 141 |
| C4 + cold three | 1 | 41 | 206 |
| C4 + cold three or four | 1 | 127 | 605 |

Both cold schemes reduce h6 tick 34 to 17.649 mm (111/147 now worst).
All 56 starts within 25 mm ended within the limit in both schemes.
The **57th is a failure**: h6 tick 37 already starts at 26.754 mm
in A. Neither scheme can undo it. All reach 76.423 mm by the end.
The hypothesis for the first live trial is prevention at 36.3, *not*
recovery from a piece that has already passed through. One isolated
tick cannot establish prevention, later dynamics or five-second rest.

Choose the minimum spanning patch: the broader scheme changes almost
three times as many body states for no extra passes. Both have one
sharp insertion, all full-tick energy changes remain negative and
motion stays at most 0.382 voxel. Observer CPU 237.331 s, projections
472.386 s (separate from source builds and localization). No fresh
c-family layout examined. Pass/fail here is solely end-of-tick SAT,
not Gate 1. A full live falsification is now warranted.

[Observer](../../reports/prp04/coverage/c5-patch.json) ·
[Four arms, starting depths and local evidence](../../reports/prp04/coverage/c5-compare.json) ·
[Reproduction](../../reports/gate1-columns/prp04_c5.sh).

## C01 · freeze before live qualification

2026-12-12 15:22 UTC. **PRP-04 shared live proposal 1 of 3**.
Coverage only. No work-policy or performance proposal merged, no
reserved PRP-03 attempt consumed. C5 is
[a040a94](https://github.com/RobVanProd/Voxics/tree/a040a941b35c2d33d402d5860b2d30ed55281f2c).
The preregistered first-touch screen uses exactly three points, not
the broader equivalent-coverage rule. Independent branches of this
single opt-in hypothesis are the C3 sharp fallback, C4 rolling front
and C5 cold triangle; replay ablations are recorded above. The latter
two only request initialization of the existing constrained problem.
The sharp fallback supplies a single new normal to a previously empty
pair, in the existing discovery, with its own cache class. No floor,
solver, damping or sleep changes. Domains over 512 surface patches
on either body fall back to unchanged A without partial search.

Opt-in: use the fixed build and `--research-collision-coverage` (or
the corresponding WorldConfig switch with all A prerequisites).
Without it the policy, cache keys, hash and output columns stay A's.
With it the normal state hash is separately tagged, applying the
existing hashWord function to `0x5052503034433031` **last**, so it is
possible to compare against every A state up to first intervention.
Event counts and canonical digest are telemetry, not solver inputs.

Source and local Release SHA-256 before qualification:

* World `088415c5a8670546c4c35f783ab74dd288bf868f9da8365ac3514d13318f6fb1`
* coverage `937f1d9183de8cef1564b989184aae4b5847465ae9dccbd10b7d6e7baa844400`
* edge `69732162db37d7d77fb15f096da55fb382ff1e5fc55553f6cf52f17a92233882`
* gate `a46b9bde6ff50300335c79116f44ea270bdf794a5e41ce4858af10af282706d7`
* column `818d894ab47e4cb30ec6cb16be0d1de01ef9c4e7a604a800db21fc3d3e7f2866`

At this freeze the geometry/policy constructor unit ran with no
simulation steps. Planned qualification: unchanged column, normal and
fixed control suites, forced-policy diagnostic and repeated hit/miss;
all 17 known native layouts × 1/2/4/8, paired A controls, no-sleep
motion and actual post-rest perturbation before the fresh C0 challenge.
Native fixed-build timings interleave A/C, reverse order on alternate
pairs, eight pairs at eight workers on mandatory, no observer copies;
report every 360-tick distribution, caller and phase breakdown at
tick 34, crowded 36–65 and misses. No best-run selection. The 4.5 ms
ceiling remains strict. No Gate 2, throughput claim or default change.

## C01 · live baseline comparison, first four-worker panel

2026-12-12 15:33 UTC. C01 **not qualified**. The first full live
matrix has better coverage at the cost of a missed sleep control.
The executable was built before the first simulation and frozen at
[b24eceb](https://github.com/RobVanProd/Voxics/tree/b24eceb6a65a0c49e666a9332e34066eabc22fa0).
The local CLI records identify commit
`946c0d0dfa4c9ea697b3a0a99e5f078d5a8d0a46`; the connector authored the
remote commit above and the exact tree on both sides is
`fd7a4dd5bcb868ea61b8d104d6483a6998429b08`.
A here is the unchanged PRP-03 native archive; a second fresh run of
that same mode in C01, all worker counts and other controls are separate.

| 216 pieces, 360 live ticks and complete reset replay | Physics A | Coverage C01 |
|---|---:|---:|
| SAT, solver and floor depth all ≤25 mm | 14/17 | **17/17** |
| All physical checks, including sleep | 13/17 | **14/17** |
| Original nine physical checks | 9/9 | 8/9 |
| Old challenge eight physical checks | 4/8 | 6/8 |
| Strict timing | 0/17 | 0/17 |

These are **known** layouts; no results for the new c family here.
Independent corner checks reconstructed the captured peak contacts and
floor. Full reset replay matched at all 360 ticks per run. Each native
process returned 1, not 0. These correctness runs shared compute and
are **not** the planned fresh clock comparison.

* **h2, h3**: recover both sleep and depth requirements. End-of-tick
  occupied overlap peaks 25.681 → 17.327 and 25.326 → 22.076 mm.
* **h6**: 76.423 → **21.223 mm**. At tick 34 three early requests
  constrained the other stack; at 36.3 the only new sharp row was
  157/193, and tick 37 ended at 10.139 mm. Still **211** asleep at
  300, **213** at 360. Piece 211 reaches 1.118 m/s and descends
  104.7 mm from 300 to 360. **h7**: still 213 then 214; piece 216
  reaches 1.187 m/s and descends 69.0 mm. Neither is just a timer.
* **i5: an actual regression.** Peak SAT holds at 24.988676 mm, but
  first all-asleep moves 286 → **301**. Piece 213 is the one awake at
  300. Its angular speed was still 0.127299 rad/s on 276. Independent
  records show every quiet predicate met 277–300 inclusive. At the
  nominal clock, 24/60 = 2/5 second. Precisely multiplying the stored
  binary64 interval by 24 leaves it **half** a last-place unit short
  of the stored duration. Repeated addition returns 0.39999999999999997
  (one unit short); a single rounded product gives 0.4. This offline
  arithmetic comparison does **not** change the kinetic history or
  rescore the trial. Both the different motion and the final comparison
  matter. No duration, timer, threshold or sleep rule changed.
* **Mandatory**: 22.510 → 21.613 mm; sleeps at 148 instead of 140.
  The six-piece prerequisite sleeps at 98, 7.340 mm SAT, 90.983%
  warm matches. Ordinary Make tests and policy tests passed. Clean
  fixed CI: 57 CTest plus ten Python. The repeated-hit test and both
  misses preserve all 12,315 observed body rows against stock; each
  1,000-tick case replays exactly at 1/2/4/8. This does not establish
  the post-pile wake check.

[Full comparison, events and movements](../../reports/prp04/coverage/c01/first.json) ·
[Original nine](../../reports/prp04/coverage/c01/c01-first-nine.json) ·
[Eight known challenges](../../reports/prp04/coverage/c01/c01-first-transfer.json) ·
[Exact quiet clock](../../reports/prp04/coverage/c01/quiet-clock.json) ·
[Six-body check](../../reports/prp04/coverage/c01/prp04-c01-column.json) ·
[Hit and miss](../../reports/prp04/coverage/c01/repeat.json) ·
[Reproduce](../../reports/gate1-columns/prp04_initial.sh).

To reproduce the frozen tree, put the five post-freeze scripts
`prp04_initial.{sh,py}`, `prp04_origin.py`, `prp04_origin_report.py`
and `prp04_quiet_clock.py` together **outside** the clean checkout and
invoke the shell script from its root. The passive program recompiles a
separate observer only, and checks every state including the initial
hash against the official replay. It reports events after selection;
neither the sampled body nor the time diagnostic affects the solver.

## C01 · known layout replays and side-contact transfer

2026-12-12 15:46 UTC. No engine or policy revision since the C01
freeze. Two arms in the **same native executable**: A with
`--research-linked-rubble`, C01 with `--research-collision-coverage`.
Each process captured 360 ticks and repeated them after full reset.
1, 2, 4, 8 workers all agreed **within** each configuration, on
the complete state sequence and common physical observations; the
checks compare lists, not just their digests. Worker counts include
the caller. The original 17 four-worker C01 trials are a subset of
this matrix, not additional replications.

| Known group | A passes | C01 passes | Native processes (A+C01) | Independent peak checks |
|---|---:|---:|---:|---:|
| Mandatory + i0…i7 | [9/9](../../reports/prp04/coverage/c01/rub-nine.json) | [8/9](../../reports/prp04/coverage/c01/cov-nine.json) | 72 | 72 SAT + 72 floor |
| h0…h7 | [4/8](../../reports/prp04/coverage/c01/rub-transfer.json) | [6/8](../../reports/prp04/coverage/c01/cov-transfer.json) | 64 | 64 SAT + 64 floor |

**136 native processes; 48,960 forward ticks and 48,960 reset ticks.**
These used 2,943.810 child CPU-seconds including replay and collection.
The opt-out arm matches the published A history and physical traces in
**all 17**. The candidate's hash includes one extra final tag. After
accounting for it, 15/17 first differ on a reported request tick; i4
and i7 never differ in state. No pre-intervention physical divergence.
Known C01 remains 14/17, including the real i5 loss. Each complete
run still misses the timing budget. Clocks here are unisolated and
cannot establish comparative speed.

### i5: delayed collision, not a missing contact at 58.2

The 140/176 pressure front was one of five rolling requests at 34.2.
Those bodies differed at 34.2; body 212 on the same original column
first differed at 36.3. Body 213 on its neighbor first differed at
58.2. This is a path for propagation, not proof of a unique cause.

A second passive capture tested the pair directly. Reconstruct all
occupied cells of 212 and 213 and use the 15 separating axes of each
oriented cube pair at discovery; a positive minimum gap means every
cell pair has a separating axis. It is **not** a Euclidean distance.
The first different response on 213 coincides with genuinely different
geometry. At 58.2 A already overlaps by **0.708 mm** and applies
**26.634 N·s** normal impulse. C01 is still **6.427 mm clear** and
emits no constraint then. Its first rows at 58.3 are unloaded, first
positive normal impulse at **59.1**, three substeps after A. At 59.2
its overlap peaks locally at **1.904 mm**, not a 25 mm failure. Across
ticks 56–99, positive reactions span 21 versus 31 substeps and total
64.078 versus 88.190 N·s. Total unsigned normal impulse is not energy
or a quality score. We have not established which individual request
caused 213's late motion. No sleep or clock change.

### h6 and h7: the late movers are separate

For the original six-body column containing each late tip (211 and
216), collect kinetic and gravitational potential energy at every
substep boundary, after gravity, velocity solution, pose integration,
position correction and after each sleep decision, ticks 301–360.
All **1,260 stage records per arm per layout** and the dynamic
cross-boundary contact records match A exactly; neither column has
a solver row to another dynamic column in that interval. Both can
still exchange impulse with the floor.

| Layout | Kinetic start → end, J | Potential change, J | Combined change, J |
|---|---:|---:|---:|
| h6 | 232.609 → 117.479 | −672.426 | −787.556 |
| h7 | 280.107 → 13.060 | −400.493 | −667.540 |

The measured interval is a continuing descent with net mechanical loss,
not a quiescent column waiting on an expiry. The stage sum is a check
for missing samples, **not** a conservation proof or an explanation
of the earlier onset. Each observer reproduced its native history,
including the initial state. No observer fed impulses back to the engine.

### Perturbation and regression checks

* After 360 native ticks, apply a center-of-mass impulse corresponding
  to +0.2 m/s on x, not a pose or sleep override. Mandatory, i4 and
  i5 woke six pieces each, i7 woke twelve. All 216 stayed settled
  again from tick 386, 386, 387 and 392 respectively through 480.
  Whole histories matched reset and workers, including the post-impulse
  state. This does not backdate i5's first rest.
* Separate opt-in constructor coverage for the legacy regression corpus:
  **156,743** tracked steps over 38 test names. 57 CTest and ten
  Python checks passed. The explicit contact-block and coverage-mode
  tests kept their own opt-in/out assertions.
* Six selected CTests passed under ASan, UBSan and libstdc++ assertions;
  leak detection was disabled, so **no leak result**. The optimized
  GCC 14.2 array-bound warning in the four-entry TrialRows sort remains
  a limitation, not ruled out by this subset.

[Intervention ledger](../../reports/prp04/coverage/c01/effect.json) ·
[Body history](../../reports/prp04/coverage/c01/origin.json) ·
[Propagation and energy](../../reports/prp04/coverage/c01/link.json) ·
[Neighbor SAT and impulses](../../reports/prp04/coverage/c01/neighbor.json) ·
[Wake check](../../reports/prp04/coverage/c01/wakes.json) ·
[Legacy corpus](../../reports/prp04/coverage/c01/corpus.json) ·
[Sanitizer receipt](../../reports/prp04/coverage/c01/sanitizer.txt).

Reproduction: copy the post-freeze `prp04_*` diagnostic additions from
[the tools folder](../../reports/gate1-columns/) together outside the
clean frozen C01 checkout. In that checkout run `prp04_initial.sh`,
then [prp04_qualify.sh](../../reports/gate1-columns/prp04_qualify.sh)
and [prp04_sanitize.sh](../../reports/gate1-columns/prp04_sanitize.sh).
The local and remote commit names differ as noted above; verify the
tree. This checkpoint is **not** a fresh-layout, no-sleep or clock
verdict.

## C6 · preregister a finite-turn falsifier, before opening c

2026-12-12 15:47 UTC. Detached diagnostics only; **no new live
proposal**. The no-sleep repeats are still running. No c results yet.

On the original A tape, i5's 140/176 front has only 0.022 mm of
opening in a first-order free step. It participates in the transfer to
the late piece. Rather than tuning an opening threshold on that pair,
test whether the *sign itself* can be defended. Among every rolling
request in 17 known native A histories, compare:

1. Original sign of normal-point velocity, multiplied by the substep.
2. A sufficient sign under finite rotation: project both actual free
   rigid displacements onto the original normal. Require at least one
   represented opening and one closing that retain their signs.
3. An analytic certificate: the first-order normal travel for each
   witness can vary by at most
   `h²/2 · Σ |ω × (ω × r)|` for constant world twists; the sum
   covers both bodies. Require simultaneous signs that survive this
   bound, without using a scalar tuning value.
4. As a countercheck, transport the normal with either body and test
   sign agreement in both frames. This is not the same as a certified
   change of the nearest distance between occupied sets.

Check the explicit rotation against the bound on **every** witness.
If a rule suppresses the local i5 request but loses h2 or h3's repaired
fronts, reject that rule. If it suppresses none of the implicated
requests, do **not** use it as evidence for an i5 repair. No new live
proposal on this basis alone. Continue to treat h6/h7's later motion
as a separate problem. Do not adapt to c outcomes. For any subsequent
approved candidate, independently reserve d0…d7, big-endian first
four bytes of SHA-256 of ASCII `Voxics/PRP-04/Collision/Verification/{i}`
for decimal i=0 through 7. Check distinctness against all previous
seeds. Do not observe d while qualifying C01.

### C6 results · the small opening is real

15:57 UTC. **No second live proposal.** All 17 passive A runs
reproduced their 361 state hashes, and all 29 rolling-front onsets
matched C5. The explicit rotation checks kept **all 29**, whether
projecting on the original normal or requiring the same signed
direction in both transported frames. All 116 witnesses lay inside
the analytic displacement bounds. The implicated i5 witness opens
**0.0218 mm** in the linear calculation and **0.2474 mm** after
rigid rotation; the normal-transport alternatives give **0.2394**
and **0.2639 mm**. The velocity sign was not spurious.

The conservative first-order error certificate admits **23/29**.
It omits 140/176 because 0.0218 mm is smaller than its **0.3094 mm**
remainder bound. That is *not* evidence that 140/176 was actually
closing. The test is potentially useful as a sensitivity filter, not
as proof that C01 computed the wrong contact.

Repeat all **26** C5 single-tick snapshots with at least one C01
intervention. The other 31 had none, so a pure subset trigger cannot
change their input histories or first decision. In particular the
already over-limit start of h6 tick 37 **remains a failure**. No
projected output is stepped again. Recheck the null and C01 arms
against C5, disposing of every alternative.

| Detached rule | Selected tick ends >25 mm | Pressure requests | Body-state changes vs A |
|---|---:|---:|---:|
| A | 4/26 | 0 | 0 |
| C01 | 0/26 | 41 | 206 |
| Finite-step sign | 0/26 | 41 | 206 |
| Error-bound sign | 0/26 | 35 | 178 |

All three alternatives also emit the same one sharp row. With the
bound, the implicated five i5 bodies (32, 68, 104, 140, 176) return
to their A poses and velocities at the end of 34. The h2/h3 and h6
critical improvements remain intact, but h7's unrelated tick 34
worsens **18.682 → 20.704 mm**. Neither these starts nor the error
bound establishes a repair of the later live response. No adaptation
to fresh results. Observer 256.155 CPU-seconds; detached projections
227.391 child CPU-seconds excluding builds.

[All witnesses and eight unused distinct verification seeds](../../reports/prp04/coverage/c6-turn.json) ·
[Every projected event and changed set](../../reports/prp04/coverage/c6-projected.json).
Run [prp04_finite_turn.sh](../../reports/gate1-columns/prp04_finite_turn.sh)
with the known C01 data, using the same external diagnostic folder as
before. The [disposable projections](../../reports/gate1-columns/prp04_turn_projection.sh)
use the unchanged [C5 checkout](https://github.com/RobVanProd/Voxics/tree/a040a941b35c2d33d402d5860b2d30ed55281f2c)
and C5 inputs instead: pass that run's `build/prp04-c1` as the first
argument. This separation prevents any alternative from running inside
a live step.

## C7 · both late tips lack physical support at the deadline

2026-12-12 16:03 UTC. **No new live proposal.** After the two
pieces hit the floor the question changed. Were missing floor points
depriving the solver of an otherwise real equilibrium? Or were the
pieces still rolling through unsupported orientations? A sleep flag
could hide either one. Inspect the last 24 nominal ticks up to tick
300, all four substeps, and then the last second. These are discovery
poses, not just end-of-tick summaries.

**Observation.** In the C01 run without sleeping, both problematic
tips are in motion at all 96 substeps from 277 through 300. Each
has only floor rows or none. In a separate ordinary C01 replay,
the grid transforms, centers, velocities and masses of each of these
tips match its sleep-disabled capture exactly on all **640** recorded
substeps from 201 to 360. The i5 comparator diverges already at the
start of this window; we do *not* substitute that no-sleep history
for its ordinary motion.

**A missed side contact?** Independently visit all 215 other dynamic
maps from the ordinary replay, without the engine's broadphase, SDF
or contact filters. Project enclosing oriented grids onto separating
axes, falling back to all occupied cube pairs for boxes not proven
more than 5 mm apart. Across 336 substeps per tip (277–360), even
the enclosing grids have clearance lower bounds of **313.876 mm**
for h6 and **867.026 mm** for h7. These are conservative projected
bounds, not center distances. No dynamic neighbor was near enough
to provide the missing reaction in this interval.

**Rows.** Rotate the impulse signs and lever arms to the moving
body, reconstruct the post-gravity to post-velocity-solve momentum
change, and compare with the actual output. Worst absolute component
error on the four candidate runs is below 5e−13 (N·s or N·m·s).
Separately ask whether *any* set of nonnegative loads in the friction
disks on the available rows could balance gravity or cancel that
body's post-gravity momentum in one substep. Even granting the
speculative rows, neither is possible on **96/96** for either tip.
A contact-free sample is also impossible, with no LP needed. It is
not a claim that a correct solver ought to arrest a moving body in
one step. The earlier [force-cone verifier](../../reports/gate1-columns/load_cone.py)
rechecks feasible loads and strict separating directions against the
circular cones, not just a polygonal solver status. On h2's control
tip 184 both demands are feasible on closed rows in all 640 samples.

**Geometry.** Challenge the conclusion without using the engine's
selected rows. Clip *every occupied cube* against each test height.
The retained corners and crossed edges give the vertices of the
clipped cells. Grant vertical support and Coulomb friction (μ=0.7)
anywhere on that material, even slightly above the floor. This is
more generous than contact restricted to the floor. In static
balance, the vertical-load-weighted horizontal point must reach the
center-of-mass projection up to an allowance of
`μ · (y_max − y_min) / 2`. Indeed, the horizontal reaction sum is
zero, so subtracting the height midpoint leaves the same horizontal
moment and bounds its magnitude by this allowance times the total
vertical load. Verify each separating direction on *all* the clipped
vertices and require clearance above this allowance plus 1 nm.
A projection strictly inside the hull admits a vertical load
distribution for this enlarged geometry, not a guarantee of rest.

| Ordinary C01 tip | 277–300: no static support within 5 mm | 301–360: no static support within 5 mm | 277–300: no static support even within 25 mm |
|---|---:|---:|---:|
| h6, 211 | **96/96** | 240/240 | 76/96 |
| h7, 216 | **96/96** | 222/240 | 66/96 |
| i5, 213 | 0/96 | 0/240 | 0/96 |

At actual floor height, 94/96 poses in each failing case have no
material on or below the plane; the other two still cannot balance.
At 1.5 mm both fail all 336. The 25 mm column deliberately grants a
very large support region for sensitivity, **not** a new contact
margin. It has 3 and 6 unresolved samples respectively in the first
window, excluded from the impossibility counts. At 5 mm i5's
projected center is strictly inside the support region for all 336.
An expected contrast: the no-sleep **A** i5 run includes 672 further
rows to 177 with no positive normal impulse in this window. It was
caught by the non-floor check and is not interpreted as floor-only.

**Verdict.** Adding another point to the late floor patch cannot make
h6 or h7 statically stable during that final quiet window without
inventing support. This is a local exclusion at the recorded poses,
not proof that the preceding trajectory was correct, or that a
different impact response could not change the later path. The idle
threshold, contact reach and C01 acceptance verdict are untouched.

[Force and torque results](../../reports/prp04/coverage/c01/tip.json) ·
[Clipped material checks](../../reports/prp04/coverage/c01/floor.json) ·
[Clearance audit](../../reports/prp04/coverage/c01/isolation.json) ·
[Reproduction](../../reports/gate1-columns/prp04_late_support.sh).
Use the external diagnostic folder and ordinary plus no-sleep native
receipts at four workers. Every passive executable binds all 361
states to its own native CLI run. No coverage request or diagnostic
output was read back by the simulator. Passive world processes cost
244.121, 195.280 and 64.558 child CPU-seconds respectively; analysis
and compilation excluded.

Codes in `tip.json`: F = sufficient closed retained rows; G =
retained with speculative rows; R = sufficient closed raw + retained
rows where retained alone is insufficient; S = wider set including
speculative rows; X = impossible even granting the whole observed
set, or no rows; ? = inconclusive. Other bodies are unconstrained
for this single-body question. In `floor.json`, E = empty band,
X = independently excluded, P = interior projection, ? = unresolved.

## C8 · no-sleep cross-check, all known layouts

Native C01 and A, **sleeping disabled**, each known layout once per
1/2/4/8 worker count: 136 fresh native processes, 48,960 forward
ticks plus full reset replays. All 216 bodies remained active on
every tick, and every ordinary sleeping-gate result is ineligible
here. Reparsed all receipts, hashes, independent peak-corner inputs
and full state/physical sequences. Every worker replay matches the
other three for its own layout and arm. Opt-out A also agrees with
all **nine** available PRP-03 no-sleep histories, not just their
classifications. The other eight A runs are new paired controls.

| Late-motion diagnostic only | A | C01 |
|---|---:|---:|
| Geometry, interaction, guards and both late speed limits | 13/17 | 15/17 |
| Geometry, interaction and guards alone | 14/17 | 17/17 |
| Child CPU seconds for 68 processes | 4,077.543 | 4,063.791 |

At 301–360 both h6 and h7 still move, with identical maximum linear
speeds between arms (1.1182 and 1.1868 m/s). Their maximum angular
speeds are 3.2235 and 3.7248 rad/s. C01 i5 peaks at 0.002353 m/s
and 0.001121 rad/s over those ticks. **The ordinary i5 regression
remains**; these results are corroboration of motion, never a
replacement verdict. They are not timing benchmarks.

[Mandatory plus original eight, C01](../../reports/prp04/coverage/c01/cov-awake-nine.json) ·
[A](../../reports/prp04/coverage/c01/rub-awake-nine.json) ·
[Prior eight, C01](../../reports/prp04/coverage/c01/cov-awake-transfer.json) ·
[A](../../reports/prp04/coverage/c01/rub-awake-transfer.json) ·
[First interventions and divergence](../../reports/prp04/coverage/c01/effect-awake.json).

Provenance note: 18 of the 136 processes ran on an identical clean
detached copy. The original independent reader allowed the literal
branch name HEAD, but the native CLI uses `git branch --show-current`,
which reports the **empty string** when detached. Its first read
stopped on this. The post-freeze reader accepts that representation
only for the pinned local object, tree **and** binary hashes. There
were no native reruns, edited manifests, changed qualification rules
or omitted rows. A second queue reaching an already active n=1
process stopped on the existing-output guard before launching
another copy; the first owner completed it normally.

## C9 · isolated A/C01 clocks, 8 mandatory pairs

One fresh process per arm and pair from the same executable, plus an exact reset
inside each. This is the **fixed-work research** binary shared by
both configurations, not the independent throughput build. No
observer executable, no overlap with our correctness or throughput
jobs. Dot Cloud shared AMD EPYC 9V74 guest, CPUs 0–8 visible to this
process, eight workers including caller. This does not reserve the
host. Mandatory seed 1448040521, 216 pieces, four substeps, 360
ticks, AB then BA alternately. 16 processes, 5,760 raw forward
samples. After every clock pass the state hash sequence and physical
records must match that arm's earlier matrix. They do. Neither arm
earns a timing pass. The coded threshold applies to a complete tick,
not to each phase. Nearest-rank percentiles, midpoint median. No
clipping of spikes. At tick 34 there are only eight samples per arm,
so p95 and p99 are both the observed maximum.

| Arm | Ticks | Measurement, ms | Mean | Median | p95 | p99 | Max | ≥4.5 ms |
|---|---|---|---:|---:|---:|---:|---:|---:|
| rub | all | step_return_ms | 3.207 | 0.526 | 13.016 | 17.041 | 38.282 | 712/2880 |
| rub | crowded | step_return_ms | 13.642 | 12.682 | 18.060 | 29.261 | 38.282 | 240/240 |
| rub | tick34 | step_return_ms | 14.965 | 14.356 | 19.848 | 19.848 | 19.848 | 8/8 |
| rub | tick34 | solver_ms | 5.703 | 5.589 | 7.055 | 7.055 | 7.055 | 8/8 |
| rub | tick34 | narrowphase_ms | 8.803 | 8.499 | 12.362 | 12.362 | 12.362 | 8/8 |
| cov | all | step_return_ms | 3.313 | 0.526 | 12.785 | 16.014 | 56.391 | 741/2880 |
| cov | crowded | step_return_ms | 13.249 | 12.504 | 16.200 | 36.025 | 56.391 | 240/240 |
| cov | tick34 | step_return_ms | 14.521 | 14.748 | 16.611 | 16.611 | 16.611 | 8/8 |
| cov | tick34 | solver_ms | 5.538 | 5.405 | 6.489 | 6.489 | 6.489 | 8/8 |
| cov | tick34 | narrowphase_ms | 8.465 | 8.947 | 9.699 | 9.699 | 9.699 | 8/8 |

`rub` is A, `cov` is C01. The caller clock surrounds the entire
`World::step()` return, before the separate hash and independent
oracle. Crowded is ticks 36–65 inclusive. All samples include the
idle tail **in the all row only**; the low median does not represent
an impact. Phases are not individually gated and their separate
medians need not add to the total. The native internal physics clock
missed 712 and 740 calls. In pair 8 at tick 136 C01 additionally
took 4.500857 ms through return versus 4.494057 ms internally.

**No speed result.** Tick 34 paired C01−A caller differences have
median −0.262 ms, 5/8 negative; that is not the difference of the
two individual medians. Solver paired median +0.075 ms, only 3/8
negative. Crowded window paired differences in mean caller cost
are −0.966 ms median (6/8 negative) but span −3.288…+3.737 ms;
the 360-tick mean is higher, not lower. Worst calls occurred at
tick 59 in **different** runs: A pair 2 (26.795 ms narrow, 10.885
ms solver), C01 pair 5 (44.298 ms narrow, 11.449 ms solver).
The same tick's median caller is 12.737 and 12.124 ms. Keep both
spikes. The source of the variation is not isolated.

| Work per trajectory or peak over 8 | A | C01 |
|---|---:|---:|
| Collapse tick 34: pair calls / field queries / contact rows | 733 / 612,764 / 2,804 | 733 / 612,718 / 2,804 |
| Entire run: pair calls / field queries / contact rows | 63,861 / 56,030,176 / 231,400 | 64,922 / 57,015,853 / 240,999 |
| Tracked engine peak, bytes | 60,085,196 | 60,906,300 |
| Peak process RSS, bytes | 62,955,520 | 63,348,736 |
| All eight processes incl. reset, child CPU seconds | 158.099 | 157.692 |

The active tail differs: A sleeps at 140 and C01 at 148. Stage
timings confound amount of work and response. Engine bytes include
tracked persistent and staged capacities, **not** all temporary
allocations or the entire process. RSS was added by rereading the
same native JSON; every previous summary field compared exactly.
This measures only C01 alone against its opt-out. No A2 integration,
game, dedicated machine, or target-hardware claims.

[Raw paired CSVs](../../reports/prp04/coverage/c01/clock/) ·
[Per-run, file digests and order](../../reports/prp04/coverage/c01/clock/clocks.json) ·
[All clocks and workload](../../reports/prp04/coverage/c01/clock/summary.json).
Run `python3 reports/gate1-columns/prp04_table.py` here for a
stdlib-only check of all eight committed CSVs, quantiles, counts and
paired contrasts. Full native reproduction on the frozen C01 tree:
after the earlier qualification scripts, copy the latest
[prp04_controls.py](../../reports/gate1-columns/prp04_controls.py)
and the other post-freeze diagnostics together as above. Run
[prp04_qualify_next.sh](../../reports/gate1-columns/prp04_qualify_next.sh)
with the original results directory and `controls` then `clocks`;
use a quiet window for the latter. Suffix either with `-read`
to re-read without launching any world. The local live run started
16:06:35 UTC on 2026-12-12 and the native audit finished at 16:09:36.
All 136 no-sleep process checks and 16 timed receipts were verified
before the first new c run at 16:09:40 UTC.

## C10 · reserved c layouts, both arms

Unsealed **16:09:40 UTC** after the original and h panels,
no-sleep controls, wake, hit/miss and raw clock checks. All 64
fresh native processes complete and rechecked at 16:15:37 UTC.
The c seeds were [reserved before any implementation](https://github.com/RobVanProd/Voxics/tree/bbd9a4b564411a27ddbd9866becf00058cd26f53).
No new live proposal, no tuning from these outcomes. Below, peak
depth is the independent occupied-voxel overlap at **tick ends**,
not a substep maximum. All arrows are A → C01.

| Case | Seed | Peak, mm | First all-asleep tick | Asleep at 300 / 360, C01 | Physical outcome |
|---|---:|---:|---|---|---|
| c0 | 1856838004 | 24.005 → 21.975 | 265 → 231 | 216 / 216 | both pass |
| c1 | 829102950 | 24.521 → 24.521 | 203 → 203 | 216 / 216 | both pass |
| c2 | 1597953943 | 21.069 → 21.069 | 191 → 191 | 216 / 216 | both pass |
| c3 | 2292125899 | 22.313 → 22.313 | 203 → 203 | 216 / 216 | both pass |
| c4 | 1960096618 | 21.338 → 20.613 | 156 → 156 | 216 / 216 | both pass |
| c5 | 2115537753 | 25.660 → 25.660 | 291 → 291 | 216 / 216 | both fail depth |
| c6 | 1304131911 | 25.801 → 25.627 | 165 → none through 360 | **204 / 205** | both fail depth; **new sleep failure** |
| c7 | 3527487966 | 23.704 → 23.704 | 141 → 187 | 216 / 216 | both pass |

**Both 6/8.** No pass became a failure in this set, but that aggregate
hides the new sleep regression. c6 still reaches **6.266 m/s** at
336 and **8.830 rad/s** at 338 under C01. A has zero late motion
after sleep. Both arms exceed 25 mm at tick 34 in c5 (112/148)
and c6 (110/146). Their peak captures and floors were independently
reconstructed. All floor, solver-depth, motion-guard and interaction
checks pass on all eight in both arms. Neither arm has a timing pass.

On every new layout, the first different state after the administrative
hash tag coincides with a reported front request. All earlier retained
common physical fields match. The first c6 request is 47/83 at 28.2,
**not** the later peak pair. Across the eight forward C01 histories at
one worker count there are **21 pressure requests**, **74 secondary
searches** (755,085 tested segment pairs), and **no sharp fallback row**.
The h6 sharp-row rescue has not independently recurred. This separates
which mechanism can explain divergent histories; it does not identify
a single early impulse as the cause of c6's later motion.

Native 1/2/4/8-worker physical records and 361-state lists (including
setup) agree exactly within each configuration. All 23,040 forward
ticks repeated exactly after reset. 714.378 and 727.164 child CPU
seconds for A and C01 respectively. These shared correctness runs do
not supersede the isolated clocks. Combined with **known** layouts,
geometry is 20/25 → 23/25, sleep 23/25 → 21/25, complete physical
19/25 → **20/25**, strict timing 0/25 either arm. That combined score
is **not** a blind estimate. **Do not qualify C01.** No threshold,
quiet clock or default changed. The two layouts with sleep regressions
are i5 and c6. The latter also fails the depth requirement in both arms.
Additional no-sleep controls on c are separate, not a regrade.

[A, all workers](../../reports/prp04/coverage/c01/rub-fresh.json) ·
[C01, all workers](../../reports/prp04/coverage/c01/cov-fresh.json) ·
[Events and first changes](../../reports/prp04/coverage/c01/effect-fresh.json).
Run `prp04_qualify_next.sh` with the original output directory and
`fresh`, after the known controls; `fresh-read` rechecks existing inputs.

## C11 · can a different last-step response arrest either tip?

**No, at the recorded incoming states under the tested contact model.**
C7 checked static support. This is a different question: could even a
short impulse on the voxel corners make the tip slow enough to begin
or continue its quiet period? Use only the original h6, h7 and i5
captures, no new live proposal. Inspect all four substeps in each
tick 277–300 (96 per body), including every final substep. The
independent geometry, velocity, and momentum tapes reproduced their
native trajectories. As in C7, only h6 and h7 have identical ordinary
and no-sleep tip poses throughout this interval.

| Body | Occupied corners no higher than 1.5 mm | Minimum unavoidable K, J | Largest K compatible with quiet speeds, J | Quiet speed pair excluded |
|---|---|---:|---:|---:|
| h6 · 211 | 1 in 87 samples, 2 in 5, 3 in 4 | 12.58456 | 0.32717 | **96/96** |
| h7 · 216 | 1 in 92 samples, 2 in 3, 4 in 1 | 50.54332 | 0.33688 | **96/96** |
| i5 · 213, no-sleep control | 29 in all samples | 0 | 0.32430 | 0/96 |

**Construction.** Give every occupied cell corner at or below
1.5 mm arbitrary vector impulses, including unlimited signed forces,
even if the contact detector would not activate them. This is an
offline sensitivity band equal to the stored penetration slop, **not**
a claim that discovery is limited to this band. The geometry here is
an infinite plane, gravity already applied, rigid body with no other
simultaneous support. C7 independently excluded dynamic neighbors.
Of the two momenta, linear may change freely; angular about a sole
point cannot change. If several points are on a line, its axial
component cannot change. If three are noncollinear, the relaxed lower
bound is simply zero. Collinearity is tested on the integer lattice.

For twist `x=(v,ω)` and mass matrix `M=diag(mI,Iworld)`, any twist
column `Z=(r×a,a)` about the pivot at lever arm r is orthogonal to
all point impulses there. Use three independent axes a for one
point, the line direction for a collinear set. Then `L=Zᵀ M x` is
preserved and minimum post-solve kinetic energy is
`½ Lᵀ (Zᵀ M Z)⁻¹ L`. With no points it is just initial K. Check again
by least squares over **all** possible impulses in mass-weighted
coordinates. Across those 192 h6/h7 samples the largest disagreement
in the 1.5 mm bound was under 1.1e−12 J. Both inertia and the incoming
angular momentum are checked against all occupied cell centers plus
cube self-inertia.

Quiet requires both speeds below 0.05 (m/s, rad/s). Integration
preserves angular momentum and position correction does not modify
velocity. For extreme eigenvalues a,b of inertia (0 < a ≤ b), a
hypothetical quiet result after integration could have at most
`½ (m + b²/a) × 0.05²` kinetic energy before it. This deliberately
generous ceiling ignores all other quiet predicates. Comparison is
per recorded start separately. No energy bound was added across
different substeps.

**Sensitivity.** With a 5 mm band the exclusion still holds on 92/96
and 96/96 respectively; with 25 mm, 57/96 and 80/96. Unexcluded means
inconclusive, not a feasible response. The archived diagnostic also
checks actual loaded rows and a separate target-based implication.
A hypothetical quiet endpoint requires a pre-integration angular
speed no greater than `(b/a) × 0.05`. A speculative row with positive
normal impulse closing at its zero-restitution target, up to a residual
ε in m/s, then requires start height no greater than
`Δt (0.05 + |r_xz| (b/a) 0.05 + ε)`. Results at ε = 0, 0.02 or 0.1
exclude both tips at all 96 starts each. For ε = 0.02 even the
largest such gap is under 0.377 mm. Measured maximum absolute errors
on loaded rows in this window were 0.011594 and 0.007667 m/s. No live
contact margin, tolerance, time limit or sleep rule changed.

**Independent reproduction:** run
`python3 -S reports/gate1-columns/prp04_pivot_check.py` on this branch.
It needs only the standard library and
[the compact inputs](../../reports/prp04/coverage/c01/reach.json)
([h6](../../reports/prp04/coverage/c01/pivot-h6.json) ·
[h7](../../reports/prp04/coverage/c01/pivot-h7.json) ·
[i5](../../reports/prp04/coverage/c01/pivot-i5.json)).
It rebuilds world corners and inertia, projects a single conserved
component and uses Gershgorin bounds rather than the optimized
projection, eigensolver or least-squares routine. The weaker numerical
bounds (12.44975 and 50.54332 J versus 0.32750 and 0.33727 J) give
the same counts. To reconstruct the packets from scratch, run
[prp04_velocity_reach.py](../../reports/gate1-columns/prp04_velocity_reach.py)
on the C7 output folder from the external diagnostics directory with
`PYTHONPATH=reports/gate1-columns`, redirecting stdout to `reach.json`.

This excludes a **single-step** late correction under these
assumptions. It does not rule out an earlier trajectory change,
a sequence of responses, compliant contact, or torque-bearing
material. Floor reactions at arbitrary material points, as opposed
to the engine's corners, were **not** tested in the momentum bound.
The diagnostic does not propose adding any of those effects.

## C12 · no-sleep cross-check on c and final coverage decision

**Hold C01 as a rejected opt-in, not a replacement for Physics A.**
No other proposal was frozen on this track. The single proposal
passed all 17 known depth tests but did not preserve every sleep
control or improve the fresh pass count. Slots two and three remain
unspent by coverage; no PRP-03 slot was consumed.

| Group | Geometry A → C01 | Ordinary sleep A → C01 | Complete physical A → C01 | No-sleep diagnostic A → C01 |
|---|---:|---:|---:|---:|
| Mandatory + i | 9 → 9 | 9 → 8 | 9 → 8 | 9 → 9 |
| h | 5 → 8 | 6 → 6 | 4 → 6 | 4 → 6 |
| Reserved c | 6 → 6 | 8 → 7 | 6 → 6 | 6 → 6 |
| Combined, not blind | 20 → 23 | 23 → 21 | 19 → 20 | 19 → 21 |

No-sleep means **all 216 active, 360 ticks**. The last column requires
all geometry, guard and interaction checks plus both speed maxima
below 0.05 at 301–360, **not sleep**. It can never qualify a build.
c5 reaches 0.02840 m/s and 0.02298 rad/s at most on both no-sleep
arms, but still misses depth. c6 in A peaks at 0.00133 m/s and
0.00068 rad/s with sleep disabled. On the same seed C01 reaches
**1.088 m/s and 3.356 rad/s** with sleep disabled, **6.266 m/s and
8.830 rad/s** ordinarily. These are separate trajectories. C01's
first sleeping body appears at tick 70, contact counts are different
at 71, and printed maximum linear speeds first differ at 97. The
motion failure survives disabling sleep, but that does not prove how
or why the ordinary trajectory changed. We did not use c to select
or adjust a rule.

**Scope.** 25 layouts × 2 modes × 2 sleep settings × 4 worker counts
= **400 distinct primary processes**, each with 360 forward and 360
reset ticks. That is 144,000 forward ticks plus 144,000 replayed,
not 400 independent layouts. No timing passes. No duplicate counting
of the first 17 trials. The dedicated 16 timing processes, passive
captures and constructor checks are outside those totals.

[Fresh A without sleep](../../reports/prp04/coverage/c01/rub-awake-fresh.json) ·
[C01](../../reports/prp04/coverage/c01/cov-awake-fresh.json) ·
[Paired changes](../../reports/prp04/coverage/c01/effect-awake-fresh.json) ·
[All four-worker tails with both settings](../../reports/prp04/coverage/c01/motion.json) ·
[Combined score packet](../../reports/prp04/coverage/c01/matrix.json).
Run `python3 -S reports/gate1-columns/prp04_matrix_packet.py` from
the repo root. It checks case seeds, modes, worker roster, 400 unique
manifest digests, corner/peak links, motion records, scores, event
cross-references and seven intentionally corrupted copies. This is
a **summary** check; the native witness reader and all-tick comparisons
remain required. For fresh no-sleep data after the ordinary fresh
panel, run `prp04_qualify_next.sh` as above with `challenge`; suffix
`-read` for independent rechecking. Those controls do not consume
another live proposal. The final 64 paired challenge controls cost
1,974.346 (A) and 1,995.008 (C01) child CPU seconds. Across the 400
processes the total was 16,496.039 child CPU seconds, including reset
and collection. This is not elapsed wall time. Receipt audit finished
2026-12-12 16:26 UTC.

**What would justify a new qualification?** The C6 finite-turn
screen does not by itself warrant one. In i5 its bound restores five
implicated bodies but still changes **25 other bodies** on tick 34.
Changing how late floor contacts are solved cannot directly stop
either recorded tip under the C11 assumptions. A stronger next
discriminator is a **pre-impact component test on known layouts**:
can a local prediction made *before* the first request isolate the
subset that helps h2/h3/h6 without perturbing otherwise stable,
linked components? Compare predicted risk against an independent
occupied-corner check on fresh disposable states; include initial
toppling versus continued support rather than scoring depth alone.
Do not fit on c0–7 or retroactively treat them as blind. The eight
additional seeds recorded in C6 remain unopened. No recommendation
to combine branches, change the timer or advance Gate 2.

## C13 preregistration: can an ordinary impulse preview isolate the dangerous front?

2026-12-12 16:31 UTC. One bounded, detached screen, not another live
proposal. The 57 C5 starts are fixed by SHA-256
`f9fbb708678c00690e0a325ba7e5dc118cee9fc8fbf672ea40017f2744db17c3`.
Use the 26 with an existing C01 intervention in disposable one-tick
projections and account for all 31 nulls by subset induction. Only
the already known original, i and h sets are eligible. Do not
inspect either new seed family or optimize against an outcome.

**Hypothesis.** A velocity preview on current contacts, before
requesting a pressure seed, can tell an already safe loaded island
from one about to penetrate. In a copy of each requesting substep,
preserve A's previous impulse history and normal admissions, but
omit the proposed pressure requests. Apply ordinary A's velocity
solve with gravity exactly once. Group hydrated rows by connected
dynamic bodies (static supports never connect components). Extrapolate
the preview's current twists at h, 2h, 3h and 4h, one physical tick,
using finite orientation updates and the current contact planes.
Score the largest *predicted* penetration across current dynamic
rows and available unreduced fast-pair witnesses on that component.
Grant the original requests only when this exceeds 25 mm; keep
the separate empty-manifold sharp feature unchanged. This is a
heuristic, not a conservative bound. No oracle, names, clock phase,
future discoveries, future solves or outcomes in the decision.
Restore ordinary input velocities and solve the selected shadow
from there. Compare against both A and C01, plus an unconditional
preview-and-restore control that must match C01.

Use the independent occupied-voxel oracle to score the end of each
one-tick projection; record transient overlap too. Check whether
any initially covered center of mass loses the support of its
upward loaded contact footprint under the finite-turn preview, or
remains covered, in each requesting component. This diagnostic is
not an extra selector, a static equilibrium proof or a claim about
later settling. Require all h2/h3/h6 fresh failures rescued, no
new failing snapshot under the original checks, no changed bodies
on otherwise passing known starts (especially i5), identical replay of
the two previous reference arms and intact motion/impulse checks.
Keep h6 tick 37's already failed input visible. Classify any miss
or unrelated change as a failed discriminator. No tuning, second
screen or live freeze on a failed result.

## C13 result: the preview cannot distinguish the safe controls

2026-12-12 16:36 UTC. **Rejected.** The [frozen screen](https://github.com/RobVanProd/Voxics/commit/1abe787ed644e97c7564f171e9a680fc3a5a1fc2)
recovered all four fresh failing starts, but changed **155 body
states across 21 of the 52 already passing starts**. These are
body/start observations, not unique bodies. No new live freeze or
proposal, no new seed sets examined, no acceptance change.

| A start | A end (mm) | Selected shadow end (mm) | Cause |
|---|---:|---:|---|
| h2:34 | 25.681 | 17.327 | rolling pressure front |
| h3:34 | 25.326 | 20.398 | rolling pressure fronts |
| h6:34 | 28.211 | 17.649 | includes cold triangle 129/165 |
| h6:36 | 26.754 | 10.858 | C01 empty-pair sharp fallback, not a preview win |
| i5:34 | 24.989 | 24.989 | 25 other bodies changed |
| h6:37 | 76.423 | 76.423 | starts at 26.754 mm, no intervention |

Numbers are **whole-start** independent occupied-voxel maxima at
the corrected end of one tick, not 360-tick trajectories. Each
starts anew from A. In particular, the i5 transient is still
25.031 mm and the unchanged maximum (137/173) masks the changes
elsewhere. C01 itself moved 30 bodies there. This predictor
suppressed 125/161, not the historically relevant 140/176 group.

**Why threshold tuning cannot repair this score.** Of 41 component
requests, 38 were flagged. Three of those had an internal A end
overlap above 25 mm and 35 did not. The three declined components
were below 25 mm. None first flagged at h; 11, 20 and 7 first
flagged at 2h, 3h and 4h. These are comparisons to the declared
end-of-tick objective, not assertions about every later impact.
The flagged i5 140/176 component scored **78.398 mm** yet measured
only **11.547 mm** internally in A. Conversely, the genuinely failing
h6 129/165 component scored **27.045 mm** and measured **28.211 mm**.
No scalar lower cutoff on this score can retain that h6 warning
while suppressing this i5 one. One-tick extrapolation freezes
twists and witnesses and cannot account for later pressure
redistribution. This is not an exclusion of other predictive models.

**Support diagnostic.** Of 200 body/component observations, 33
had a projected COM inside an upward loaded nondegenerate support
triangle throughout the preview and 167 never did. None crossed
from covered to uncovered. Thin, sparse, dynamic and airborne
patches can all lack such a triangle; absence does not establish a
topple. This test offers no evidence of a transition that could
justify overriding the failed motion controls. C7/C11's late
motion remains a separate result.

**Boundary and checks.** Only A advanced live through the entry
tick. The four arms start from the same saved state. Their copies
are discarded after four substeps. The extra velocity pass used
copied rows and restored every input twist; a fourth arm previewed
and then granted everything. It matched C01 on all 104 substep
digests of corrected poses, velocities and current impulses; all
26 A and C01 endpoint records matched C5, all native prefix hashes
matched, and the motion, position and friction guards passed. The
31 nonintervening C5 cases have identical A and C01 outcomes and
never reach a request or sharp proposal; a subset-only filter
cannot make the first change in them. They were checked from C5,
not rerun. The 26 child runs used 213.615 CPU seconds including
native prefixes, charts of projected contacts and oracle work;
**not a performance benchmark**.

[Results including transient maxima and per-component evidence](../../reports/prp04/coverage/c13-report.json)
· [aggregate checks](../../reports/prp04/coverage/c13-check.json)
· [build fingerprints](../../reports/prp04/coverage/c13-compile.json)
· [process log](../../reports/prp04/coverage/c13-run.log).
Run `python3 reports/gate1-columns/prp04_component_check.py`
here for the offline audit. For fresh shadows, run the
[driver](../../reports/gate1-columns/prp04_component.sh) via its
absolute path with Bash from the clean
[C5 checkout](https://github.com/RobVanProd/Voxics/tree/a040a941b35c2d33d402d5860b2d30ed55281f2c)
using C5's fixed build and the C5 data folder as its argument
(as in C6; supply the pinned `c5-compare.json` next to `baseline/`).
Use an empty `component/` subdirectory. Compile and
report fingerprints include machine/build details; the guards
check physical values independently of process times.

The single authorized discriminator is exhausted. C01 stays
rejected. No further variant or promotion is justified by C13.
