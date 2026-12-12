# R6J • Are the extra awake groups supported?

At discovery, for the whole linked group containing the preselected piece,
ask whether the **closed retained** points can supply (G) gravity support
at zero speed, and separately (A) a one-substep reaction to arrest its
actual velocity after gravity. This is a test of available forces, not
a direction to snap bodies to rest or a prediction of the next state.
Same R4B trajectories as [R6H](prp02-transfer-groups.md); no engine change.

| Extra seed / tracked piece | Active sampled phases | G possible | G possible without side contacts | A possible |
| --- | ---: | ---: | ---: | ---: |
| 4 / 208 | 56 | 55 | 55 | 0 |
| 7 / 187 | 56 | 39 | **0** | 0 |
| 1 / 212 | 20 | 8 | 8 | 8 |

All complementary active counts are strict, numerically checked separating
witnesses; no unresolved phases here. The sparse sample is diagnostic,
not all 1,440 phases. The tracked group in 4 usually has a static load
path even without its side links, except at 160.0. The group in 7
already lacks a static solution at our first sample (120), has one
at 140 and 160, loses it again at 180 and 248.2, regains it, and
lacks one throughout the last two sampled ticks (343 and 360).
At 300 it does have static support, but only if neighboring columns
are admitted. The 40 cm late translation in 7 isn't explained by a
single shortcoming of an iterative velocity solver. It matters which
contacts reach the solver, how fast the pieces enter the step and what
the true physical support is. In control 1, neither demand is possible
at ticks 120, 140 or 160; both are possible at 180 and 195, after
which this chain is asleep and absent.

## What the certificates say

Build the component from all actual active pairs at the discovery,
not joining separate groups via the floor. Keep both endpoints' rotated
moment arms from their individual COMs. Exclude strictly open points;
for the no-side comparison also exclude dynamic links between distinct
original stack columns, keeping the identical set of bodies. Use
the observer's friction 0.7, not the generic world's 0.6. Demands
are +mg/240 upward with zero moment (G), or −mv and −Iω at this
phase (A), per body. These are alternative right-hand sides. The
one-step diagnostic does not require complementarity, stationarity
of moving anchors or a zero position correction, so failure is
informative and success by itself is insufficient.

- **P:** nonnegative combinations of the rays of an inscribed friction
  polygon give constructive normal/tangential reactions. Reassemble
  each body's force and moment directly with cross products, checking
  the actual circular disk. Worst absolute balance or cone error
  6.25e−9 in corresponding impulse units, below 1e−8.
- **D:** find a virtual velocity y separating the demand d from
  every allowed wrench using a circumscribed polygon. Verify against
  the continuous disks, not only the LP: for each relative virtual
  velocity z at a contact, n·z − μ‖z − n(n·z)‖ > 1e−9, while d·y
  < −1e−9. Any allowed reaction would do nonnegative virtual work,
  contradicting the demand. Smallest checked slack (including the
  demand bound) exceeded 1.18e−4 with the stated scaling.
- **?:** neither certificate checks at 8, 16 or 32 rays. In particular
  LP failure is not proof of infeasibility. **−:** inactive.
  Positive centered/limiting friction and negative torque, excessive
  shear and pulling controls, plus reversed primal and dual signs,
  test the oracle.

[Receipt](../../reports/prp02/r6j-cones.json): native linear and angular
momentum closed within 9.1e−14 at all 2,928 active body observations,
using the actual 12,383 solved point impulses. 732 first-phase
origins matched preceding tick-end poses, velocities with gravity,
and masses exactly. Whole tick runs match the previous 4-worker traces
byte for byte. No classification here establishes impossibility on
the unreduced surface, on different poses, across future substeps
or under another discretization. The immediate countercheck is to
ask whether existing discarded points change the answer.

## Reproduce on the pinned R4B sources

Use the existing Make objects and R6H traces; build beside that
`r6h` directory. Python 3.12, NumPy 2.3.5, SciPy 1.17.0 here.
After LP library changes compare checked certificates, not last bits.

```sh
f=reports/gate1-columns
python3 "$f/load_frame.py" build/r6j
OPENBLAS_NUM_THREADS=1 python3 "$f/load_cone.py" build/r6j > build/r6j/cone.json
cmp build/r6j/cone.json reports/prp02/r6j-cones.json
```
