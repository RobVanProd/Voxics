# Gate 1 collision research and implemented contract

Research preceded implementation. The implementation is a voxel boundary / local
signed-distance-field narrowphase with bounded manifold reduction. It is not a
general proof of collision completeness or continuous collision detection (CCD).

## Primary sources reviewed

1. Macklin, Erleben, Müller, Chentanez, Jeschke and Corse, **Local Optimization for
   Robust Signed Distance Field Collision** (2020).
   [Author paper](https://mmacklin.com/sdfcontact.pdf) and
   [University of Copenhagen research summary](https://di.ku.dk/english/research/groups/simulation/research-results/local-optimization-for-robust-signed-distance-field-collision/).
   The university page was read; search also retrieved the author PDF, whose
   direct tool open failed. The authors address contact between continuous
   surface elements and an SDF, including edge contacts. This supports treating
   finite point sampling as an approximation rather than a completeness proof.
2. Xu and Barbič, **Continuous Collision Detection Between Points and Signed
   Distance Fields** (2014).
   [Author-hosted paper](https://viterbi-web.usc.edu/~jbarbic/ccd/XuBarbicVRIPHYS2014.pdf).
   The paper traverses distance-grid cells along point trajectories and uses
   both objects as point shells and distance fields. It explicitly approximates
   relative rotational trajectories with line segments. Its one-crossing-per-
   cell assumption is a limitation, not a universal CCD guarantee.
3. Erin Catto, **Solver2D** (2024).
   [Author article](https://box2d.org/posts/2024/02/solver2d/).
   Accumulated impulse clamping, stable local contact anchors, and separation
   updates within substeps are relevant to the solver integration. Substeps
   alone do not establish continuous collision coverage.
4. Jolt Physics, **Architecture** and **PruneContactPoints**.
   [Architecture](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md),
   [official API reference](https://jrouwe.github.io/JoltPhysicsDocs/5.4.0/_manifold_between_two_faces_8h.html).
   These describe merging compatible-normal manifolds and pruning a contact
   patch to four points. Four points for a patch does not imply that eight
   points preserve all constraints of an arbitrary nonconvex body pair.
5. OpenVDB, **Overview**.
   [Official documentation](https://www.openvdb.org/documentation/doxygen/overview.html).
   Its narrow-band representation distinguishes active distances from saturated
   signed interior/exterior regions. This project uses its own dependency-free
   field storage; it does not include OpenVDB.

## Corrections to the draft specifications

The following are implementation decisions and mathematical deductions, not
quoted guarantees from those sources.

- A surface voxel's **center** is not its boundary. Center-only tests can miss
  contact until the voxel is already half immersed. This implementation samples
  exposed face centers and deduplicated face corners at their physical locations.
- Distances are computed to exposed faces of the complete voxel union. Taking
  the minimum signed distance of the component cubes creates false internal
  surfaces where cubes meet. Occupancy supplies signs but never contact normals.
- An `int8_t` with a quarter-voxel increment could represent a wider interval.
  This implementation explicitly clamps integer values to `[-64,64]`, giving
  the draft's specified `[-16h,+16h]` range with resolution `h/4`.
- Quantization error at an unsaturated grid sample is at most `h/8`.
  Interpolation has additional geometric error. Sharp corners and medial-axis
  minima are not reconstructed exactly. For example, a 0.4 m thick slab sampled
  every 0.1 m has interpolated distance -0.15 m at its central plane, whose true
  boundary distance is -0.20 m. The test records that difference explicitly.
- A 512-byte core alone cannot supply a seamless trilinear central-difference
  stencil. This implementation stores a two-sample halo: each active field
  brick costs `12^3 = 1728` bytes. Neighboring halo values derive from the same
  global geometry and sample coordinates. Actual memory accounting includes
  the halos, tables, copied occupancy, and surface samples.
- A surface field also needs data in nearby air. Core field bricks within six
  voxels of exposed voxels are allocated, including exterior bricks. Contact
  margins greater than six times the smaller body voxel size are rejected.

## Implemented pipeline

### Construction and voxel edits

`CollisionShape::rebuild` enumerates the six-neighbor exposed voxel faces. A
deterministic temporary BVH accelerates exact nearest-rectangle distance queries
at field lattice samples. Signed quantized values are baked into sparse field
bricks. The temporary face tree is then discarded. Runtime contact queries never
scan faces and never produce response from a bounding box.

Surface samples are grouped by local brick region for spatial culling. The shape
stores the source map revision. Geometry edits currently rebuild the full
collision representation of the edited body; incremental dirty-band SDF baking
is not implemented. This is a visible scaling limitation, not an O(k) SDF claim.

### Queries and normals

Distances use trilinear interpolation. Normals use trilinearly interpolated
central differences of the scalar field, normalized only when their magnitude
is nonzero. A `SdfStatus` reports valid, outside-band, saturated-interior, or
degenerate-gradient cases. Degenerate gradients never fall back to raw occupancy
normals. Relevant invalid queries increment `NarrowphaseStats` counters and do
not create a fabricated contact.

### Candidate contacts

Both bodies' physical surface samples query the opposing field. AABBs and
surface-group bounds only cull work. Anchors are stored in the original local
voxel grid coordinates. All returned normals point from body B toward body A;
negative separation means penetration. The solver must map grid coordinates to
the body's center of mass correctly.

The caller chooses a speculative margin. `collide` does not silently insert a
time step, alter motion, or snap a body to the floor.

Fix attempt 2 adds a source-feature compatibility check **only for positive
separation**. Each sample stores the accumulated six-bit mask of its incident
exposed-face directions. The negative target SDF normal, transformed to source
coordinates, must lie within five degrees of the cone spanned by those incident
directions. Projection into this axis-aligned cone is a sign restriction on each
component. The response normal still comes from the target SDF. Candidates with
nonpositive SDF separation bypass the filter and remain available to reduction.
That sign refers to the sampled field, not an exact voxel-intersection oracle.

The five-degree value is an explicit compatibility approximation, exposed as
`CollisionShape::speculative_normal_cone_tolerance_degrees`. It is neither a
proved SDF quantization bound nor a changed acceptance tolerance. At concave
features the conic hull can admit extra directions. The filter therefore does
not establish complete or exact future-contact coverage. Rejected speculative
directions are counted in `rejected_speculative_normals`.

**Observed limitation:** this filter is not conservative for future dynamic
contacts. In fix 2 at tick 31, pair 106/142 lost 143 speculative candidates and
retained only one feature at +113.788 mm. After the tick that same retained
feature still had fresh SDF separation +33.093 mm, while different surface
features reached -55.973 mm. At tick 25, all four old selected features also
remained outside the opposing SDF while unselected features reached -50.690 mm.
The filter's success on the flat-floor reproduction therefore does not establish
safe general speculative discovery. Preserving already negative samples cannot
prevent an omitted future feature from crossing before rediscovery.

Re-querying only the retained features cannot fix this demonstrated loss: fresh
manifold discovery is necessary. Even repeated discrete discovery is not a
proof of continuous collision completeness. These observations are recorded in
`reports/fix2-repro-tick-25.json` and `reports/fix2-repro-tick-31.json`.

### Reduction and identity

Candidates enter one of 14 normal-direction buckets (six axes, eight diagonals).
Each bucket preserves its deepest contact and extremal support points chosen by
distance, triangle area and convex-hull area. The global cap is eight contacts.
At least one contact from each retained normal bucket is selected before extra
support points. Omitted normal groups are counted.

Feature IDs encode a physical sample location and query direction. Body IDs and
shape revisions must also participate in the solver's cache identity. All ties,
sample enumeration, bucket order, and selection are deterministic.

## Automated checks

`tests/test_collision.cpp` checks:

- Planar SDF distance and vertical normals across a brick seam.
- Absence of false internal surfaces between touching full bricks.
- Quarter-voxel quantization at a known corner-distance sample.
- Positive field sign after carving a slot across a brick boundary and rebuilding.
- Contact while all source voxel centers still remain above a floor.
- B-to-A normal convention, local-anchor consistency, and reversed-pair normals.
- Exact repeated contact IDs, normals and selected support points.
- Reduction of 900 coplanar candidates to four extremal supports.
- Eight-contact global cap and reporting of omitted normal groups.
- Explicit medial-axis degeneracy, out-of-band queries, invalid inputs, empty
  bodies and unsupported speculative margins.

Initial standalone release run, on the execution host using GCC `-O3 -DNDEBUG
-ffp-contract=off`, measured the required `48 x 4 x 48`, `h=0.15 m` floor at:

| Measurement | Observed value |
|---|---:|
| Voxel setup | 1.46043 ms |
| Collision representation bake | 95.1322 ms |
| Active field bricks | 192 |
| Collision representation bytes | 684,904 |
| Physical boundary samples | 10,754 |

Construction time is reported separately from per-step physics. This is one
observed run, not a cross-machine performance promise. All component assertions
passed. The full rubble gate result is owned by the root benchmark report.

The same component suite also passed AddressSanitizer and UndefinedBehaviorSanitizer
(`-fsanitize=address,undefined`). LeakSanitizer cannot run under this host's ptrace
environment: its first run exited with that explicit tool error. The second run
used `ASAN_OPTIONS=detect_leaks=0`; it retained address and undefined-behavior
checks and makes no leak-detector claim. Instrumented timings are not release
physics performance measurements.

### Fix attempt 2: measured support starvation and correction

The first full gate run supplied a concrete failure at tick 21, body 7. Its
pre-step floor manifold contained 104 candidates and selected eight: one true
vertical support and seven diagonal speculative floor-to-chunk candidates with
positive gaps of roughly 22–72 mm. One additional normal group was omitted. The
diagonal candidate normals were incompatible with the source floor's planar
normal cone. Their slots displaced the other support corners. The missing
opposite corner penetrated 41.9955 mm during the full scene's next step while
the cached solver contact metric reported only 3.4982 mm globally.

An independent one-body / one-tick reproduction in `reports/repro_floor.cpp`
isolates the defect without any other chunks or a warm-start cache. The source
cone change leaves the SDF, reducer, solver settings, gravity and fixture intact:

| One-tick reproduction | Before fix 2 | After fix 2 |
|---|---:|---:|
| Physical floor penetration | 42.0598 mm | 0.194335 mm |
| Solver-reported penetration | 0 mm | 0.0275751 mm |
| Candidate contacts admitted to reduction | 104 | 53 |
| Selected contacts | 8 | 4 |
| Omitted normal groups | 1 | 0 |

The four retained support points include feature `978` from the chunk, the
opposite corner missing from the old manifold. Targeted regressions check that
exact pose and occupancy, repeat the contact under a shared arbitrary rotation
(no world-up special case), and confirm genuine penetrating candidates are never
rejected by the new filter. The complete collision component suite passes.

The new mask increases `SurfaceSample` storage. A post-fix release construction
run measured 89.3331 ms for the same 48×4×48 floor bake, with 770,936 collision
bytes, 192 field bricks and 10,754 samples. That timing is an observation from
one run, not evidence of a speedup. Full-gate evaluation remains separate.

## Remaining coverage and performance limits

- Finite physical samples can miss an intersection between samples, especially
  edge crossings. Symmetric sampling improves coverage but does not prove it.
  Surface-element distance optimization or a complete edge treatment remains a
  candidate correction if an adversarial test demonstrates a failure.
- General swept SDF CCD and exact rigid rotational sweeps are not implemented.
  The solver's declared motion envelope must be enforced and reported. A rubble
  drop with no observed tunneling proves only that measured scene and envelope.
- Quantization and interpolation smooth some corners. Reverse-direction samples
  can produce diagonal normals near rounded field corners. Fix 2 rejects
  incompatible positive-separation cases, but deliberately preserves negative
  SDF separations. The observed speculative-contact loss described above remains
  a coverage limitation; it must not be presented as solved by more substeps.
- Capping a nonconvex pair at eight contacts may discard necessary independent
  constraints. The omission counter and adversarial concave fixtures must expose
  this approximation.
- The SDF rebuild is body-wide. No claim is made that repeated large demolition
  edits already satisfy the eventual frame budget.

These limitations are reasons to keep Gate 1 acceptance open until the complete
benchmark and relevant adversarial checks pass. They are not silent substitutes
for the requested collision model.
