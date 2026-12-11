# A rejected floor-contact experiment with a narrower trigger

Scratch results on synthetic voxel props only. These do not change the
ordinary engine. See [the earlier load-preserving trial](plane-load-preservation-result.md)
for the frozen comparisons and stricter translated-fixture conditions.

A normal-only oracle with stock tangents held fixed reconstructed the
first boundary for bodies 1, 12 and 36 to within 5.6e-16 m/s. Solving
that normal block everywhere is not a drop-in replacement: even body 1,
the unaffected control in the original experiment, would change angular
velocity by about +0.089 rad/s on one axis. The exact oracle is diagnostic,
not a friction solve or a measured engine trajectory.

Holding geometry fixed, inspect only already-discovered near witnesses
that the stock manifold omits. In the translated isolated toy, at tick
154/substep 0, feature 162 would cross the plane by 0.04469 mm if
the stock final velocity persisted for the substep. At the origin the
already-selected witness projects to a positive gap of 0.07344 mm.
This is a first-order velocity projection, not independent continuous
collision detection. On the unchanged 216-body archive the geometry
screen found 151 omitted near witnesses; only one violated this prediction.
That case had four other dynamic contact rows bearing positive load and
already occupied all four floor slots. The scratch observer preserves
all 360 stock hashes.

A late normal-only supplemental impulse did not settle the translated
fixtures. Recomputing the *isolated* floor pair from its original
pre-solve velocity with all discovered penetrating rows and the missed
near row did: the larger props settle jointly at tick 215 and the tall
isolated versions at tick 195. The local rerun only fires once per
affected fixture and does not rediscover geometry or replace loaded rows.
It uses native cache matching and friction. The wider pile never needed
the rerun: its full **360/360** stock physical hashes are identical at
both one and four workers, with exact reset/replay and **210/216**
asleep at five and six seconds. All 28 small-fixture trace files match
between the original serial and merged four-worker candidates. This
keeps the provisional stock result; it does not pass the historical
strict all-asleep, penetration, or timing gate. Mainline behavior is
not changed.

The frozen translated guard still rejects this candidate. Its maximum
rebased pose/velocity residual is about 7.75e-5 in native units versus
the 2e-10 limit. The first meaningful drift is later, at tick 164 /
substep 1, after that one local repair: one translated tape warm-applies
a row whose final normal impulse returns to zero, changing the subsequent
finite friction solve. Offset peak intrusion is still 0.279 mm versus
0.133 mm stock. The peak occurs at the repaired tick, not during the
later divergence. Neither issue is fixed by reporting only the sleep tick.

The next test should distinguish the initial intrusion from the later
floor-row identity drift. Consider whether a bounded rerun can preserve
a supported wrench while choosing a translation-consistent floor contact
set. Keep the genuine loaded constraints and current position/sleep limits;
do not move a position threshold to allow this candidate through.

## Reproduce

```sh
bash reports/plane-residual-support/run.sh /tmp/voxics-plane-residual-support
```

[Load controls](../reports/plane-residual-support/normal-block-controls.json) ·
[Tall witness](../reports/plane-residual-support/tall-witness.json) ·
[Wide stock census](../reports/plane-residual-support/census-summary.json) ·
[Small local rerun](../reports/plane-residual-support/resolve-summary.json) ·
[Wide candidate parity](../reports/plane-residual-support/resolve-wide-parity.json)
