# PRP-02 R1: carrying weight is not stopping motion

**The six pieces that would not sleep had an admissible load distribution
in every one of 84 frozen substeps.** By contrast, the five-piece control
that *did* sleep sometimes could not balance even its top piece at rest
using its four selected contacts. The six's repeated timer resets cannot
be explained by a necessary lack of static leverage in this window.
Replacing the warm start with the feasible gravity reactions is not a fix:
it improved the six's two-tick residual by only 9%, and introduced a new
tip-speed excursion in the wider window.

These are rigid velocity constraints at recorded poses, not a claim that
the geometric overlap is acceptable, that position correction would leave
the poses fixed, or that a moving stack ought to sleep.

## Two different questions

Stock `infinite-plane-v2` subsets, 116.0–136.3; substeps numbered 0–3.
All 4 contacts per interface are nonpositive gap, with zero normal speed
targets. The original four-sweep impulse/velocity update reproduces exactly
for every substep; the stock 360-tick traces and reset copies agree at one
and four workers. No World receives any of the alternative answers.

1. If the system were stationary here, could the retained rows carry
   gravity with compressive normal impulses and static friction μ=0.7?
2. As a **post-hoc, stronger** test, could a single set of impulses at
   the same points absorb all of the actual incoming linear and angular
   momenta including gravity? This is a feasibility test, not a proposal
   to zero velocities. No code below assumes a failed search is a proof.

| Frozen column | Static balance constructed / excluded | One-step sticking balance constructed / excluded / unresolved |
|---|---:|---:|
| Six, rooted at 25 | **84 / 0** | 1 / 59 / 24 |
| Identical bottom five | 79 / 5 | 4 / 29 / 51 |
| Six-body peer rooted at 3 | 84 / 0 | 0 / 70 / 14 |

In the six, the constructed static load distributions have at least
**0.969 N·s of margin** to the friction disk on every point. The largest
ratio of tangential to normal impulse is 0.01637 or less. No pull or
damping is required. Nevertheless at 133.0, the first substep of the
problem tick, even the upper body alone cannot be arrested by the selected
points in one step: the torque requirement misses a conservative support
bound by **81.17 mm**. That does not exclude slowing it over several steps.

The five's static impossibilities occur at 127.0–.2, 128.0 and 133.0.
At 133.0 the torque bound misses by 19.08 mm. This is an insufficiency
of these *selected* anchors at one instant, not a result for the complete
underlying surface. The six's one certified all-stick dynamic state is
119.2. It already includes a floor depth of 1.623 mm, beyond the 1.5 mm
slop. The unchanged positional solver still has work to do.

## Certificates

Each interface carries the load of everything above it. Start at the top.
For every upper arm `r`, solve for vertical weights whose sum, x moment
and z moment carry the required net vertical load. If the least-norm
answer would pull, try all triangles. Pass the *opposite* reactions down,
using the lower body's actual arms (not a shared point approximation).
Check force, torque and the circular friction disk again independently
per body. Worst absolute component residual in any successful case is
below 9e−14 N·s or N·m·s. For the actual momenta, instead distribute a
desired wrench `(P,K)` over the upper arms using

```
a_i = r_i − mean(r)
Σ (|a_i|² I − a_i a_iᵀ) y = K − mean(r) × P
J_i = P / count + y × a_i
```

This single minimum-norm trial is sufficient when verified; failure leaves
the record unresolved unless there is an independent separation proof.

**Exclusion proof.** The top body has no contacts above it. The normal on
its side points up with vertical component c and horizontal magnitude s.
Each impulse has horizontal magnitude at most `λ(s+μ)` and vertical
component at least `λ(c−μs)`. Here the first bound is strictly smaller
than the second for λ>0, checked per row. Let h be the midpoint of the
lowest and highest upper-arm y values. For required total upward impulse
Py>0, write the two horizontal torque equations as

```
c_required = (Kz + h Px, −Kx + h Pz) / Py
Σ (r_ix,r_iz) J_iy / Py = c_required + Σ (r_iy−h)(J_ix,J_iz) / Py .
```

