# Settled mixed-shape rubble pile — rejected research fixture

**Not qualified.** The late impact demonstrably woke several previously
sleeping native voxel bodies, but the old pile did not materially rearrange
under the frozen test criterion. This is an experimental receipt, not a
new engine mode, passing regression, or structural solver.

## Reproduce the diagnostic

```sh
make build/settled_pile_diagnostic
./build/settled_pile_diagnostic pile-poses.csv pile-geometry.csv
# Expected at this checkpoint: exit 1 and a final rearrangement failure.
```

The source is [reports/settled-pile-rejected.cpp](../reports/settled-pile-rejected.cpp).
It is **not registered** in default Make or CMake/CTest tests. The output line
`PASS diagnostic only` means that the controls, state hashes and replay matched;
it does not qualify the late-hit fixture. The failure is preserved after all
control and replay runs rather than hidden by an early return.

The first two irregular pieces enter the shared floor world through two
ordinary live edits at tick 40. The third is released at tick 105. All three
prior pieces are naturally asleep, with identical poses from ticks 190–230
inclusive. Both possible late fragments already coexist in the initial scene.
The worlds and all contact/state stamps are identical until tick 230: the
only change is choosing the late piece above the pile versus its identical
offset twin. No fixed ramp, velocity injection, damping or solver changes.

To qualify, at least two prior pieces must wake through native contact, exceed
0.05 m/s horizontal speed, and come to rest more than 25 mm horizontally from
their own earlier resting pose. The hit also needs multiple positive dynamic
impulse pairs, the miss may not disturb the pile, sampled overlap and
floor intrusion must remain under 25 mm, and the final 90 ticks must hold
all debris poses exactly. The threshold was not revised after observing runs.

| Final diagnostic | Hit | Offset miss |
|---|---:|---:|
| Native ticks with positive dynamic impulse pairs | 142 | 0 |
| Peak positive dynamic pairs in one fixed tick | 3 | 0 |
| Previously asleep pieces woken by native contact | 3 (ticks 247, 247, 256) | 0 |
| Prior pieces meeting movement threshold | 0 of 3 | 0 of 3 |
| Final horizontal changes of the three prior pieces | 11.812 / 0.578 / 0.003 mm | 0 / 0 / 0 mm |
| Late piece first asleep (world tick) | 388 | 294 |
| Peak sampled dynamic voxel overlap | 0.833 mm | 0 |
| Peak sampled floor intrusion | 1.502 mm | 5.064 mm |

Both cases preserve native cell payloads and settle into a 90-tick exact
tail. Full 510-tick rollback/replays and all four cut-boundary stamps match
between one and four configured workers. This verifies persistence and
repeatability, not substantial rearrangement.

## Bounded design attempts

1. A late compact diamond bridged two broad recipients. All three old pieces
   woke, but the largest final horizontal change was 2.60 mm.
2. A late tilted bar could swing through the group via native floor contact.
   All three woke; largest final change 2.06 mm. This did not cure the
   rearrangement failure.
3. Two irregular shards with top overhangs and a late two-toothed piece made
   an off-footprint load possible. One old body was still in motion at the
   start of the required pre-impact hold, so the case was rejected early.
4. Smaller initial drops and slightly better balanced old shards corrected
   the premature tipping in attempt 3. The same acceptance criteria still
   rejected the small final shifts shown above.

The three geometry revisions are exhausted. At this point the evidence
does not establish a defect in the stock contact solver, an acceptable
late-rearrangement demonstration, a result for a general rubble pile, or a
change to the unchanged strict Gate 1 qualification.

Optional CSVs are native data. Poses contain body IDs, quaternions, grid
origins, velocities, contact metrics and sleep; geometry contains occupied
voxel masks before/after cuts and at each birth. For a pose reconstruction,
look up a body mask by case and ID, rotate each local cube by its row's
quaternion, then translate by its grid origin. The floor is analytic at
world y=0 and has no voxel rows.

The separate trace audit matched 508 pre-late body rows between arms and
found terminal orientation changes of 6.103°, 0.081°, and 0.002° in the hit;
all offset poses stayed exactly unchanged. The rejected hit rows match the
frozen physical candidate byte-for-byte. Pose CSV SHA-256:
`b694a8a7629c15142fb887f31e946c2cf6f0f7482d0c62bdda7b001613a7f560`.
Geometry CSV SHA-256:
`7c004ab6e933ece56ec4fd7e7a693506a5f261456cd9a8a120751dd5d4ce34c2`.
The existing suite passed **33/33** with its replay option enabled;
this rejected diagnostic was not in that inventory.
