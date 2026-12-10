# Frozen acceptance: four coexisting abstract voxel puzzle modules

Base `605f5002cf2e3833960eee155fdc1b2d4d4d91e8`. Reuse the last
native automatic-release/debris toy fixture as four separated modules
on one stock plane in one native World. This is a correctness/work
audit, not a new scenario format, solver, GPU benchmark, performance
gate, or real-world structure/demolition model.

- Nominal X placements 0, 4, 8, and 12, with ample separation:
  per-module transformed body bounds must stay inside the disjoint
  interval `[origin−1.25, origin+2.25]`. Each uses the existing 22-cell
  supported token, one loose receiver and one distant loose witness.
  Receiver placement is aligned except for the existing lateral-offset
  miss. Both loose bodies must be sleeping after 60 warm stock steps.
- After warm-up, run 300 fixed steps, through world tick 360. Issue
  one authored A edit per module at source boundaries **72, 80, 88, 96**
  in this order: aligned hit, offset miss, stronger aligned hold, aligned
  hit. A itself releases no body. Oracle: A=4, B=8 initially, B=12 after
  edit. Only weak modules have B capacity 9 and receive an automatic
  B release on that boundary; the stronger capacity 13 holds.
- Compare to four independent single-module worlds at precisely their
  corresponding *absolute* placement, same plane, input and tick.
  Ignore native ordinal body IDs across worlds by assigning source,
  receiver, witness and cargo roles (and normalize emitted release
  identity to a count). Require exact per-role state bits for graph
  readings/decisions, packed-map state/revision, position/orientation,
  linear/angular velocity, sleep timer and sleep flags each measured
  tick. Global reset and 1-vs-4 worker replays compare the actual
  whole-world hashes and work counters, not projected substitutes.
- Require all witnesses, the miss receiver, and the stronger receiver
  to stay exactly in their warmed sleeping poses, with unchanged masks.
  Both aligned receivers must wake through native dynamic contact and
  both paired bodies must settle again; only the offset falls to the
  floor and only the stronger case never produces a loose token.
  All dynamic bodies must be asleep with exact poses for ticks 301–360.
  Independent voxel SAT overlap and ground-corner magnitude stay
  under .025 preset units. Bounded resident bodies: 13 at baseline,
  16 at finish. At least one native frame must register two genuinely
  distinct positive impulse-bearing dynamic pairs (overlapping the
  two aligned contact episodes).
- Absolute counts: 300 native World steps, four authored edits, three
  native automatic release decisions, and 1,200 graph inspections
  plus three native stepping-wrapper inspections. Match the four
  reference worlds' summed unique positive dynamic impulse pairs,
  narrowphase pair calls and wakes, per measured tick; combined peak
  dynamic contact pairs (a substep maximum) must be between max
  singleton and sum of singleton maxima. Record observed counts and
  limits, not wall-clock speed or frame-rate implications.

The current native public structural step always advances the whole
World. The harness may inspect all graphs read-only before each
boundary, call that unchanged wrapper for the lone overloaded module,
and otherwise call the stock native step once. It may not directly
remove B or splice worlds. Separately diagnose two simultaneous
overloaded sources on one boundary: inspect both, demonstrate why
calling the wrapper twice cannot realize simultaneous native decisions
without advancing twice, and preserve the unchanged native API rather
than quietly serializing the competing sources. This is a current
integration limit; it is not part of the staggered proof's passing
scope.
