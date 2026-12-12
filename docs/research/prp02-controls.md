# R4A falsification: real stabilization, one failed transfer

**Do not promote.** Keeping all 216 pieces awake for the full run
supports a genuine reduction in motion. But the unchanged two-impact
rubble test fails when the opt-in is selected. Neither the 25 mm motion
criterion nor the authored scene was adjusted. Production/default tests
remain separate. [First pile result](prp02-r4a.md) · [Ledger](prp02-log.md)

## Was sleep hiding motion?

The four-worker [no-sleep control](../../reports/prp02/r4a-no-sleep.json)
uses the exact same binary, seed and 360-tick workload as the live test
except automatic sleeping is disabled **from the start**. All 216 pieces
remain active. Both modes reset and replay exactly. Both are ineligible
for gate passage by construction; these are not performance runs.

| Maximum over all bodies during ticks 301–360 | Stock | R4A |
|---|---:|---:|
| Linear speed (m/s) | 0.226334 | 0.004970 |
| Angular speed (rad/s) | 0.247507 | 0.011664 |
| Position correction path rate (m/s) | 0.020247 | 0.000715 |
| Position correction angular rate (rad/s) | 0.220089 | 0.003850 |
| Occupied voxel SAT overlap (mm) | 4.405 | 1.960 |

Applying the separate, simple-stack 0.05 m/s and 0.05 rad/s tail criteria
to **this** larger diagnostic, stock fails both and R4A meets both.
8,622 support jobs were accepted in that last second, none fell back and
there were no turnover jobs. The trajectory is not frozen and it is not
zero motion. This is not a long-term drift study. The whole-run maxima
remain 26.871 and 22.510 mm, as in the sleeping runs.

## Does it preserve the earlier demolition controls?

The ordinary 54-test research suite passed at the default settings.
For a stronger test, a [throwaway copy](../../reports/gate1-columns/control_corpus.py)
sets the opt-in at World construction for legacy tests. The dedicated
contact-block test retains its own on/off controls. Observation is
after the step timer. The copied tests, assertions and inputs are
unchanged. **53/54 pass.** The slab, slab re-impact, connected
structure, airborne collision, wake and earlier rubble-chain tests
pass. Some are inert controls; the airborne replay actually accepts
four turnover responses and the rubble-chain test accepts 1,248 load
responses across the runs. The failing process aborts before its
counter destructor; a missing census record is not a zero. The suite
exits before the final Python stage. [Coverage receipt](../../reports/prp02/r4a-corpus.json)

The [original repeat-impact test](../../tests/test_rubble_repeat.cpp)
requires two old pieces to wake and end up more than 25 mm away
horizontally after **each** hit. In R4A the second impact still wakes
the pile at 655 and all pieces sleep from 727. But the old lower and
upper pieces move 17.398 and 54.498 mm; only **one** clears the
criterion. Stock moves them 55.404 and 564.359 mm. This does not
establish which path is more physically realistic, but it unequivocally
fails an existing acceptance test.

## The second impact is not where the paths first diverge

A [direct reproduction](../../reports/gate1-columns/rubble_probe.py)
linked the ordinary Release library, explicitly set the public config bit,
added pose/counter output and caught the original exception. The
[receipt](../../reports/prp02/r4a-rubble.json) confirms the failure
without the throwaway constructor hook. A second version emitted job
membership, evaluating **discarded copies** of the stock rows and
logging live R4A choices at merge. With the additional job lines removed,
every state hash, pose, counter, output and failure matched the direct run.

* First differing poses: tick **67**, well before release 220 and hit
  249. The first accepted R4A support response is also at 67. By the
  second release, three bodies already have different states.
* All 231 live R4A jobs on the two-hit path are **two-body** support
  chains, ending at tick 298. No impact turnover fires, and **no** new
  job runs during the second hit. The changed initial state matters.
* Across all three stock layouts every accepted shadow job is also a
  two-body support. That is 219, 117 and 219 jobs for the initial
  one-worker runs in hit-hit, miss-miss and hit-miss respectively.
  Nothing on the shadow path applies to stock.
* In the full R4A pile 5,599 of 5,609 accepted support jobs involve six
  links and four involve five. Only six involve shorter chains, all in
  the same three-link column during ticks 29–31. None of this implies
  unchanged downstream motion if those six are removed.

An alternate scope therefore has a testable basis. A chain of L contact
patches, visited once per sweep in a fixed order, cannot carry a new
perturbation from one end patch to the opposite patch and back in fewer
than L velocity sweeps. Each edge between adjacent patches costs a sweep
boundary in one direction or the reverse. This is a lower bound on
communication of **new** information, not a convergence guarantee;
previous loads are still warm-started. The prediction: use the load solve
only beyond the four-sweep information horizon. That should leave the
short-chain rubble history alone while retaining the long-column benefit.
**This is a prediction, not a second candidate result.**

## Reproduce on the R4A snapshot

Use the [release and observer outputs](prp02-r4a.md#reproduction),
including a full four-worker capture and the original correctness build.
Use new output paths for each run:

```sh
f=reports/gate1-columns
d=build/r4-nosleep
mkdir "$d"
python3 scripts/run_gate.py --label prp02-r4a-nosleep-block --threads 4 --no-sleep --research-contact-blocks
mv reports/prp02-r4a-nosleep-block* "$d/"
python3 scripts/run_gate.py --label prp02-r4a-nosleep-stock --threads 4 --no-sleep
mv reports/prp02-r4a-nosleep-stock* "$d/"
python3 "$f/no_sleep.py" "$d"
python3 "$f/control_corpus.py" build/r4-corpus --run
python3 "$f/rubble_probe.py" build/r4-rubble --run build/r4-research --full-trace build/r4-reduced/full-4.trace
```

The two no-sleep invocations each return 1 as expected. Preserve clean
measurement provenance between invocations as shown. The corpus
script returns 1 with its negative receipt. Keep that failure. The direct
probe returns 0 on successful capture even though the underlying R4A
trial returns 1. The primary CTest build remains unmodified. The
observation counts, not an instrumented run time, are the evidence here.
