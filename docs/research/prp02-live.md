# PRP-02 R4A: first live component results

**The six irregular pieces that stayed awake now settle and stay asleep,
in isolation.** In a separate reproduction, two colliding columns stay
under 25 mm occupied-voxel overlap through the original bad tick. This
is the first live feedback test of the combined candidate. The 216-body
fixture and the timing ceiling are different tests.

Freeze: [ecc3c7a](https://github.com/RobVanProd/Voxics/commit/ecc3c7a3f654c5daff97e857784f107aa95d7e6c),
tree `6758a23542af3078ac360b20261f6ee818f014f7`. No engine changes in
this report. [Protocol](../prp02-voxics-brief.md) · [ledger](prp02-log.md)
· [reduced receipt](../../reports/prp02/r4a-reduced.json) ·
[regular column](../../reports/prp02/r4a-column.json).

## What changed

Enable with `WorldConfig::research_contact_blocks`, or
`--research-contact-blocks` on the benchmark or column driver. It is
off by default and adds a distinct hash marker only when enabled.
There is no new persistent mutable state, new collision geometry or new
sleep test. The two paths are disjoint:

1. An already loaded dynamic pair has **four** new, near, zero-load
   contacts, all currently separated but closing by more than their
   remaining gap during the substep. Use the [bounded simultaneous
   response](prp02-native.md) over the **whole** current dynamic component,
   including any floor contacts, followed by the four ordinary row
   sweeps with a scalar tangent step that preserves the sliding solution.
2. A closed, loaded chain meets the [kinetic-energy admission
   test](prp02-load.md). Use the bounded auxiliary body-space calculation
   for initial impulses only. Run four unchanged stock velocity sweeps.

In both cases every solver row remains present and only one warm
application occurs. A capacity or convergence failure keeps every stock
impulse for that component. Parallel jobs use the existing executor and
read-only body and contact inputs. Each owns a separate result slot;
only the caller commits impulses in stable order. No merging through a
static floor. Warm hits still report the original one-to-one cache
correspondences. The new block counts distinguish seeded rows and which
of them had a match. A new impulse on a cold row is **not** a warm hit.

## Results through live integration and position correction

| Original fixture | Stock → opt-in persistent sleep tick | Peak occupied SAT, mm | Accepted responses |
|---|---|---|---|
| Problem six | none → **112** | 6.690 unchanged | 220 load, 2 budget fallbacks |
| Lower five | 141 → **148** | 4.465 unchanged | 278 load |
| Peer six | 256 → **90** | 15.302 unchanged | 133 load |
| Bottom piece | 86 → 86 | 0 unchanged | none |
| Two columns through tick 34 | not a sleep test | 26.871 → **21.613** | 2 turnover |
| Neighbor absent through 34 | not a sleep test | 22.103 unchanged | none |

The lower-five control is seven ticks slower. Both negative controls
agree with stock throughout in body and cache records and physical counts.
All six reproductions match stock before the first accepted response,
discounting the separate configuration hash. At 34 itself, the interacting
columns reach 7.846 mm instead of 26.871. The new maximum was at 28,
before any block was accepted. There were **two** accepted component
responses at 34; this is not the one-response isolated R2 prediction.
Regular-column and irregular sleep claims require continuous sleep to
360, not merely going quiet once. All reduced candidate physical records
and solve counts match at one and four workers. Each driver also resets
and checks the complete hash sequence in-process.

The separate unchanged regular-column prerequisite passes: 7.340 mm SAT,
4.421 mm floor, persistent sleep at 98 (stock 112), 360/360 replay.
Cache correspondence is 6,054/6,654 = 90.98% (stock 91.74%). The
preconditioner used 4,512 rows, of which 4,483 were matches. This is not
a claim that each copied value was used unmodified. The test exercises
the original threshold, not the prior relaxation for the full pile.

## Reproduce

GCC 14.2.0 Release; run from root. Use fresh output names each time.

```sh
make -j2 && make test
scripts/run_research_correctness.sh build/r4-research
python3 tests/test_cycle6_assessment.py
python3 scripts/run_cycle5_column.py --label r4-column-stock
python3 scripts/run_cycle5_column.py --label r4-column-test --research-contact-blocks
f=reports/gate1-columns
c++ -std=c++20 -DNDEBUG -O3 -ffp-contract=off -Wall -Wextra -Wpedantic -Iinclude -Itests \
  "$f/observe.cpp" build/brickmap.o build/collision.o build/manifold.o build/plane.o \
  build/world.o build/narrowphase_executor.o -pthread -o build/r4-observe
python3 "$f/live_reduced.py" build/r4-reduced --run build/r4-observe > build/r4-reduced.json
sha256sum build/r4-reduced.json
```

Reduced receipt `aa19d85bd706e1591bc0a4b6a2251d45b144c290adb8ba49ae71cc90505741c6`;
regular column body CSV `a8a5cf074fe7c04429f1562cc5453d3e98c8eb925698e18db7b1bcef227c566f`.
Timing-bearing files are not expected to hash identically on a new run.
For observers that patch a hash-pinned **stock** World source, use the
[pre-integration checkpoint](https://github.com/RobVanProd/Voxics/commit/6ede322e123f3867fc82dabb59b529deaff74f99).
