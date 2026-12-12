# PRP-02 R2D: solve through the column, not just the incoming pair

**Keeping the original four points**, solving the incoming pair
simultaneously fixes the ten-body impact but makes its easier control
fail. Solving the **connected five-body component**, including its floor
contacts, works in both. The result survives 24 different orderings of
the four suspect rows. These are two frozen 34.2 inputs and their next
ordinary 1/240 s discovery, **not a live engine change** or a 216-body
result.

## What passed and what did not

Read as final occupied overlap at **34.3 Q**, millimeters, standard order.
The parenthesized values are the maximum across the entire compact
fixture, not just 137/173. The neighboring column is no longer linked
at this substep and is solved normally throughout.

| At 34.2 | Ten: 137/173 (scene) | Five: 137/173 (scene) | ≤25 mm orders, ten / five |
|---|---:|---:|---:|
| Stock | 26.870541 (26.870541) | 22.103457 (22.103457) | [19 / 21](prp02-order.md) |
| Pair only, simultaneous in each sweep | 19.562141 (19.562141) | **25.602819 (25.602819)** | 24 / 0 |
| Full contact component, simultaneous | 0.069863 (7.845609) | 0.185916 (1.859367) | 24 / 24 |
| Same as seed, then 4 stock sweeps | 0.069853 (7.845609) | 0.185912 (1.859367) | 24 / 24 |
| Same as seed, 4 scalar-disk sweeps | 0.069863 (7.845609) | 0.123408 (1.698881) | 24 / 24 |

The last two seed comparisons are **follow-up diagnostics**. The first
two replacements were specified before the measurements. The order
challenge permutes just the four 137/173 rows in the input to simultaneous
solution. It is not a random permutation of every constraint. The subsequent
cohort is always discovered and solved with unchanged stock settings.
Only the four retained samples participate on each interface; no SAT,
swept geometry, extra points or distant forecast informs a reaction.

The joint solve changes what the next step sees. In the ten, the full
component has **four positive-gap** 137/173 rows at 34.3; a loaded
anchor reaches local Z 500 mm rather than stock's 150 mm on body 137.
This is not a policy that steals a slot from a penetrating point. The
older patch and different solver led to a different approach pose,
where the unmodified reducer can represent the other side.

### Accuracy of the reaction vs accuracy of the following pose

For the ten, max terminal normal / tangent fixed-point residual on
the connected component in m/s:

* Stock: 0.417127 / 0.319324.
* Pair only: 0.407051 / 0.345724, **despite** a solved upper patch.
  Worst positive individual terminal friction work rises from 5.51
  to 6.35 J. For the five, peak normal residual grows slightly from
  0.360488 to 0.365423 m/s.
* Full component: both below 6e−15. Both are below 2e−14 on the five.
  Order challenge: maximum difference in any solved velocity component
  below 4e−14 (m/s or rad/s). The standard-order solution took 13
  proximal stages in the ten, 15 in the five, each with its own Newton
  work. This is an accuracy reference, not four cheap scalar passes.

**Why not just put the better impulses in the cache?** The ordinary
friction step inverts a 2×2 tangent response and clips the result
radially. This does not preserve a true sliding solution in general.
For tangent response diag(2,1), slip (1,1), unit disk and impulse
−(1,1)/√2, one such update displaces the exact answer by 0.169714.
A scalar step along slip followed by the same disk clip leaves it
unchanged. Using an inverse maximum eigenvalue as that scalar preserves
the original friction coefficient and circular disk. For the ten, feeding
the exact answer through four stock sweeps reopens a tangent residual
of 0.010999 m/s and positive individual friction work of 0.023140 J;
four scalar-disk sweeps instead keep both residuals under 2e−15. This
does not establish that the scalar method converges as fast from a cold
start or should be applied globally.

**Boundary sensitivity remains.** Although both seeded alternatives
pass all 24 orderings of each fixture, roundoff-level velocity changes
lead to as much as 0.161 mm difference in the *next* five-body maximum.
Do not infer bit-exact replay from the small physical residuals. The
physics result, determinism for a fixed worker configuration and cost
are separate future checks.

## Method and controls

1. Use the [R2B](prp02-early-patch.md) frozen stock input. Reproduce
   native impulses and endpoint velocities bitwise. Identify connectivity
   using dynamic bodies, never union columns through a shared static
   plane. The upper impact connects a five-piece chain, 20 three-axis
   contacts, in both recordings.
2. Use the [simultaneous normal/Coulomb disk solver](gate1-coupled-slip.md)
   with offsets including the actual closing target −gap/h for positive
   gaps. For the pair-only variant, remove the current accumulated
   contribution from its relative velocity each round and condition
   on the surrounding sequential updates. The full-component comparator
   solves the coupled 60-coordinate system from its discovery cache.
   Verify the unshifted equations independently at the reconstructed
   world-space velocities. No velocity or sleep threshold is set.
3. In C++, start each disconnected calculation from gravity-updated
   inputs, apply the total reaction of each point once with equal and
   opposite forces at the original arms and full inertia. **Only**
   impulse values are applied. Cross-check resulting linear and angular
   velocities to 1e−10 against the separate Python reconstruction.
   Reject an injected negative normal and an injected bad velocity witness.
   The stock summed-impulse control must recover the genuine final depth
   within 1e−11 m. Reapply ordinary integration, both position sweeps
   and the actual cache at the next unmodified discovery. Check final
   137/173 SAT independently for every case and by vertex projection
   on each standard order. All finite and motion guards from R2B apply.
4. The velocity-work identity in the receipt is **before position
   correction**. It is not an energy proof for the whole trajectory.
   Report any later positional lift separately. No filtered result
   qualifies the strict gate.

**Decision:** reject the pair-only method. Before implementing any
column solution, measure how often a physical trigger is present, whether
similar unrelated impacts regress, and whether the needed systems are
small enough. Test repeated integration, loading and later sleep as
separate questions. No running cost or speedup is inferred here.

## Reproduction

After [R2B](prp02-early-patch.md#reproduction), same toolchain:

```sh
d=build/peak; f=reports/gate1-columns; mkdir -p "$d/reaction"
python3 "$f/prescribe_patch.py" < "$d/patch_math.hpp" > "$d/reaction/patch_math.hpp"
cp "$d/forward_driver.cpp" "$d/reaction/"
c++ -I. -Iinclude -Itests -Isrc -I"$d/reaction" -I"$f" -Wall -Wextra -Wpedantic \
  -O3 -DNDEBUG -std=c++20 -ffp-contract=off "$d/forward_world.cpp" \
  "$d/reaction/forward_driver.cpp" "$d/libvoxics.a" -pthread -o "$d/reaction/forward"
OPENBLAS_NUM_THREADS=1 python3 "$f/impact_block.py" "$d/probe" \
  "$d/reaction/forward" "$d/detail.json" > "$d/blocks.json"
sha256sum "$d/blocks.json"
```

[Result](../../reports/prp02/blocks.json) SHA-256
`234ebab1c7dea8773c56ec73a4c6450c1a7fad232ddd085445037c0180515692`.
