# Gate 1, Cycle 2: contact geometry before discovery cost

The user authorized three further distinct fix attempts on 9 December 2026.
Gate 1 remains unqualified. Gates 2 and 3 remain blocked. The GitHub publication
choice in the user's supplied message was unselected; publication requires the
outstanding explicit approval after the previous automatic-review rejection.

## Preserved baseline and research

The saved Git bundle restored exact delivery commit `16856f7`, whose measured
engine source is `84b4ab6`. The original archived reproduction is unchanged.
Rebuilding it reproduced the exact static measurements. Component tests passed;
see `reports/cycle2-baseline-components.log` and `cycle2-baseline-static.log`.

Three agents independently audited contact geometry, solver reuse, and the
independent geometric reference before new engine implementation.

The source already samples exposed face centers and deduplicated surface
corners, not voxel centers. The old *target field* has center-aligned nodes.
At a physical isolated-cube corner, its eight quantized codes are
`[-2,2,2,2,3,3,3,3]`; averaging them gives `+0.5h` at a true zero-distance point.
At an exposed edge midpoint the old field gives `+0.3125h`. The unchanged-code
diagnostic measured 50 mm and 31.25 mm respectively at h=100 mm.

The archived pair also has a genuinely interior original source sample whose
old field value is positive, so the speculative normal-cone filter rejects it.
Dense sampling alone does not repair the field: 89,590 face queries reached only
14.118 mm of old field penetration, while the independent exposed-rectangle
distance reference reached 30.319 mm. There were 294 densely sampled points
inside exact geometry but positive in the old field. See
`reports/cycle2-geometry-audit.json` and `apps/audit_cycle2_geometry.cpp`.
The dense cone-rejection field in that original JSON is unmeasured, not zero;
only the original-sample cone count was actually evaluated.

Relevant primary sources:

- Macklin et al., *Local Optimization for Robust Signed Distance Field Collision*
  (2020): https://mmacklin.com/sdfcontact_slides.pdf . Continuous face/edge
  optimization addresses discrete point gaps, but a local optimizer is not a
  global coverage guarantee.
- Pelletier-Guénette, Mercier-Aubin and Andrews, *Real-Time Triangle-SDF
  Continuous Collision Detection* (2025):
  https://www.alexandremercieraubin.com/Work/papers/SCA25_TriSDF_ccd.pdf . Multiple
  features can require subdivision; discrete search does not establish CCD.
- Catto, *Solver2D* (2024): https://box2d.org/posts/2024/02/solver2d/ . Local anchor
  reuse and separation updates are approximate; position impulses must not be
  confused with accumulated physical impulses.
- Catto, *Contact Recycling* (2026):
  https://box2d.org/posts/2026/10/contact-recycling/ . Reuse requires relative
  motion and rotation validity; excessive reuse can create false stability.

## Attempt 1 hypothesis

Keep 8-bit samples and physical quantization h/4, but align the field lattice to
voxel boundaries at spacing h/2. Geometric occupancy bricks remain 8 cubed.
Each fine interpolation cell lies within an occupied or empty geometric voxel;
its nodal signs agree and exposed faces have zero-valued nodes. Increase field
allocation explicitly to preserve the physical six-voxel query band.

Treat the interpolated scalar as a signed constraint field, not an exact distance.
For C=phi and g=gradient(phi), a normalized constraint row uses n=g/|g| and
separation phi/|g|. This is the current linearization, not a proved penetration
bound. Surface-element search must differentiate that same scalar. Boundary and
medial degeneracy policies must remain explicit and derive from the field.

Retain original surface points and add bounded exposed-face/edge witness search.
Do not feed the independent SAT reference into response, inflate all geometry,
fabricate support points, relax thresholds, or add damping. Moving witnesses
must not silently reuse impulses belonging to a different point.

## Frozen isolated regression, before any full-pile run

1. The unchanged archived shapes/poses must retain SAT overlap
   0.038723826412194365 m. Contact discovery cannot move geometry.
2. Report actual static contact count, candidates, signed-field values, and
   invalid queries. Verify true isolated-cube face/edge/corner zero surfaces.
   Broad face-support patches require valid support extrema; a true edge contact
   is allowed to have a one-point manifold.
3. For an isolated response test, create the two archived bodies with zero
   initial velocity, gravity zero, and sleeping disabled. Retain 60 Hz, two
   substeps, six velocity sweeps, two position sweeps, friction 0.7, restitution
   zero, physical slop 0.125h, and margin 0.25h. Run exactly 60 ticks. Report SAT
   after tick 1, at tick 60, the first tick within 25 mm, and any later relapse.
   Require final overlap at most 25 mm, no relapse after reaching the bound,
   finite state, exact reset, and identical replay of all 60 hashes. These
   isolated settings diagnose correction; they do not qualify pile settling.
4. Preserve the prior floor-support and missing-feature regressions and all
   existing component tests. Explain any test update caused by the changed
   field representation; do not weaken a physical requirement.

Only after those checks pass may this candidate reduce full geometry discovery
to once per substep. Retained points still need current field queries during
position correction and at final reporting. Distinguish a retained-feature
residual from a fresh full-manifold residual. Validate actual motion/coverage,
warm-cache compatibility, support links, sleep eligibility, and exact reset.

Then run the unchanged 216-body acceptance fixture, including independent SAT,
five-second sleeping, full-tick timing, and replay. All work remains in the timer.
If an isolated check fails, count the candidate as a failed attempt and diagnose
that case before considering another hypothesis; do not run the pile anyway.

There are at most three distinct Cycle 2 hypotheses. Routine build corrections
do not create extra candidates, but a changed physical method following a failed
measured test consumes the next attempt. No fourth physical fix is authorized.
