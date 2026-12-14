# How the Mill commits a large release, and what it costs

Written for the UGE exchange (Rob, 2026-12-14). Each item is marked as one
of:
* **code**: read from source at `06ffb34`;
* **measured**: from a run on this host;
* **inferred**: neither of the above.

Host: 4 vCPU Xeon at 2.3 GHz, GCC 13.3. Runs are headless
`mill_bench --bench --headless --demo --frames 2220`, with 3 draw and
2 physics workers. Each configuration was run once, except default (twice).
The frames include CPU rendering but no presentation or GPU.

## One-step release, never spread

* **Breaking (code).** Bond failure is spread over time by its own
  physics. Each step, `Support::advance` adds `dt * 6 * (tension - 1)` of
  damage to every over-stressed link and breaks the link at damage 1. Damage
  is part of the hashed state.
* **Releasing (code).** A break sets `rebalance`. The next step's
  `Support::connect` then walks the patch graph from the grounded patches
  (`unsupported`) and releases every unsupported group in that one step,
  whatever its size.
  * Groups under 560 cells become chips; larger groups become rigid bodies.
  * No material is ever left hanging between a detected loss of support and
    its release.
* **Granularity (code; counts measured).** Connectivity runs over patches,
  not cells: 1554 free patches at the start for 348,751 cells, 794 after
  the largest release. (Correction, 2026-12-14: these counts are free
  patches only. Another 71 grounded patches make 1,625 in all at the
  start; see [mill-support-cost.md](mill-support-cost.md).)
  * A released patch hands over its whole cell list and subtracts the tile
    intersections it precomputed (`patch.cover`), with no per-cell flood.
  * For releases of at least 4096 cells, with more than one worker, the
    remaining graph's load solve (`balance`) runs in parallel with building
    the released piece (`separate`).
* **Speculative preparation (code).** At the end of a step in which bonds
  failed, `Engine::prepareRelease` asks the support graph to predict the
  next step's release from this step's state (`Support::propose`; only for
  at least 32,768 cells). It then builds skins for groups of at least
  8192 cells in parallel. It runs only with at least two physics workers.
  * At commit, `refresh` reuses a prepared skin only if the member's cell
    list is identical and every owner matches; otherwise it builds cold.
  * A user edit discards the plan.
  * The world state does not depend on the preparation. The state hash is
    978272044109666142 at tick 2220 with and without `--no-prepare`
    (**measured**), and `test_mill` asserts prepared and cold hashes are
    equal.

## Cost of the largest release (measured)

Tick 1616 of the demonstration take moves 92,746 cells (89,376 shed from
the standing structure into one body). It rebuilds 132,383 cells, 2027
collision boxes and 9057 draw panels.

| Run | Frame at 1615 | Physics at 1615 | Frame at 1616 | Physics at 1616 | Ownership at 1616 | Ready at 1616 |
|---|---:|---:|---:|---:|---:|---:|
| Default, run 1 | 7.57 | 7.44 | 6.95 | 4.03 | 1.33 | 2.83 |
| Default, run 2 | 8.43 | 8.26 | 8.01 | 7.35 | 1.43 | 3.43 |
| `--no-prepare` | 5.26 | 3.91 | 9.38 | 6.23 | 2.20 | 5.00 |

All values are in milliseconds.

* **Preparation moves work, not removes it.** It moves roughly 3.5 to
  4.4 ms of physics time into tick 1615 and takes about 1.6 to 2.2 ms off
  the commit at 1616. Inferred from the per-tick physics difference; the
  bench does not log `prepare_ms` separately.
* **The release tick is not the worst frame of the take.** The worst
  frames are 10.4 to 12.5 ms at ticks 1722 to 1775. They come from the
  physics of rubble contact after the collapse (collision and solve), not
  from structure or ownership. No frame exceeded 16.67 ms in any run.

## Fixed-latency publication (code)

There is no general "publish solver results k steps late" facility. These
fixed one-step lags exist, and all are deterministic because their payload
is hashed state and the commit tick never depends on wall-clock time:

1. **Contact results.** Impulse, load and impact energy from step N's
   rigid solve (`Body::shock`, `load`, `fulcrum`) are consumed by
   `Engine::damage` at the start of step N+1.
2. **Bond failure.** A break in step N's `Support::advance` is released
   by step N+1's `connect`. The support solve is reused across steps until
   the topology changes.
3. **Rendering.** Rendering overlaps integration through `Publication`: a
   published frame carries step N's material and the poses from which
   integration starts (`poseTick = tick - 1`). The renderer may project
   chips and surfaces before collision indexing finishes, behind explicit
   barriers. `test_mill` asserts that 1-worker and 4-worker hashes match on
   every tick.

## For a fixed-latency design (inferred)

A result computed from the state at step N and committed at step N+k stays
deterministic if:
* its inputs are a pure function of hashed state at step N;
* the commit happens at step N+k unconditionally, waiting if the work is
  late;
* nothing between N and N+k reads it.

The physical cost is that whatever the result releases stays in place for
k steps. This repository avoids that cost by never deferring the
topological release, only the derived products, and those only
speculatively with exact validation.
