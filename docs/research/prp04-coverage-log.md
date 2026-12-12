# PRP-04 · collision coverage record

Cloud-only. Opened 2026-12-12 14:34 UTC. [Study brief](prp04-collision-coverage.md).
On `research/prp04-collision-coverage`, start from Physics A
[19cf1d0](https://github.com/RobVanProd/Voxics/tree/19cf1d0e0eaa0c6264dc205747450642602de650)
(tree 5d27875b2f9d05edde94df09ff2dec283d452945); the launch brief
is 5da4303820ae9b230723a970d49d0af291406890 (tree
77074b4485f00dca889c18720d8121f3afe07383). No throughput work integrated,
no PRP-03 attempt consumed, no default activation, no timing exemption.
This log distinguishes frozen-state replay from an actual gate attempt.

## C0 · reserve and preregister before modifying code

* Known layouts: mandatory plus i0…i7 and h0…h7. h2, h3, h6 and h7
  failed [the last sealed challenge](prp03-physics-A.md#fresh-challenge)
  and are now known. i5 has 0.011324 mm clearance. Preserve all current
  passes. Disable sleeping to distinguish support failure from an actual
  moving body. Do not convert rest into a sleep-count optimization.
* **Unseen** c0…c7: first four bytes, big endian, of SHA-256 of ASCII
  `Voxics/PRP-04/Collision/Coverage/{i}` for decimal i = 0 through 7.
  No observations of these layouts until the candidate is frozen and
  its known controls assessed. Report both arms; no tuning on these.
* Reproduce h6 157/193 on the native Research A entry point. Compare
  every state to the old A receipts. Probe separate captures only if
  they agree with the native history. Bound and trace the failing
  event substep by substep, not just the peak tick. Recheck h2, h3 and
  i5; h7's late motion is not presumed to share a cause with h6.
* Hypotheses to separate: (a) the field never represents the collision,
  (b) the feature samples do not cover the true crossing, (c) valid
  outward directions are lost during certification, (d) the manifold
  reducer loses valid candidates, (e) a present row under-responds. Use
  occupied-cell geometry independent of the signed-distance probes,
  and separately account for speculative, penetrating, invalid, reduced
  and solved contacts. More iterations cannot solve an absent row.
* Detached alternatives must respect material geometry, mass, inertia,
  support and unilateral constraints. No bounding-box response, oracle in
  the simulation, relaxed normal tests, forced rest, magic drag, increased
  row budget, special layouts or changed time/acceptance limits. Include
  separated and sliding controls, not merely a selected impact.
* Freeze every justified live design before its first gate run. At most
  three distinct new engine proposals per authorized study. Disclose all
  failures. Compare each eligible candidate to A, preserving repeat-hit,
  miss, wake, no-sleep, suite and geometric controls; 1, 2, 4 and 8 worker
  reset/state parity, native 216 × 360 trials. Every full tick must be
  below 4.5 ms for a timing pass. Separate timed sessions from diagnostics.
  No claim about gameplay or dedicated hardware; no Gate 2 or promotion.
