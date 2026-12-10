# Frozen integration acceptance: automatic toy release into native debris

Base `de4ba2e8c7f43e807f88f9a061860de5cf449d5a`. Exercise the
unchanged optional support graph, native voxel handoff, and dynamic
contact in one world. Abstract game tokens only. No new solver,
contact rules, virtual force/blast, scene format, or UI. Do not
reuse this as a rearrangement qualification; a stable stack is valid.

- Reuse the 22-cell `toy-support-v1` source, with normalized gravity
  magnitude 1. The 12-cell token starts held by two paths. Warm
  the native world and photograph masks after tick 60. An already
  loose 6x3x5-voxel receiver and a distant 3x2x3 witness must both be
  sleeping before the experiment begins. The receiver center is
  aligned with the held token in X/Z, or translated +1.1 toy spatial
  units in X. The offset is the only geometric change in the miss.
  The witness occupies a separate lane and is present in all worlds.
- Same scalar oracle as the existing support checkpoint: normalized
  A=4 and B=8 with both paths. At world boundary 72, issue **one**
  direct native A edit; count 22→21 and verify that it creates no
  body. B sees load 12. Only native toy structural analysis breaks
  B when capacity is 9, leaving an 8-cell rooted source and spawning
  an intact 12-cell dynamic token at world tick 73. Capacity 13 in
  the stronger, aligned control is the only rule difference and
  retains 21/zero dynamic fragments. No other live edits are issued.
- Require the first six released native steps to match the independent
  semi-implicit gravity-only position and velocity oracle; no contact
  or edit-induced receiver wake in this window. In the aligned
  release, later native contact between the two involved dynamic
  bodies must register a positive dynamic impulse and wake the
  sleeping receiver, with observed receiver speed > 0.00001 toy
  units/s. The witness cannot move, wake or change mask. In both
  miss and stronger controls the receiver must remain bit-identical
  in pose/mask and asleep, with zero native dynamic contact or
  positive impulse. Both releases must have exactly the same
  structural graph/load/decision history.
- Check finite native state, exact persistent packed occupancy and
  one independent voxel-overlap/ground corner observation (25 mm
  thresholds at the preset display scale). The final aligned fragment
  rests on the receiver within .02 toy spatial units interface gap.
  The miss rests on the plane within the same bound. Do not require a
  permanent horizontal displacement threshold. All moving bodies must
  stay asleep at the exact same poses for the final 60 measured ticks
  (world ticks 301–360). The native witness is unaffected at every tick.
- Require exact native snapshots across reset/1-vs-4 worker replay
  for each scene, matching graph decisions, receipts and physics
  counters. Preserve separate receipt stages for authored edit,
  solver release, receiver contact/positive impulse and native sleep.
  Export actual masks and positions for any later debug visualization.
  Default builds and prior tests/acceptance must remain unchanged.
