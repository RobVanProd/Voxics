# Opposite-edge support: local settling restored, candidate rejected

The engine and default replay **are unchanged**. This scratch-only
candidate fixed both larger toy fixtures, but it did not qualify to
become an engine mode. The frozen [acceptance protocol](plane-support-coverage-protocol.md)
and [machine-readable results](../reports/plane-support-coverage/summary.json)
preserve the failed checks as well as the successes.

## Exactly where the stock contacts diverge

Both raw narrowphase pools at local tick 154/substep 0 contained
three genuine penetrating points on one edge, 164, 56 and 110, and
several near points. The engine keeps deepest 164 then endpoint 56
at either translation. The area scored by their collinear midpoint
110 is **1.7347e-18** at x=0 but **0** at x=5, straddling the stock
absolute **1e-18** choice cutoff. This is not a tie between two
opposite-edge features. It is a spurious third penetrating slot at
the origin versus an unselected higher-class row at x=5. The stock
allocation forbids near rows as long as 110 remains unselected.

Feature 162 is an actual discovered corner from the same voxel mask,
**0.107081 mm** above the plane within the ordinary **6.25 mm** base
margin in both runs. Its tangent double area relative to 164/56 is
about **0.03125** at both translations. It is not relying on the
expanded sweep margin. The first-discovery [candidate and slot CSV](../reports/plane-support-coverage/first-discovery.csv)
was produced by observation while all matching native tapes remained
unchanged. The sandbox-only trial keeps stock 164/56, identifies
penetrating points inside their tangent segment using a local geometric
roundoff test, and chooses one already-admitted base-margin point that
spans the missing area. It emits 164/56/162 at both translations in this
step, within the old manifold cap. It does not add an impulse, change
a contact position, broaden the margin or modify sleep.

## Measurements and disposition

| Frozen comparison | Stock | Scratch candidate |
| --- | ---: | ---: |
| Larger both/mixed bodies 4 / 5, first sleep tick | 215 / none by 600 | **215 / 215**, 386 exact resting frames each |
| Isolated tall origin / offset / shifted plane | 195 / none / none | 195 / 195 / 195 |
| Compact / broad floor control | 134 / 192 | 134 / 192 |
| Isolated offset/shifted worst floor intrusion | 0.133 mm | **0.279 mm** |
| 216-body sleeping at 5 s / 6 s | 210 / 210 | **162 / 168** |
| 216-body independent peak SAT overlap | 26.871 mm | 22.291 mm |
| 216-body independent peak floor intrusion | 6.022 mm | 5.720 mm |

The two large toys remain supported and motionless after tick 215,
with unchanged positive clearance from unrelated bodies and no late
energy increase. The offset floor peak remains below the 1.5 mm
safety ceiling but is worse than its own frozen stock comparison,
so this guard fails. Identical sleep ticks also did not mean identical
translated motion: maximum per-component residuals across the entire
rebased tapes were **3.459 micrometres** of position, **6.962e-6** in
a quaternion component, **0.1935 mm/s** of linear speed and
**0.0007145 rad/s** of angular speed. These exceed the frozen 2e-10
bound. This is separate from determinism within an identical World,
which passed.

All seven enabled cases have byte-identical native CSVs at 1/4
workers and exact restore/reverse replay; disabled scratch CSVs match
stock. Enabled 216-body runs completed **360/360**, passed exact reset
and within-run replay and match **360/360** across 1/4 workers.
Disabled matches stock **360/360**. The candidate still fails the
216-body provisional correctness floor on sleep; lower overlap does
not compensate. No sleep/collision settings or cutoffs were changed.
The historical strict gate stays separately failed. This experiment
is **not** part of the default tests and is not another acceptance pass.

## Reproduce

    bash reports/plane-support-coverage/run.sh /tmp/voxics-plane-support-coverage

The runner builds only scratch substitutes against the existing engine
and writes native traces, hard comparison runs, and a summary whose
`accepted` field is false. Runtime remains stock by default. The
[measurement-only follow-up](plane-coverage-attribution.md) traced the
first changed impulse, and recorded that it can propagate to a prop
that has not queried the floor. It does not change this rejection.