The left side lies inside the projected anchor hull. The second term on
the right has magnitude at most the half-height spread. Search both
normals of every projected point pair for a direction separating the
required center from that hull **by more than this spread**. At least
1e−9 m excess is required; the smallest actual exclusion is 1.64 mm or
more. Positive and negative controls recover a uniform load and a known
50 mm overhang on a level square. [Receipts](../../reports/prp02/support.json)
include the 133.0 impulse vectors or separating directions and all five
constructive dynamic examples.

## R1B: can a gravity-balanced warm start remove the velocity defect?

Same recorded incoming velocities, anchors and four PGS sweeps, changing
only the *initial* impulse. Compare the stock cache, a cold zero seed,
and a gravity-balanced seed. No impulse is applied twice. The five
uncertified static configurations fall back to stock. In the separate
zero-incoming-momentum control, after gravity and the balanced seed the
largest residual speed or spin under all four sweeps was below 8e−17.
At the real, moving inputs the result is different:

| Window | Absolute normal residual A, stock → balanced (J) | Sum positive D, stock → balanced (J) | New tip speed failures |
|---|---:|---:|---:|
| Six 132–133 | 2.877 → 2.619 | 1.502 → 0.925 | 0 |
| Five 132–133 | 2.082 → 1.660 | 0 → 0 | 0 |
| Peer 132–133 | 5.900 → 4.875 | 0.052 → 0 | 0 |
| Six 116–136 | 25.237 → 23.198 | 4.857 → 3.522 | **1** |
| Five 116–136 | 21.339 → 16.920 | 0.572 → 0.343 | 0 |
| Peer 116–136 | 40.183 → 33.985 | 5.935 → 3.814 | **2** |

A = Σ |normal impulse × final normal speed|; D is the
[fixed-inertia work ledger](gate1-frozen-sweeps.md), excluding position
and rotational remapping. In the six at 132–133, D still sums to
+0.8285 J, down from +1.4038 J. The last speed is 0.05565 m/s, above
0.05. The cold control drives positive D to zero but **increases** A to
3.644 J, adding two speed failures on the same inputs. Compare these
detached states to the prior [coupled reference](gate1-coupled-slip.md),
not a live trajectory. Reject the gravity-seed-only hypothesis under
[the recorded criteria](prp02-log.md). Keep the gravity certificate as a
test of support, not a way to force sleep.

## Reproduce

Stock `2efb552298e55cdf87c5720f8a5f36754975e5ef`, GCC 14.2, Python 3.12,
NumPy 2.3.5. Use the [existing stock library](gate1-peak-attribution.md#reproduce-from-the-repository-root).

```sh
d=build/prp-sleep; mkdir -p "$d"; f=reports/gate1-columns
export OPENBLAS_NUM_THREADS=1
python3 "$f/freeze_rows.py" --through 136 > "$d/rows.cpp"
c++ -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  "$d/rows.cpp" "$f/observe.cpp" build/peak/libvoxics.a -pthread -o "$d/capture"
for name in stack five peer; do
  for threads in 1 4; do
    "$d/capture" "$name" "$threads" \
      > "$d/$name-$threads.trace" 2> "$d/$name-$threads.frozen" || exit 1
  done
done
python3 "$f/coupled_slip.py" "$d" > "$d/slip.json"
python3 "$f/static_support.py" "$d" > "$d/support.json"
python3 "$f/support_seed.py" "$d" > "$d/seed.json"
sha256sum "$d"/{slip,support,seed}.json
```

* Previous slip check SHA-256 `ed2748671cff5a5d310c235d093e6cd732fae52ecd01de475034dacac17a53d7`.
* [Support](../../reports/prp02/support.json) `b45ccf77d7475631c683b7a1c20e7e474b1ecf3f93ee2b943ecb8b957d1eba95`.
* [Warm trial](../../reports/prp02/seed.json) `83d0bcea591c70673c2a7e9d0ef402f9019fe1f23a0532b2ef100c935590d0b0`.

No live solver change, no new sleep rule, no 216-body attempt.
