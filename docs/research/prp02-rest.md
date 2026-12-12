# PRP-02 R3A: reject dense preconditioning as a blanket rest fix

**The impact method is not a viable general support method.** On the
six-body window it removed the positive velocity work but left a net
mechanical gain after ordinary position correction. It cost about
12 ms per call on this shared sandbox *for one such component*, before
counting the other three substeps or other pieces. Use a separate approach
for rest. No World states, rules or pass limits changed in this audit.

## Same inputs, different questions

Use the [252 stock substeps](prp02-static-support.md) from 116.0 to
136.3. At each one, reconstruct the original cached free-motion solve
exactly, not a solve starting with the answer. Request one [bounded native
seed](prp02-native.md) on **all** retained rows of that isolated column.
Independently check the solved impulses and velocities; keep stock for the
comparison. This is deliberately the expensive version. Neither branch
changes the next input. No body is put to sleep.

For both velocities independently integrate and apply the **same two
native position sweeps** using original stored local anchors on the new
poses. Verify stock velocities, integrated states, both corrected poses
and stock impulses with exact comparisons. Check the static-floor rise
two ways: gravitational work of floor-only position increments and net
mass-weighted translation after both sweeps (agreement <1e−9 J).
Recompute occupied SAT and floor intrusion independently on each projection.
The ledger is the [fixed-pose identity](gate1-column-work.md)
D + integrated spin remap + position spin change + lift. No previous
position answer was reused as the new one.

| Isolated column | Accepted / 84 | Σ D, stock → native (J) | Σ lift (J) | Σ whole (J) | Steps gaining mechanical energy¹ | Over either speed threshold² |
|---|---:|---:|---:|---:|---:|---:|
| Six / 25 | 65 | −0.192 → −3.042 | 3.876 → 3.756 | **+3.684 → +0.714** | 51 → 35 | 15 → 6 |
| Five / 25 | 57 | −7.596 → −2.576 | 0 → 0 | −7.596 → −2.576 | 12 → 0 | 1 → 1 |
| Peer six / 3 | 50 | −7.746 → −6.247 | 2.587 → 2.162 | −5.159 → −4.085 | 23 → 5 | 35 → 19 |

All columns after the acceptance count compare **only matched accepted
inputs**, not a trajectory or a full horizon with silent fallbacks.
The remaining **80** exhausted 48 proximal stages. A larger-budget
Python reference converged on all 252. Largest absolute native/reference
velocity component difference on accepted inputs below 4.8e−9.
¹ Above 1e−9 J. No accepted response had positive D above that bound.
² At least one body at or above 0.05 m/s or 0.05 rad/s, before
integration. This is not the separate end-of-tick sleep test.

* Among the eight six-body substeps at 132–133, all accepted,
  Σ D +1.404 → −0.377 J, Σ whole +1.750 → −0.059 J. Speed excursions
  3 → 0. The larger window rules out calling that a general fix.
* There were **two new positive whole steps** in the six and 27 increases
  in lift. Its worst accepted SAT rose 1.90958 → 1.91054 mm and worst
  floor intrusion 1.69459 → 1.69696 mm. Neither approaches the 25 mm
  ceiling. The static tests found a cheap all-stick witness only once
  on this stack. Even the native reference drove all speeds below
  1e−8 on only three of the 65 accepted inputs.
* Example: at 119.2 the stock incoming motion *can* be stopped by
  admissible contacts. The new response drives the fastest body below
  1e−12 m/s. But the floor already overlaps by 1.623 mm. It rises by
  +0.10140 J in the correction stage, more than the −0.05771 J removed
  in D. This is correction of pre-existing intrusion, not velocity
  injection by the static impulse.
* On the earlier six-body stock prefix 34–115, **315/328** substeps had
  four closed zero-target contacts per interface. Of these, 70 were
  below both incoming speed limits, 14 had retained floor depth at most
  the 1.5 mm slop, **none had both**. Six had every retained contact
  within slop. The two controls had respectively 11 and 61 combining
  quiet with floor-in-slop. Being quiet doesn't guarantee a good time
  for a general intervention.
* Timings over 84 calls per fixture followed by three warm repetitions
  per case, solver kernel only (including budget failures). Median/P99/
  maximum across 252 warm calls per fixture: six 12.092/20.592/21.423 ms;
  five 9.178/14.402/16.230 ms; peer 15.434/21.853/22.969 ms.
  Release and ASan/UBSan numerical outputs matched. Kernel timing is not
  a World benchmark. Do not use a dense rest solve on every patch.

## Reproduce

After [R1](prp02-static-support.md#reproduce) and
[R2F](prp02-native.md#reproduction), using their original base World
and compilers:

```sh
f=reports/gate1-columns; d=build/prp-sleep
python3 "$f/support_probe.py" > "$d/support.cpp"
c++ -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  "$d/support.cpp" "$f/observe.cpp" build/peak/libvoxics.a -pthread -o "$d/support"
for name in stack five peer; do
  "$d/support" "$name" 4 > "$d/$name-rest.trace" 2> "$d/$name-rest.taps" || exit 1
  cmp "$d/$name-4.trace" "$d/$name-rest.trace" || exit 1
done
c++ -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  -Wall -Wextra -Wpedantic "$f/support_pose.cpp" build/peak/libvoxics.a -pthread -o "$d/pose"
OPENBLAS_NUM_THREADS=1 ASAN_OPTIONS=detect_leaks=0 python3 "$f/support_rest.py" \
  "$d" build/peak/native "$d/pose" --audit "$d/rest2.json" --checked build/peak/native_check \
  --timings "$d/rest2_times.json" --repeat 4 > "$d/rest2_result.json"
sha256sum "$d"/rest2*.json
```

[Summary](../../reports/prp02/rest.json)
`360d53d9d78fdf1cdb7d561795c05d2ca9906a4efe8e91e9c0bba836c8aab20e`;
table `39d01d45aebb8ab11755c20f6160c24086eb01b9ef1b60c2f40bf78b8ac35bad`.
A second run without warm or sanitizer checks reproduced both. Timing
file (not deterministic)
`1c9fcffb1a2d01f5fd65f0720ce339f23d33fde64d2901591cb7809daf58fc18`.
