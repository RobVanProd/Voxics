# Floor support: preserving rows is necessary, not sufficient

Three scratch-only experiments on synthetic voxel props. Default engine,
sleep criteria, fixture geometry, and production branches are unchanged.
The frozen [prior acceptance](plane-support-coverage-protocol.md) applies to
any proposed fix. None of these experiments qualified.

| Experiment | Large release toys | Translated tall controls | Wider pile |
| --- | --- | --- | --- |
| Keep stock rows; add omitted penetrating points and a discovered near support if they fit | Both sleep at tick 215 | All sleep at 195; rebased pose/velocity maximum residual 5.29e-15 | **174 / 162** asleep at 5 / 6 s, versus **210 / 210** stock |
| Four times the stock velocity sweep count for near-rest floor-only bodies; no new rows | Second chunk still awake at 600 | Offset and shifted plane still awake at 580 | Not run: failed the toy prerequisite |
| Body-relative tangent coordinates for floor manifold selection; retain native solver anchors | Neither chunk asleep at 600 | All three still awake at 580 | Not run: failed the toy prerequisite |

The first variant preserves the stock row set, adding omitted penetrating
rows and one existing near row only when the overall eight-row manifold
has room. It is an attribution experiment, not an alternative four-row
per normal-bucket production policy. Preserving rows does not preserve the
normal/tangent impulse distribution when new rows participate. Pile peak
SAT (26.871 mm) and floor intrusion (6.022 mm) match stock, but the sleep
regression rejects the candidate. Toy offset peak floor intrusion rises
from 0.133 to 0.279 mm and fails its strict non-regression check. Disabled
and 1/4-worker hash parity, exact reset and all 360 replay ticks passed.
See the [complete measured criteria](../reports/plane-load-preservation/summary.json).

More settling sweeps on the existing rows did not solve the failing toys.
Relative selection coordinates alone did not solve them either. Together
with the [original impulse trace](plane-coverage-attribution.md), this
argues against dropping rows by area or cached force, or calling the issue
solved by aligning translated trajectories alone.

The next open question is whether stock rows and a previously discovered
near support can be treated as a **coupled unilateral normal constraint**
without altering a feasible stock solution. Test the one-step constraint
residual and resultant angular/linear change against the tick-21 controls
before any longer simulation. Compare the small fixtures first and retain
the unmodified wider gate, guardrails, and within-run replay. This is a
hypothesis, not an accepted fix.

## Reproduce

```sh
bash reports/plane-load-preservation/run.sh /tmp/voxics-retain-floor-load
bash reports/plane-load-preservation/run-isolated.sh /tmp/voxics-floor-controls
```

The second runner reproduces the
[small-fixture receipts](../reports/plane-load-preservation/isolated-summary.json).
Neither runner changes the ordinary engine build.
