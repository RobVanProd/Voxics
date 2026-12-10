# Automatic support release into native debris

An existing toy support puzzle and the stock native debris solver now
pass an end-to-end test in the same running world. The
[frozen protocol](structural-debris-protocol.md) is abstract game
geometry; this is not a new engine subsystem, a playable scene, or
a real structural/demolition model.

1. The native receiver and distant witness are both already asleep at
   tick 60. The suspended 12-cell token is held with loads **4 + 8**.
2. The sole authored edit removes A at world boundary **72**, changing
   22 to 21 static cells and releasing **nothing**. It does not wake
   either loose prop.
3. The structural solver sees **12** on B, above the weak capacity
   **9**. It opens B in that native step. Frame **73** contains the
   retained 8-cell source plus the intact 12-cell falling token. The
   first six released frames match the gravity-only oracle; there is no
   early contact or artificially triggered wake.
4. At tick **138** in the aligned run, native dynamic contact, a
   positive impulse, and the sleeping receiver's wake are recorded
   separately. There are **31** impulse-bearing ticks. Both bodies
   are asleep from tick **168** and their last 60 poses are exact.

| Matched control | Structural result | Native debris result |
|---|---|---|
| Receiver shifted sideways | Same authored edit, graph tape and automatic release | No dynamic contact or impulse. The receiver remains asleep at its exact original pose; the falling token comes to rest on the ground at tick 186. |
| Stronger B (13), receiver aligned | Same A edit and B load of 12; B holds | No falling token and no dynamic contact or impulse. The receiver never moves or wakes. |

The unrelated witness remains sleeping at its initial pose with the
same voxel payload throughout all three runs. In the aligned run the
receiver reaches a max measured speed of **0.0017532 preset units/s**.
Independent voxel SAT measures at most **0.208 mm** overlap at the
display scale, and the final token/receiver interface is within
**0.214 mm**. The miss lands within **0.249 mm** of the plane at that
scale. This is intended as transfer/settling evidence, **not** a tuned
permanent rearrangement claim. The earlier rejected pile rearrangement
test remains rejected.

Each scenario compares all **300 native steps** over exact reset and at
**1 and 4** total workers. Decisions, receipts, dynamic contact/impulse
and wake counters, and state hashes match. The aligned and miss cases
also compare their exact structural graph tapes to distinguish the
physical interaction from a change in the release logic.

## Run or visualize the receipt

```sh
bash scripts/run_research_correctness.sh
build/research-correctness/test_structural_debris steps.csv poses.csv masks.csv events.csv
```

Receipts contain the native source boundary, post-step world tick,
actual poses and quaternion `[w,x,y,z]`, material-packed voxel masks,
and separate authored/automatic/contact/impulse/sleep events. Initial
geometry is at tick 60; root mask changes on `authored-A` at tick 72
and `auto-retained` at tick 73. The `auto-release` mask is the new
native body at tick 73. Its poses thereafter come from stock physics.
The root, receiver, witness and released IDs are 1, 2, 3 and 4,
respectively. Draw positions from the grid origin, not COM.
