# R9 | fixed-work build, opt-in only

This is the third and last measured candidate of the PRP-02 cycle.
The word **fixed** means it targets the *same physical work and state*
as the earlier implementation, not a fixed latency or a fixed number
of field probes. It is not a promise of real-time performance.

The two switches are independent:

* **Build:** `make -j2 research-fixed` compiles a separate library object
  set and observers under `build/fixed-work`. Select those observers
  from the two Python runners with `--research-fixed-work`. An ordinary
  `make -j2` builds the original-policy executables under `build`.
* **Physics:** `--research-load-horizon` continues to select [R4B](prp02-r4b.md),
  including contact blocks. No change to the experiment's restitution,
  friction, substeps, sweep counts, body layout or contact budgets.
  Without this option the ordinary stock behavior remains the default.
  Do not use the absence of the load option to compare R9 to R4B.

The same execution switch in CMake is
`-DVOXICS_PRP02_FIXED_WORK=ON` (OFF by default). Configure the whole
library consistently. The correctness script takes the corresponding
environment variable. This switch does not fork the state hash domain.
The ordinary and fixed builds must agree at *every* tick for each
physical setting.

## What changed

* [Collision](prp02-preflight-collision.md): reuse identical samples
  and reduce repeated field work inside a pair. The public query
  still has to honor the original contract.
* [History](prp02-preflight-history.md): ordered transient slots,
  per-query ranges, pair-local feature sort and a merge of carried
  and freshly solved impulses. Persistent snapshots are unchanged.
* [Velocity](prp02-preflight-velocity.md): for contact-block policies,
  hoist invariant geometry across sweeps, not changing relative speeds
  or Coulomb limits. Only dynamically independent components can run
  concurrently. Use staged motion and check failed mass guards in
  original row order before publishing a parallel response.
* [Assembly](prp02-preflight-assembly.md): those pieces passed a
  one-substep-at-a-time differential replay. Full live correctness,
  shared support and wake behavior and the speed target are separate
  questions, not determined by that comparison.

## Verification commands

Run at the frozen R9 revision with new output labels on clean trees.
Do not compare timings from simultaneous processes. Use a separate
checkout of `530ae797759b47872b5cb9b6b9953b3d67354b69` to reproduce
the original R4B baseline with the same compiler and Make flags,
omitting `--research-fixed-work`.

~~~sh
set -e
make -j2
make test
make -j2 research-policy-check
bash scripts/run_research_correctness.sh build/research-original
VOXICS_PRP02_FIXED_WORK=ON bash scripts/run_research_correctness.sh build/research-fixed
python3 scripts/run_cycle5_column.py --label r9-column --research-fixed-work --research-load-horizon
for n in 1 2 4 8; do
  rc=0
  python3 scripts/run_gate.py --label "r9-gate-$n" --research-fixed-work --research-load-horizon --threads "$n" || rc=$?
  test "$rc" = 0 || test "$rc" = 1
done
~~~

The full gate returns 1 on a normal failed qualification; that is a
**failure**, not a skipped measurement. Inspect the JSON gate, its
per-tick CSV and both peak files, not just process completion.
A missing, changed or misnamed observer is an evidence problem and
must be resolved before interpreting physics. For a reusable
workspace, give each additional run a fresh label.

## Measurement contract

The runners check the linked World's policy without stepping the
simulation, retain the object and executable digests, and compare the
observer's JSON to that policy. The default recipe is recorded, not
inferred from machine code. Separate CSV columns describe fixed-work
history and velocity capacities when enabled. The dispatch capacity
is counted independently in the block metrics. Named peaks are
conservative sums of different maxima, not total heap usage.

The 4.5 ms ceiling is **strict** and applies to the worst complete
physics tick, never the median and never the oracle clock. The old
physics_ms timer was sampled before returning from World::step.
The new observer adds step_return_ms in load-horizon runs to capture
caller-visible return costs as well. That independent stopwatch stops
before state hashing, SAT, body inspection or CSV emission. Keep
the historical physics_ms grade visible; a slower return cannot
rescue a failed tick and can veto a timing success.
