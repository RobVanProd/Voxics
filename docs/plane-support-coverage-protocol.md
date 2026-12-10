# Frozen plane support-coverage experiment

Starting public 9ba51d60d08d1df0459da76f82953edfc3976c8f, tree
5bf5074625ad74047b34935fa449a75fed52623f. Fictional voxel-only.
First record raw collision candidates and their actual stock manifold
slots with a scratch observer, and compare native tapes unmodified.
The first differing discovery is isolated tick 154, substep 0.
Both raw pools contain features 56, 110 and 164 penetrating on one
edge, and 162 only 0.107081 mm above the floor on the opposite edge
(within the existing 6.25 mm base margin, not expanded-margin-only).
Both keep deepest 164 then endpoint 56. Third 110 is geometrically
redundant: computed absolute projected area scores are 1.7347e-18
vs 0 (threshold 1e-18). At the origin it spuriously clears the
threshold, then exhaustion of the penetrating class admits 162;
at the offset the valid 162 is blocked by omitted 110. No same-rank
feature was replaced at this boundary. For feature 162 the genuine
doubled tangent area is approximately 0.03125 in both copies.

Test exactly one scratch-only exception: infinite plane only, two
stock penetrating endpoints retained first in the same order, and at least one
redundant penetrating candidate must exist;
every other penetrating candidate is collinear and lies inside their
closed tangent segment within scaled floating-point roundoff. If a
pre-existing nonpenetrating candidate in the base margin forms positive
support area beyond roundoff, emit exactly the endpoints plus the
largest-area opposite candidate (numerical tie: normal depth order then
feature ID). Relative source-side tangent offsets determine only
geometry of the exception. Existing geometry, solver and history
outside this exceptional reduction remain untouched; no new surface
witnesses, expanded-margin-only rows, cap increase, forced sleep, new
damping, threshold/fixture edits or additional discovery passes.

Freeze acceptance before any candidate binary: (1) both original
large fixtures must naturally reach joint sleep and remain unchanged
for at least 30 frames by their existing tick 600, and origin and
offset isolated controls must both settle by local 580 (equal sleep
tick, translation-removed full per-tick pose and velocities no more
than 2e-10 apart; report actual residual rather than claim identity).
(2) Compact and flat controls must settle no later than 134 and 192.
Voxel-corner floor intrusion must stay below 1.5 mm and no greater
than the original worst for each fixture + 1e-9 native units; no
unsupported or moving body marked asleep, no material late energy
increase (1e-10 per tick), and positive separation from unrelated
bodies. (3) Exact same-mode every-frame rollback / reverse-order
and 1/4-worker tapes; candidate guards/caps remain stock. (4) The
frozen 216-body infinite-plane-v2 four-substep run completes 360
ticks, exact reset/replay/worker parity, no architecture/motion/floor
regressions, SAT <= 27 mm, >=210 sleeping at 5s and 6s. It cannot
worsen the reproduced stock peak SAT or floor intrusion by more than
1e-9 native units, or reduce the stock sleep count. Report the strict
timing gate independently; it is not tuned. (5) Original tests and
CLI exact off; no promotion if any criterion fails, and leave
runtime unchanged on failure. No new candidate after this one if the
physical consequence fails. Scratch audit and publication remain
distinct from acceptance.
