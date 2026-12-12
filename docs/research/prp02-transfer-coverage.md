# R6G • One loaded witness changes what the detector can see

**R4B did not try the simultaneous impact solve on the new failing
pair.** At the preceding discovery (34.2), one of its four positive-gap
rows still carried the whole 105.48 N·s cached normal impulse. Only
one of four met the free-step closing criterion. The original pile
has zero warm load and all four closing. Relaxing either condition
alone would not cover the new failure. Nothing here shows that
relaxing **both** would help.

The same new pair exceeds the limit even in a single isolated
six-body column. Its closest below-limit control is isolated too.
Both differ from the original neighbor-dependent failure. Each
six-body projection matches every full-world per-body CSV and
per-pair cache aggregate through tick 34. In the original positive
control, removing the adjacent column changes poses from tick 31 and
reproduces **22.103457** mm instead of a failure.

[Cases selected at R6F](prp02-transfer-seeds.md) ·
[Detailed records](../../reports/prp02/r6g-coverage.json)

## Discovery is not the same as a solver row

At 34.2, before the warm application, compare the signed depth
estimate `−gap − 2h × relative normal speed` at every admitted raw
contact versus retained rows; h=1/240 s. These **ignore** all
subsequent impulses, accelerations and corrections. The independent
two-step estimate integrates the current twist after gravity and
uses occupied-cube SAT. Neither extrapolation is an instruction to
apply a reaction early.

| Stock input | Warm N·s | Closing | Raw → retained 2h linear, mm | Free 2h SAT, mm | Actual end of 34, mm |
|---|---:|---:|---:|---:|---:|
| Original 137/173 | 0 | 4/4 | 27.413 → 9.001 | 28.761 | 26.870541 |
| i=1 113/149 | 105.481 | 1/4 | 30.766 → 4.945 | 30.431 | 25.217914 |
| i=5 137/173 | 303.861 | 4/4 | 20.284 → 8.039 | 19.764 | 24.988676 |

R4B changes the original pair only. It accepts at both .2 and .3;
the original pair ends separated (signed score −0.0359 mm; the
full-pile maximum is 22.510046 mm on a **different** pair). Both
new pairs reach .3 with all four retained rows already penetrating.
For i=1 the raw / retained one-substep linear worsts are now
28.175 / 9.022 mm and for i=5, 24.402 / −0.287 mm. Independent SAT:

| At 34.3 | Discovery | Integrated | Position 1 | Position 2 = tick end |
|---|---:|---:|---:|---:|
| i=1 | 0.3988 | 25.2772 | 25.2399 | **25.2179** |
| i=5 | 0.1324 | **25.0305** | **25.0086** | 24.9887 |

i=5 therefore passes the **existing tick-end** test narrowly but
not an every-phase interpretation. This is an additional diagnostic,
not a revision to the gate. The excess of i=1 is not introduced by
the last correction. For both, .2 integration ends separated and
position updates then cross to positive overlap. The severity of all
this depends on the subsequent response; one positive raw warning
does not tell us what a different trajectory would do.

## Controls and replay

Six full and six reduced observers, four workers, first 34 ticks
only. Every full initial and tick-end hash, sleep count, impulse pair
count, wakes, rows, warm hits, SAT peak and pair matched the
corresponding unchanged gate output (210 hash checks including
initial). The original stock control uses the historical
`cycle6-attempt2-t8` record. Reduced observers replayed from reset;
raw sidecars and hash histories matched. Every captured integration
was rederived from solved velocities. Two separate SAT calculations
(center/radius, explicit voxel corners) agreed within 1e−12 m over
all four poses of every substep. Removing the final rotation from
the integration forecast was rejected in all twelve cases. Timing
of diagnostic binaries is irrelevant.

The [capture](../../reports/gate1-columns/transfer_audit.py) observes
the existing pair query's optional raw output for one pair, and
records current constraints, with **no** changes to selected data or
inputs. All pose-geometry checks are offline. Use R4B Make objects,
the [R6F runs](prp02-transfer-seeds.md) under `build/r6f`, and
`build/prp02-r4b/prp02-r4b-block-8.{csv,json}` from the
[R4B matrix](prp02-r4b.md) or the post-reset recovery recipe.
From the repository root:

```sh
d=build/r6g; f=reports/gate1-columns
python3 "$f/transfer_audit.py" "$d"
OPENBLAS_NUM_THREADS=1 python3 "$f/transfer_coverage.py" "$d" >"$d/summary.json"
sha256sum "$d/summary.json"
```

Receipt: `4d3779db558334efa4c2116f7e074804ac267da581d8a3b476c7f242261b6623`.
No live change. A useful next impact test is a **detached** solve on
the intact .2 rows, without first deleting the old loaded contact.
If it fails, investigate patch extent rather than promoting a
broader trigger. Separately diagnose late wakes before deciding
whether a new physical response is justified.
