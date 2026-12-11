# Isolated floor support: opt-in engine integration

The experimental path is off by default. For a native caller, set
`WorldConfig::research_floor_support=true` before constructing the World.
The benchmark exposes the same option as `--research-floor-support`. It is
not enabled for ordinary runs. The batch replay also exposes the option
explicitly; see [the batch checkpoint](batch-checkpoint.md). Voxel geometry and floor
response outside this specific support transition use the established path.
The strict historical Gate 1 result is unchanged; this is not full-game
correctness or a performance promotion.

## Why the integration is different from the scratch build

After one conservative broadphase and one normal discovery query, a pair can
request bounded local support trials only if the body is awake, has no
broadphase voxel neighbor, has exactly one available infinite plane, lacks a
current epoch, and had four revision-matched, positive plane loads. Capture
requires exactly three penetrating raw corner rows. The complete base-margin
cohort is copied only then, up to 32 stored corners. Above capacity or with no
admissible trial, the pair keeps its stock manifold; the overflow test verifies
a real lattice fixture takes that fallback with the same query count and rows.
There is no geometry refresh, new contact envelope, or changed tolerance.

For each admissible fourth support row, local velocities and a four-row fixed
buffer use the same cache-matching and warm-start/normal/friction iteration
as the live solver. There are at most 29 alternatives, no Body/BrickMap copy,
and no unbounded trial allocation. Trial mass, orientation and COM are read
from the live properties but trial velocities are local. An alternative must be
finite and passive relative to the gravity-kicked incoming state. Selection
maximizes the lowest predicted gap among recorded raw anchors, using a stable
feature tie-break. It does not use an absolute-coordinate stock miss to admit.
The final manifold is chosen in the pair result *before* serial merge, wake
closure, and live cache hydration. Narrowphase retained-row and live cache
counts refer to the selected rows. History diagnostics describe the work the
geometric reducer actually performed; they are not necessarily the final
velocity cache's hit counts.

The epoch uses World-owned, revision-keyed state, and is published in sorted
merge order. Subsequent reductions use the same plane-first relative footprint
regardless of endpoint order, then restore the true anchors. Body or plane
revision change, a competing broadphase pair, multiple planes, or loss of
support while awake exits the epoch. A skipped sleeping query is not itself
loss of support. Direct impulse/cut and fragment publication invalidate relevant
entries; reset/rollback and copying the World preserve them. The configured
policy is saved in the baseline. As in the earlier evidence, the reported
physical hash elides an empty epoch collection to permit exact stock
comparisons when neither policy executes a different physical step; report the
benchmark option alongside that hash.

## Reproduction and acceptance

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DVOXICS_LAB_GATE2_TOY=ON -DVOXICS_LAB_REPLAY=ON
cmake --build build -j4
ctest --test-dir build --output-on-failure
for n in 1 4; do
  build/gate1_bench --output "build/stock-$n" --fixture infinite-plane-v2 \
    --seed 1448040521 --count 216 --frames 360 --threads "$n"
  build/gate1_bench --output "build/epoch-$n" --fixture infinite-plane-v2 \
    --seed 1448040521 --count 216 --frames 360 --threads "$n" --research-floor-support
done
python3 reports/verify-floor-support-epoch.py \
  --stock reports/plane-support-epoch/frozen-stock-hashes.csv \
  build/stock-{1,4} build/epoch-{1,4}
```

The CLI's exit 1 is expected when the unchanged strict gate fails; the verifier
checks the distinct provisional physical regression contract. The isolated
test covers 20 placements/orders, both slabs and the compact control. The
collision test covers an impact exit, an offset miss that keeps the epoch, and
an actual impact followed by a new support episode after separation. The
transaction test verifies accurate rejection and restoration while another
body has an active episode. These are cases, not a proof that all isolated
shapes admit, all rubble sleeps, or the algorithm covers finite or inclined
floor gameplay. In particular, the 216-case certifies noninterference, since
its opt-in path admits no trials.

The event-cost harness can be built against the same `libvoxics.a` using the
native C++20 flags (`-O3 -DNDEBUG -ffp-contract=off -pthread -Iinclude`). It
resets an identical pre-event World and alternates the opt-out and opt-in
step, excluding setup and reset from timing. This measures a real triggered
step; it does not imply that wider scenes pay that cost every step.

[Verified Release results](../reports/floor-support-epoch-integration/README.md)
include all four wide cases, isolated timing, 20 placements, and the
dynamic re-entry receipt.

A [native fracture-to-impact regression](native-debris-settling.md) also
verifies epoch exit, physical impact, and re-entry in a single authored World
without inserting a prop during the simulation.
