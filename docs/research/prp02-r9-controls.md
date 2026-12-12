# R9.3 | Try to break the result, not the clock

**The fixed build preserves the good results *and the failures*.** The
additional pile layouts from [R6F](prp02-transfer-seeds.md) are
known regression tests here, not a new independent sample. Five of eight
pass the physical requirements with R4B, zero with stock. No implication
of a full-building or timing pass. All measurements here are from the
same frozen engine code as the [primary matrix](prp02-r9.md); controls intentionally
overlapped other correctness tasks.

[Checksummed controls](../../reports/prp02/r9-controls.json) ·
[Six peak snapshots](../../reports/prp02/r9-peaks) ·
[Offline geometry](../../reports/prp02/r9-peaks.json) ·
[Sanitizer check](../../reports/prp02/r9-safety.json)

## What we tested

* **State observer.** An additional four-worker R4B observer runs the full
  216 for 360 ticks on ordinary (O) and fixed (F). Both agree with the
  gate's state hashes, counts and contact-block events each tick. The
  ordinary capture matches the prior R4B trace hash. O/F match in physical
  output and semantic dispatch, not scheduling counters. Both reproduce
  the smaller stack, peak and peer projections, including their caches.
* **No sleeping.** Four workers with the prior baseline, O and F: all 216
  stay awake for all 360 steps as required. All recorded physical observations
  agree. Over ticks 301–360 the maxima are 4.970 mm/s, 0.011664 rad/s,
  1.960 mm occupied overlap and 1.521 mm floor intrusion. All 8,622 slow
  trials accepted **in that final second**. The whole run accepted
  43,591 of 43,612. This is small residual motion, **not**
  exact rest or proof against long-term drift. Initial/reset, replay and
  peak evidence are checked too.
* **Transfer.** Eight fixed seeds × two physical choices × O/F at eight
  workers, plus the prespecified worst-overlap case at four (36 runs).
  The initial state and all 360 hashes per run reproduce their corresponding
  archived R6F trajectory digest. Simultaneously require O/F agreement in
  per-tick physical records, peaks and counts. Change one bit at time
  0, 34, 300 or 360 separately: all 144 corruptions rejected. No new
  motion, discovery, correction, finite-state, tunneling, replay or
  reset failure. Forecast exceedances are still nonzero.

| i | Seed | R4B asleep: 300 → 360 | R4B peak SAT (mm) | Fails |
|---:|---:|---:|---:|---|
| 0 | 3878260103 | 216 → 216 | 21.149235 | — |
| 1 | 2715700530 | 216 → 216 | 25.217914 | Overlap |
| 2 | 2926710795 | 216 → 216 | 23.531043 | — |
| 3 | 4175334140 | 216 → 216 | 22.252652 | — |
| 4 | 3099365970 | 198 → 192 | 18.047710 | Sleep |
| 5 | 2069160437 | 216 → 216 | 24.988676 | — |
| 6 | 3023252430 | 216 → 216 | 19.463954 | — |
| 7 | 3198647345 | 198 → 198 | 20.145602 | Sleep |

“Fails” here covers only the physical checks; not measuring speed in
these processes. The same seven SAT passes for stock and R4B. Stock
case 6 sleeps too late. The mandatory layout, not one of these eight,
still passes the physical checks with R4B, not with stock.

## Reopen the geometry without the original machine

[Independent Python](../../reports/gate1-columns/fixed_corner.py)
takes each dynamic body's center of mass and quaternion, reconstructs
the eight world corners of **every occupied cube**, and projects each
cube pair on both sets of face axes and the nonzero cross-product axes.
Use the shorter separating translation, not intersection length. Check
the worst minimum against the archived depth at 5e-12 m. For the floor,
check the lowest actual occupied corner. Both original modes plus 16
additional seed/mode pairs were checked. A saved pair alone cannot
locate the peak across the rest of the scene or between ticks.

The archive includes the mandatory R4B peaks, the i=1 failure and
i=5 near pass. Checks include a reversed pair, displacement to clear,
lifting above the floor, known coincidence, threshold, excess, clearance
and containment. Independently adding 0.05 mm to either stored depth
without moving the bodies is rejected in all six cases.

Also use the repository's C++ generator for fresh, base-margin static
queries. An initial byte comparison failed: the fixed policy changes
the number of field probes. We kept both raw output digests and counts
and compared every other printed byte, replacing **only** the decimal
`sdf_queries` value on the SAT case line. No altered contact, normal,
separation, geometry or witness output. This is not a reconstruction of
historical contact selection, impulses or the original trajectory.
The three ordinary → fixed counts are 1,903 → 1,567 (original),
1,988 → 1,645 (i=1), and 2,008 → 1,624 (i=5).

~~~sh
# Repository root, Python and NumPy. First command requires no engine build.
export OPENBLAS_NUM_THREADS=1
python3 reports/gate1-columns/fixed_snapshot.py
# Also reproduce C++ fields and receipt; use a fresh output directory.
make -j2 && make -j2 research-fixed
python3 reports/gate1-columns/fixed_snapshot.py --cpp build/peak-check
~~~

## Reproduce full challenges

First use [prerequisites](prp02-fixed-prereq.md) and the
[serial primary queue](prp02-r9.md#reproduce) to build and capture the
same commands from a clean source tree. Don't run the performance
matrix concurrently with these controls. Use new output paths.

~~~sh
set -e
export OPENBLAS_NUM_THREADS=1
f=reports/gate1-columns
d=build/r9
for mode in ordinary fixed; do
  "$d/observe-$mode" full 4 --research-load-horizon >"$d/reduced-$mode/full-4.trace"
done
python3 "$f/fixed_runs.py" awake build/r9-awake ../voxics-pre8
python3 "$f/fixed_runs.py" transfer build/r9-transfer ../voxics-pre8
python3 "$f/fixed_controls.py" build/r9-matrix "$d" build/r9-awake build/r9-transfer
bash "$f/fixed_sanitize.sh"
python3 "$f/fixed_safety.py" "$d/san/checked" build/r9-matrix
~~~

The full four-worker F run with R4B under address and undefined-behavior
sanitizers and checked library assertions produced no diagnostic.
Same initial and 360 replay hashes, same peak files, same deterministic
per-tick fields **including work and capacity**, same summary excluding
elapsed time, derived timing results and process RSS. Exit 1 reflects
failed timing. This extra comparison is not a performance test. Leak
checking is unavailable here: an initial policy probe stopped before
running a World; the script explicitly disables LeakSanitizer for the
probe and benchmark. No claim about leaks or unexercised inputs.

The original controls were collected at the same engine tree, with
different local commit IDs for successive documentation and script
commits. Source, binary and raw artifact hashes identify that run.
Fresh timings, compiler paths and log hashes are not expected to match.
