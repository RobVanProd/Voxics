# Why one native slab token is still awake

This is a **measurement result, not a solver change**. The original
[headless checkpoint](batch-checkpoint.md) continues to return its
contact-only status for the larger fixtures at tick 600. No padding,
gravity, restitution, sleep threshold, timeline or production policy
was changed. The investigation followed the [frozen observation
window](slab-sleep-diagnosis-protocol.md).

## What the native bodies do

Both larger variants have the same dynamic trajectories. Body **4**
sleeps at tick **215**, but body **5** is still moving at **600**.
During ticks **400–600**, body 5 had an independently supported
island on **201/201 ticks**. The only failing quiet gates were:

| Native gate | Failed ticks (of 201) |
| --- | ---: |
| Angular speed at or above 0.05 radians/second | **135** |
| Linear speed at or above 0.05 units/second | **8** |
| Correction rates, penetration, discovery motion envelope, unsupported island | **0** |

The maximum uninterrupted prior sleep timer was **0.167 s**, versus
**0.4 s** required. The fast angular oscillation is not a stale flag:
late angular speed reached **0.229 radians/s**, x traversed **15.62 mm**
peak-to-peak with **5.28 mm** net drift, and the height varied **2.01 mm**.
The independent transformed occupied-corner check found peak floor
overlap **0.133 mm** for body 5 over the full run; its actual late
floor clearance was only **-0.093 to -0.007 mm**. Its minimum separation
between world AABBs and other voxel pieces was **0.125** native length
units. Support came from the flat plane, not another dynamic piece.

The native plane normals are vertical and the stock restitution
target is zero. Impulses are real: body 5 had 544 retained positive
normal-impulse rows in the late window, with median **0.00598** in
native units. Total kinetic-plus-potential energy fell from
**0.75724 to 0.75144** through that window, with no positive frame
delta above 1e-10. Substep velocity solving likewise added no excess
kinetic energy relative to the observed gravity kick in that window.
This is slowly dissipating rocking/sliding, not numerical energy
growth, a floating object, or a quiet body mislabeled awake.

## Minimal reduction and a rejected trial

A single identical 12-voxel tall, narrow toy in a World containing
only an infinite plane reproduces each native slab child's *entire*
per-body trajectory exactly after translating the time origin.
The same toy at lateral **x=0** sleeps at local tick **195**;
at **x=5** it does not sleep by local tick **580**. Translating the
infinite plane's tangential origin with the x=5 body still does not
settle. The broad-footprint control does sleep, at local tick **192**.
The compact two-source checkpoint still sleeps at native tick **134**.

At local tick **154**, substep zero, the original near-origin and
offset cases first differ in their retained contact set. In local
feature numbers (without the orientation bit), the origin chooses
**56, 110, 162, 164**; the offset chooses **56, 164**. In the offset
case both chosen corners are on the same x edge. The origin retained
an opposite-edge row as well. The common separations are equal but
the impulse distribution has already changed. This is before removing
any body, changing thresholds, or selecting a delayed outcome.

The [one-variable scratch trial](slab-sleep-rank-trial-protocol.md)
ranks infinite-plane support using relative voxel-side corner offsets
instead of absolute world positions. It removes the tested
origin/offset difference in contact features, separations and
impulses, but it gives **both** tall props the same slower-settling
trajectory: now **neither** sleeps by the original cutoff. Compact and
broad-footprint controls still sleep. That is a useful causal result
about the ranking, **not** a settling fix, and was **not** shipped.
The runtime and replay Status 3 remain untouched.

A bounded next experiment could examine support coverage when all
higher-priority penetrating points lie on one edge and a speculative
opposite-edge point competes. The trace supports investigating that
allocation transition; it does not yet prove a safe replacement. Do
not fix this by turning off angular checks or increasing the timeout.

## Evidence and reproduce

    bash reports/slab-sleep-diagnosis/run.sh /tmp/voxics-slab-sleep 2,3,4,5

The runner writes full native frame, substep, contact and sleep-predicate
CSV plus a summary. Scratch-only observers do not modify the source
tree or default build. The observer reproduced all **580/580** published
frames in *each* larger case and **240/240** compact frames. All raw
observer CSVs are byte-identical across 1/4 workers and reversed
request order, and each run also compares a restored, non-observed
pass. The rejected shadow was deterministic across workers too; that
does not qualify it. See the [summary table](../reports/slab-sleep-diagnosis/summary.csv).
