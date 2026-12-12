# PRP-02 R3B: no one-step, correction-free stick opportunity in the six

The six-body column had **six** stock substeps with a full closed
support tree and every retained contact inside the positional slop.
None could stop the incoming motion using those contacts. Even just the
top body's required torque exceeded a necessary support bound by at least
**382 mm** (rounded to the nearest mm). This is a statement about
one step from those recorded states, not all approaches to rest.

## Constructive test

Observe every pre-warm set in the unchanged [216-piece stock
fixture](prp02-turnover.md), from 1.0 to 360.3. The original initial and
360 full tick hashes, independent observations and cache aggregates were
unchanged. Enumerate connected components through dynamic endpoints;
the floor does not join otherwise independent stacks. Keep rooted trees
(one static body, one pair-edge per moving body), all contacts closed
and normal speed targets zero. A direct arrest has to balance
**actual** linear and angular momenta after gravity. From leaves to
the static root, apply the [centered minimum-norm construction](prp02-static-support.md#certificates)
with each upper endpoint's own arms and carry the opposite force and
torque to its parent with the *parent's* arms. Reject negative normal
force, friction outside μ=0.7, singular supports or an independently
reassembled per-body momentum error at or above 1e−9 N·s or N·m·s.

| Stock observation | Total |
|---|---:|
| Component/substep instances with contacts | 19,550 |
| Closed, zero-target | 16,694 |
| Also rooted trees | 16,687 |
| Minimum-norm dynamic arrest witness | **87** |
| Witness + no floor-row debt beyond 1.5 mm | 36 |
| Witness + every retained anchor inside 1.5 mm | **27** (9 components, 54 bodies) |

The maximum witness balance residual was below 1.86e−14. These
are mathematical opportunities, **not** 27 sleeps, and the no-debt
condition applies to retained anchors, not all unobserved geometry.
The overhanging, slipping, centered and collinear analytical controls
were classified correctly. A minimum-norm construction failing is not
an impossibility result.

## Necessary test on the problem stack

Of the **1,295** closed-tree instances with exactly 25/61/97/133/169/205,
four give a constructive witness: 119.2, 293.0, 317.3 and 318.0. **All
four** have pre-existing floor debt. The one in the original R1 window,
119.2, is the one [independently checked in R3A](prp02-rest.md), where
the ordinary position correction outweighs kinetic loss.

The only fully in-slop opportunities are 66.3, all four substeps of
67, and 74.1. Instead of assuming a failed construction rules them out,
apply the [top-body separating inequality](prp02-static-support.md#certificates).
All six have four contacts on the top piece. After allowing for the
height spread of its anchors and **any** friction inside the disk, the
projected required centers lie outside the support hull by respectively
406.85, 381.99, 404.51, 464.79, 483.89 and 998.76 mm. This excludes even
a non-minimum-norm one-step arrest of that body. These are moment-arm
shortfalls, not actual floor penetration distances.

**Decision:** a blanket immediate-stick policy is neither sufficient nor
defensible. Test gradual load redistribution *inside the existing velocity
solve*. No new contact, timer, World or position policy in this diagnostic.

## Reproduce

Use the original pinned World and stock build in
[the census](prp02-turnover.md#checks). From repository root:

```sh
f=reports/gate1-columns; d=build/prp-sleep; mkdir -p "$d"
python3 "$f/balance_probe.py" > "$d/balance.cpp"
c++ -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  "$d/balance.cpp" "$f/observe.cpp" build/peak/libvoxics.a -pthread -o "$d/balance"
"$d/balance" full 4 > "$d/balance.trace" 2> "$d/balance.tree"
cmp build/peak/full.trace "$d/balance.trace"
OPENBLAS_NUM_THREADS=1 python3 "$f/balance_tree.py" "$d" \
  --audit "$d/tree2.json" > "$d/tree2_result.json"
sha256sum "$d"/balance.tree "$d"/tree2*.json
```

[Summary and witnesses](../../reports/prp02/balance.json)
`67e5e53f2a50727ca5c844b5a3467b32fcfa6564de6ad2adc44974000a20730d`.
Raw input `41552dda80b1b64b16ecd46361deadd7ee2607cd1da884ced4f11bb679257b1e`;
table `7699cbf341fe521dfc0c813cb4f07160a0e0bffa53ec2ef633c99dc7509897df`.
