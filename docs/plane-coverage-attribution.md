# Why the rejected floor rule changes the wider voxel pile

Measurement only, after the [rejected settling trial](plane-support-coverage-result.md).
No new policy or runtime changes. Scratch observations in **both** modes
matched their original archived **360/360** world hashes, exact reset
and complete internal replay. The [frozen receipt](plane-coverage-attribution-protocol.md)
and [measured summary](../reports/plane-coverage-attribution/summary.json)
separate the earliest effect from weaker later correlations.

## First divergence: a real impulse on an apparently redundant point

At tick **21**, substep **0**, all measured physical input state matched.
Only floor pairs with bodies **12** and **36** changed. Body 12 retains
features 6, 2 and 1218 with the same identities and warm normal
impulses, and the independently projected hull area is unchanged
(**0.0499981** native area). The rule drops collinear feature 4, whose
warm normal impulse was **zero** but whose stock solved normal impulse
was **23.9759**. This changes the solved impulse distribution and
torque. On body 12, solved z angular velocity changes from **-0.028541
to -0.007282 rad/s** despite near-equal total floor normal impulse
(**534.40 to 534.92**). Neither body participates in a positive dynamic
pair impulse at that first substep.

Body 36 is a useful contrast: the deleted point 1216 did have nonzero
warm normal impulse (**20.1068**), but the stock solve reduced its
normal impulse to zero, and that body's immediate change was only
roundoff-scale. Body **1**, a same-boundary plane-contact control with
a nonzero warm normal impulse, retains identical rows, impulses and
solved state. The first visible effect is **not** loss of identity for
a retained row, loss of projected contact area, or an unrelated body
starting to move first. Redundant geometry does not imply a redundant
row in this finite iterative solve.

## A small local change spreads through contact

At tick **23**, substep **3**, body **66** first departs from the stock
physical tape. It was identical through tick 22 and had not even
queried the floor in either run. Its only positive pair impulse at the
first differing tick came from body **30**, whose own floor rows first
changed at tick 22. The recorded pair impulse is **69.3307** versus
**69.2003**. This is a measured local change reaching a non-floor body,
not an assumption that all later wake differences have one cause.

The rule directly changes **189 of 28,670** candidate floor queries
(**0.66%**), for **34 of 216** bodies. Its last direct change is at
tick **60**, substep **2**. It removes a row in **126** of those queries,
adds one in **35**, and changes rows at the same count in **28**.
No measured hull area decreases by more than 1e-14 (124 increase at
that tolerance). Whole-run plane exact-feature warm proportions are
**91.62% stock / 91.71% candidate**. That aggregate is workload-dependent
and is not evidence of the cause of a later waking body, but it does
not support wholesale warm-identity loss.

At tick 300, **54** bodies sleep only on stock and **6** only on the
candidate (net -48). **45 of the 54** never directly had a floor row
changed. All 54 lie on possible time-ordered chains from changed
sources through positive dynamic pair impulses in **each** run.
This reachability also spans **210 of 216** props and permits closure
within a substep, so it is not a unique causal reconstruction. The
receiver evidence above is stronger than the population graph.
Large late contact counts may be consequences as well as contributors
to more props remaining awake.

The measured result favors **altered normal/tangent impulse sharing
at unchanged support coverage, followed by contact propagation**,
not a broad reduction in area or blanket cache failure. It does
not identify which late chains matter most or justify another variant.
A future reviewed contact architecture would need to compare the
actual impulse distribution and pile trajectory, not just hull area
or single-prop sleep. The scratch rule remains rejected.

## Reproduce

Supply the original opposite-edge evidence ZIP's extracted `gate`
directory, with its stock and candidate four-worker CSVs:

    bash reports/plane-coverage-attribution/run.sh /tmp/voxics-contact-attribution /path/to/gate

The script links scratch observer objects only, replays the same
216-body benchmark at one worker, and refuses attribution unless
both modes match their native archived tapes for every tick.
