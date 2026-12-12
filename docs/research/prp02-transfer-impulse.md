# R6I • A better solve can turn a marginal pass into a miss

**Reject blanket activation.** On the [new failing column](prp02-transfer-coverage.md),
one simultaneous solve at 34.2 reduces final overlap from **25.218 to
21.230 mm**. At exactly the same substep on the next-closest control,
it makes **24.989 into 27.539 mm**. Both responses converge and dissipate
energy. Joint velocity residuals do not certify future contact coverage.

These are **detached one-tick projections**, not new live trials. Each
column starts again from its unchanged stock tick 33 snapshot. Activate
the existing native component solve once, at the named substep, even
when the trigger would not have admitted it. Keep all warm points,
other components, anchors, caps, gravity, friction, ordinary discovery
and four scalar-disk polish sweeps. If 34.2 is changed, the subsequent
34.3 projection rediscovering at the new poses uses **stock** response,
not a second intervention. No alternate result enters a running World.

| Input | Stock Q3 | Forced .2, I3 → Q3 | Forced .3, I3 → Q3 |
|---|---:|---:|---:|
| Additional miss i=1, 113/149 | 25.217914 | 21.4137 → **21.229643** | 24.3644 → **24.330110** |
| Additional near i=5, 137/173 | 24.988676 | 27.5392 → **27.539215** | 25.3711 → **25.330488** |
| Original with neighbor, 137/173 | 26.870541 | 0.0699 → **0.0699** | 26.9488 → **26.890133** |
| Original alone, 137/173 | 22.103457 | 0.0749 → **0.1234** | 22.2503 → **22.145394** |

I3 is the integration endpoint at substep 3; Q3 is after the two
position sweeps. Pair scores in mm. The corresponding .2-only final
maxima across **all** bodies are 21.229643, 27.539215, 7.845609 and
1.698881. The original positive agrees with the earlier
[detached result](prp02-impact-block.md) for that two-column maximum.
This is **not** the two sequential responses of live R4B. Each compact
column now includes the upper sixth shape as well.

## Why not just use a more aggressive trigger?

For i=5 the .2 solve actually **improves** the immediately corrected
overlap from 0.1324 to 0.0284 mm and removes 576 J of kinetic energy
at the velocity stage. It nevertheless crosses the final limit by over
2.5 mm. For i=1 the same local score gets **worse** (0.3988 → 0.5658)
even though final overlap improves by nearly 4 mm. These constitute
counterexamples to both a blanket trigger and a policy based solely
on the better post-solve overlap. Two cases cannot select a classifier
or justify tuning one to these numbers.

All eight forced solves cover 20 existing rows, use 11–39 stages and
45–405 linearizations, and return a normal residual below 1e−14 m/s,
an independent disk fixed-point error below 1.7e−13 m/s, and impulse
balance errors below 3.5e−13 in the corresponding linear and angular
units. Every tested velocity-stage energy change is negative. No
solver/interpreter path silently relaxes the motion cap: at most
0.338 voxels of recorded motion and 2.553 mm correction-sweep surface
motion. The **prediction** budget ratio still reaches 2.360, so none
of this is a discovery guarantee.

## Checks and reproduction

* [Generated projection](../../reports/gate1-columns/transfer_shadow.py)
  extracts the pinned solver expressions. It copies immutable shapes
  and mutable body, patch and link data from a stock snapshot, has no
  World step, no endpoint publication, no ticking past 34, no event
  queue, and no sleep/cache finalization. Control World runs only stock.
* [Driver](../../reports/gate1-columns/transfer_shadow.cpp) compares
  stock hashes to the isolated R6G controls (Python consumer) and
  all selected poses to full records when both original columns are
  present. All four ordinary detached baselines match **every**
  recorded pose, anchor, feature, warm impulse, final impulse and
  velocity through the four substeps, including rediscovery. The
  control hash is checked again after all alternatives.
* [Independent check](../../reports/gate1-columns/shadow_result.py)
  verifies no changed data before the intervention, impulse/moment,
  work and cone tests, reconstructed integration, exhaustive occupied
  SAT and explicit corner projections for the monitored pair. This
  does not bound paths outside the sampled phases or interactions
  with omitted bodies.

Use R4B Make objects, R6G captures under `build/r6g`, and a new
output directory. From the repository root:

```sh
d=build/r6i; f=reports/gate1-columns
python3 "$f/transfer_shadow.py" "$d"
OPENBLAS_NUM_THREADS=1 python3 "$f/shadow_result.py" "$d" >"$d/receipt.json"
sha256sum "$d/receipt.json"
```

[Receipt](../../reports/prp02/r6i-detached.json)
`66445475ad53263f4ee4bc0769b5139cd57eb79eaeb1b206d46d3c002c65ee60`.
