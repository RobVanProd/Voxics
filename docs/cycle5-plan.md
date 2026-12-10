# Gate 1 Cycle 5 — contact coherence

## Authorization and unchanged controls

The user authorized at most three physical fixes after reviewing the published
Cycle 4 checkpoint `d1c8d621c9b26a533be0555c1477178060b741dc`. Its measured engine
is `b7853470860729a88fc20f7ca617a00122eb5614`. Work stays on
`research/gate1-baseline`; completed work and evidence may be published.

Keep the infinite analytical floor, original irregular 216-body geometry and
initial poses, gravity, friction, restitution, mass/inertia and sleep criteria.
Keep the fixed 1/60 s outer step, FOUR substeps, four velocity sweeps and two
position sweeps per substep, 1.5 mm slop, 0.25 position relaxation, both 5 mm
position-correction caps, 5 mm base contact margin at 100 mm voxels and the
two-voxel motion guard. At most one discovery per substep; no geometry query,
candidate refresh or manifold reselection inside the solver or final reporting.

This cycle concerns normal admissibility and contact persistence. General
narrowphase speed work, multithreading, substep reductions and Gates 2/3 are out
of scope. Timing remains measured evidence, even if correctness improves.

## Research before a physical candidate

Three independent audits cover source/target normal compatibility, cache
identity and matching, and the immutable reproduction/test contract. Read their
notes under `docs/research/cycle5-*` before freezing a candidate.

Two claims require care:

1. A penetrating point is not automatically a valid contact normal. The current
   nearest target-SDF exit can point through a source feature's inward side.
   The reducer then correctly preserves the deepest row of that invalid normal
   bucket. Admission must distinguish admissible feature pairs before reduction.
2. Zero optimized-witness ID retention in an outer-tick observer does not mean
   zero warm starting. The final six-cube baseline actually hydrates
   30,341 / 50,655 generated solver rows (59.8973%). Its optimized witnesses have
   zero exact observed reuse out of 2,842 observations. These are different
   denominators and different sampling intervals.

The source-cone static audit already exposes a necessary negative control:
blindly applying the existing five-degree cone filter to all penetrating rows
removes every contact in the archived tick-329 pose. A candidate must preserve
that edge-contact coverage and physical target-boundary anchors. A flat stack
alone cannot validate the new admission policy. The raw SDF, projected exit,
source features and any alternative projection must be diagnosed explicitly;
no occupancy-only response normal or bounding-box response is allowed.

## Qualification order and metrics

### 1. Static geometry and cache checks

Preserve immutable occupancy and poses for tick 329, the tick-131 coupled-case
static pose, and the captured flat stack at tick 120. Verify independent SAT,
target-boundary anchors, sufficient support footprint, finite unit normals and
the eight-contact cap. An obsolete test saying all penetrating normals bypass
the source check may be replaced only with an explicit explanation and stronger
independent coverage assertions. Do not rewrite archived reports or old failure
reproducers to disguise changed behavior.

Cache matches need matching pair, revisions and kind, compatible normals,
bounded movement of BOTH local anchors, and deterministic one-to-one use of an
old row. Stable patch names alone are insufficient if a witness moves to another
end of the patch. An absent/empty active pair must not reuse a stale earlier
substep row. Do not apply an impulse twice or retain position corrections as
warm-start impulses. Any new persistent state participates in capture/reset and
the canonical state hash.

### 2. Six-cube dynamic prerequisite

Use the same falling regular column as the archived reproduction: six solid
5 x 5 x 5 voxel cubes, voxel edge 0.1 m, identity rotations, zero initial
velocities, grid origins `(0, 0.55 + 0.75 * level, 0)` for levels 0 through 5.
Their COM heights are `0.80 + 0.75 * level` m, so initial cube-to-cube air gaps
are 0.25 m. The floor is y=0; friction is 0.7 and restitution is zero.
Do not turn this falling-column fixture into an initially touching stack.

Run 360 ticks. Observe exact occupied-corner floor intrusion and the independent
occupied-voxel SAT oracle after every tick, outside physics timing. Require:

| Small-case check | Contract |
|---|---|
| Completion and finite state | 360/360 ticks, no guard exception or NaN |
| Maximum independent SAT overlap | Strictly below 0.015 m |
| Maximum floor intrusion | Below the unchanged 0.025 m floor limit |
| Settling target | All six asleep before 2.5 s, first qualifying tick <=149 |
| Persistent sleep | Remains 6/6 asleep through tick 360 |
| Internal cache match rate | Sum of actual warm matches / sum of ALL generated solver rows >0.90 |
| Reset/replay | Exact initial reset and all 360 full-state hash matches |
| Architecture | Four discoveries/tick; zero in-solver/final geometry refreshes; correction caps hold |

All new/cold, far-speculative and zero-impulse rows remain in the primary hit-rate
denominator. A no-row sleeping tick contributes neither a hit nor a denominator.
Report exact-feature versus guarded geometric matches, dynamic versus floor
rows, optimized witnesses and reused positive impulses separately when supported
by actual internal telemetry. Time-window/support-only diagnostics do not replace
the declared all-row criterion. A missing counter is reported as unavailable.

Report physical positions and velocities sufficiently to distinguish a standing
column from one that merely topples and later sleeps. Do not call a failed
column target a pass because a weaker original Gate 1 tolerance passes.

### 3. Component suite, then full gate

Compile with the existing release flags and run all 18 existing component
executables plus new contact/cache tests. Only after the small-case prerequisite
and component suite pass run `python3 scripts/run_gate.py --label cycle5-attemptN-gate1`.
The gate remains 216 unchanged irregular bodies and 360 ticks, including the
5 s and 6 s sleep population and all 360 replay checks.

Report maximum independent SAT overlap and floor intrusion, sleeping at 5 s and
6 s, actual aggregate warm matches/all generated rows with the same denominator,
median/P99/maximum physics time, narrowphase fraction, peak contact count and
memory. The original 25 mm full-pile penetration checks, all bodies asleep by
5 s, and <4.5 ms physics budget are unchanged. Passing a correctness prerequisite
does not qualify Gate 1 if the full timing or settling gate still fails.

## Attempt accounting and delivery

Read-only diagnosis and the observational baseline harness are not new physical
candidates. Freeze each complete physical candidate in Git before its first
measured execution. A later physics change consumes the next attempt, even if
the previous candidate only ran the small case or failed a component check.
Record assumptions, source changes, exact commit and actual results in the
debugging ledger. Test/build transcription corrections must be identified and
must not conceal physical changes.

After three failed candidates, stop engine changes, preserve the smallest exact
reproduction and measured source/binary provenance, publish the checkpoint, and
ask for direction. No automatic Cycle 6 or Gate 2 work follows this authorization.
