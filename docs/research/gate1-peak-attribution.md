# Gate 1: the peak moves to a different patch during integration

**137/173, tick 34, substep 3 (zero-based):** the deepest occupied pair
at discovery was not the pair that broke 25 mm. The incoming patch had
already produced five distinct near contacts, all closing too fast. None
survived reduction. The exact edge crossing also escaped sampling. Neither
effect alone describes this failure.

In the [97/133 diagnostic](gate1-witness-attribution.md) the limiting cells
and axis family stayed fixed, and the deepest transported raw and retained
rows agreed. Here they diverge by **24.628 mm**. This is a read-only
reproduction of a strict failure, not evidence that a different selection
alone would prevent it.

## When the peak forms

Original ten-body replay, mm. Positive is penetration. Independent SAT is
the maximum over occupied pairs of the minimum signed overlap over the 15
box axes. A negative score identifies separation, not Euclidean distance.
The last two columns use the original discovery normals, local anchors and
separation offsets transported with the native poses. No omitted row acts.

| 34.3 pose | SAT | SAT of eventual winning cells | All admitted rows, max | Four retained, max |
|---|---:|---:|---:|---:|
| Discovery B | 0.130485 | −0.638567 | 0.047178 | 0.047178 |
| Integrated I | 26.954088 | 26.954088 | 24.613042 | −0.285941 |
| Sweep 1 P | 26.909487 | 26.909487 | 24.625209 | −0.128028 |
| Sweep 2 Q | 26.870541 | 26.870541 | 24.637734 | 0.009386 |

At B, (0,4,1)/(0,0,1) wins. At I through Q, (3,4,4)/(3,0,4)
wins. Both crossings use A.X × B.Z; the *eventual* pair at B was separated
on A.Z × B.X. Even the runner-up at Q reaches only 24.629000 mm.
The 25 mm breach is already present at I. No direct 137/173 position
correction was active in any of the four substeps. Other corrections
**reduce** final-substep SAT by 0.083547 mm. At 34.0–34.2 the deepest
transported admitted and retained depths match at every sampled stage.

* **Generation:** Of 88 forward and 91 reverse proposals at B, the nearest
  to the B winner's exposed edge-interior points miss by 20.681 and
  27.570 mm. Compare those same B proposals to the material points winning
  at Q: nearest distances 23.692 and 17.225 mm. These are local point
  distances, not errors in depth. No new discovery at Q is implied.
  Even transporting *every* admitted anchor under the actual motion
  would not measure the breach.
* **Reduction:** 143 admitted, 96 distinct, all in the −Y bucket. Nineteen
  penetrating rows compete before the 77 positive-gap rows. The four
  supports fill with penetrating rows; there is no history replacement.
  Five distinct rows have both anchors in the eventual winning closed
  voxel boxes (shared boundaries included). All five are positive-gap.
  The [priority rule](../../src/manifold.cpp) leaves no slot for them.
* **Velocity:** At B, **77/77** positive-gap rows have normal speed below
  the stock speculative target `−gap/h`, with `h=1/240 s`. All 77 are
  still below it after the ordinary four velocity sweeps. These are
  comparisons, not 77 violated *applied* constraints. The four retained
  rows share 201.809402 N·s normal impulse and all end nonclosing
  (minimum +0.000968 m/s). This does not assert complementarity.
  Feature 1326 on the incoming patch starts 0.760366 mm apart. Target
  −0.182488 m/s; measured −6.090934 before, −5.987644 after (translation
  −2.887103, rotation −3.100542). Its transported depth at I is 23.918045 mm.
* **Travel:** At 34.3 total recorded paths including correction fit their
  per-body discovery allocations: 11.604/13.327 and 31.167/32.884 mm.
  This was **not** true at 34.1 in either replay, or for 173 at 34.2 in
  the control. Earlier envelope excursions are not ruled out as contributors.

## Why the neighboring column matters

The [ten- and five-body fixtures](gate1-column-repro.md) match on their
common bodies through 30 and the first three substeps of 31. At 31.3 the
ten-body 59/65 side link first takes 26.031655 N·s. In that velocity solve
29, 65, 101 and 137 diverge from the five-body control. Body 173 first
differs at 34.1. This does not show the side reaction was incorrect.

The five-body control also loses the incoming patch. Ten of 95 unique
rows penetrate at B; four survive. Five distinct positive-gap rows on
the eventual winning cells are omitted and below target before and after
the solve. Here the winner switches from 0.321714 mm to a **face** contact
at (4,4,3)/(4,0,2), A.Y, 22.291233 mm at I and **22.103457 mm** at Q.
The limiting B-body corner was a source at discovery. Its omitted feature
9223372036854776544 transports to 22.111909 mm at Q. The four retained
rows reach only 0.296922 mm. Losing closing coverage does not by itself
predict a strict breach.

**Decision:** keep separate regression tests for exposed-edge accuracy
(97/133) and incoming-patch coverage (137/173). Do not spend a physical
attempt just changing a tie-break: even without the four-point bucket
limit, 19 penetrating rows exceed eight total slots and strict priority
still excludes all five incoming witnesses. This does **not** prove other
supports could not restrain that motion indirectly. The lowest-risk next
question is whether the permitted penetrating geometry can bound motion
at the incoming patch at all, using the two frozen records before any
runtime change. Keep independent occupied SAT authoritative; do not
retune sleep, lift or the cap on this evidence.

## Reproduce from the repository root

GCC 14.2, Python 3.12 and NumPy 2.3.5. No extra solver or 216-body run.
The first executable is stock plus trace writes; it uses the original
material, geometry, timing and cache. The second never steps. It queries
only the saved discovery poses with reconstructed travel and preceding
history, **after** all stepping processes have exited. The proposal tap
records entry to `emit`, not every internal search probe.

```sh
d=build/peak
f=reports/gate1-columns
cmake -S . -B "$d" -DCMAKE_BUILD_TYPE=Release
cmake --build "$d" --target voxics -j2
python3 "$f/peak_copy.py" > "$d/peak_world.cpp"
python3 "$f/witness_copy.py" --sources > "$d/peak_sources.cpp"
flags='-I. -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off'
c++ $flags "$d/peak_world.cpp" "$f/observe.cpp" "$d/libvoxics.a" -pthread -o "$d/probe"
c++ $flags "$f/peak_geometry.cpp" "$d/peak_sources.cpp" "$d/libvoxics.a" -pthread -o "$d/geometry"
OPENBLAS_NUM_THREADS=1 python3 "$f/peak_ledger.py" "$d/probe" "$d/geometry"
```

Exit 0 means the **failure** and control were reproduced. Both compact
traces match the uninstrumented recordings, resets and 1/4 workers.
Ten-body projection matches the archived full-run digest; the original
tick-34 state hash is 3181779490748338551, not a compact World hash.
All 24 tapped substeps replay stock velocities and impulses bit-for-bit.
External selection, anchors, normals, separations, after-pair speeds and
I/P retained transport match the native rows exactly. The independent
SAT calculation compares against the two original Q depths within 1e−12 m.
Use optional `--detail NEW_FILE` for the admitted rows, proposals, paths
and geometric witnesses. Hashes below are for this environment, with
Release and ASan/UBSan (leak detection disabled) byte-identical.

* Summary SHA-256: `08213f0a5f0d7002b1e7fbfb3765ba7ca2999b239737a6003c2aeb1555f1accd`
* Detail SHA-256: `82af84d45fa59093bb2a76f1681859fee0807120180a7d02624e1d90f78b3930`
