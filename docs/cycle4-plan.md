# Gate 1 Cycle 4 — bounded solver and fixture redirect

## Authorization and scope

The user authorizes at most three physical fix attempts. They explicitly reject
the proposed mid-solver full-pool reselection. Gate 1 remains failed at the
starting checkpoint `11e3787`, with measured engine `9fd6f79`. Gates 2 and 3
remain blocked. Keep all work local/private; no GitHub push is authorized.

Research precedes implementation. Independent subagents audit solver math and
primary sources, profile a frozen copy of the old implementation, and audit
the fixture/collision representation. Do not treat a hypothesized role for
slop or correction strength as proven solely by the user's explanation.

## Hard architectural contract

- At most one narrowphase discovery per substep. No SDF or analytical-geometry
  queries, candidate-pool refresh, manifold regeneration or reselection inside
  position solving or final reporting.
- Store local anchors and a defined frozen contact normal at discovery; update
  scalar constraint separation through body transforms only. Document this as
  a local contact approximation, not fresh geometric penetration.
- Keep the independent voxel SAT and floor observers outside the physics
  timer. They must never feed a response back into the engine.
- Retain eight active contacts per pair, protected penetrating bucket minima,
  the quantized local SDF for dynamic voxel bodies, full inertia, explicit
  unsupported-query errors, deterministic ordering, warm start and island sleep.
- No hidden velocity damping, body deletion, forced sleeping, dynamic AABB
  response, changed 25 mm acceptance tolerance or disabled motion guard.

## Requested physical direction

Introduce an explicitly represented infinite analytical floor (or a contained
arena if research establishes that is simpler and exact). Version this fixture
as distinct from the historical finite slab. Its observed floor intrusion must
cover the whole collision surface; an escape flag tied to the old finite pad
must not be silently treated as an invariant of the new infinite fixture.
Voxel-floor edits and ordinary finite geometry retain their existing semantics.

Use 1–2 mm positional slop. The existing solver already applies separate
position correction without adding physical velocity; its correction strength
is one and has no per-row cap. Lowering slop alone increases correction at the
same pose. The first candidate must combine the smaller slop with a declared
relaxation/correction bound and lighter substeps, guided by the math audit.

Remove the five stored-candidate refresh sweeps and all selected-row geometry
requeries. Retain a small declared speculative margin and explicit movement
budgets. Profile the actual narrowphase costs, distinguishing exclusive sample
time, inclusive caller time, setup, oracle, replay and profiler overhead.

## Candidate accounting and verification

Attempt 1 will implement the coherent requested redirect after the three
research audits: fixture, bounded solver and one-discovery architecture.
Freeze and record its exact constants and source before measured execution.
Any subsequent physical revision after that run consumes attempt 2 or 3;
there is no unrecorded parameter search or extra candidate beyond the limit.

Compile and run the complete automated suite after each significant assembled
candidate. Update tests only where the user-authorized architecture/configuration
changes their former contract; retain independent physical assertions and report
real regressions. Test the floor outside the old pad, active CCD guard, exact
snapshot/replay, capped corrections, and zero geometry work during solving.
Use captured small cases to audit the solver before the full pile.

Run the new 216-body, 360-tick acceptance fixture and report completed ticks,
independent maximum SAT overlap, global floor intrusion, sleeping at tick 300,
persistent sleep through tick 360, median/P99/maximum physics time, narrowphase
share, contact/query counts and memory. Keep the original seed, dynamic voxel
maps, initial chunk poses, materials and physical acceptance limits unchanged.
Record actual timings and fixture/configuration provenance. A guard rejection
or geometric failure remains an explicit failed gate.

After three failed physical candidates, stop engine changes. Preserve the exact
failure, smallest verified reproduction, profiling evidence and proposed options.

## Attempt 1 frozen implementation

The first candidate uses the explicit static infinite plane at y=0, identified
as `infinite-plane-v2`. The old finite geometry remains selectable. The 216
dynamic voxel maps, seed 1448040521, starting poses, friction .7, restitution0,
60Hz outer tick, 25mm independent overlap/floor limits and two-voxel motion guard
are unchanged. Solver changes are deliberate and recorded, not represented as
an identical fixture/configuration comparison to Cycle3.

Configuration: four substeps; four velocity and two position sweeps per
substep; 1.5mm absolute slop; .25 position relaxation; 5mm maximum scalar
separation correction and 5mm maximum per-body surface-motion bound per row;
5mm base speculative margin for the fixture's100mm voxels. The latter is still
expanded by bounded predicted motion during discovery. The same contact
multiplier is scaled for both bodies to meet the surface cap, preserving its
mass/inertia response. Caps do not exempt accumulated motion from the guard.

The old raw witness pool and all position/final geometry requery code are
removed. A substep freezes up to eight local-anchor contacts and their world
normals. Their scalar gap is updated through poses with an offset preserving
the original discovered separation. This is a local constraint model; the final
metric is explicitly labeled an anchor residual. There are four discoveries
and zero candidate/SDF/plane refreshes per tick.

Position correction does not modify stored physical velocities. Sleep retains
the prior velocity thresholds and .4s island hysteresis, and also requires low
accumulated position-correction motion per outer tick using those same speed
thresholds, plus small discovered and anchor residuals. This prevents a moving
pseudo-position solve from being hidden by quiet physical velocities.

A discovered initial penetration deeper than the existing supported substep
motion distance raises `CONTACT_PENETRATION_DOMAIN_EXCEEDED`. Bounded correction
must not silently turn formerly unsupported deep embedding into a reported
stable scene. This is an explicit operating-domain assertion, not a claim that
the motion limit proves geometric coverage. The excessive-speed and cumulative
actual-motion guards remain active.

All chosen values are hypotheses. Do not alter physics after the first measured
execution without charging the next authorized attempt. Tests that encoded old
literal pass counts/slop are updated to the user-authorized contract; independent
SAT, floor penetration, reset, momentum and stability checks remain intact.

## Attempt 2: preserve geometry while caching boundary certificates

Attempt 1 completes the full fixture with exact replay but fails overlap,
sleeping and timing. Its immutable evidence is recorded in the attempt ledger.
Attempt 2 addresses the measured dominant projection work. It precomputes the
same quantized-field zero-tile certificates once per immutable shape, including
unavailable-sign failure tiles, and visits eligible entries in the original
axis/plane/row order. The closest-point arithmetic, tie comparison, first-exit
seed, final exit and anchor verification remain unchanged. Edits rebuild the
cache; snapshots share immutable shapes; memory accounting includes the cache.

This candidate changes no solver setting or physical acceptance limit. It
conservatively consumes the second attempt. Query equivalence tests and exact
360-tick state-hash comparisons against Attempt 1 must establish that this is a
cost change. Physical qualification remains a separate, still-failing question.
The benchmark also exports the sampled peak SAT pair and floor body, outside
physics timing, with their exact occupancy and poses. Those exports reproduce
static geometry, not the full surrounding warm dynamic island.
