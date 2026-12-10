# Frozen oracle: native support changes across fixed boundaries

Base `61937b01d1484665d598176de113d774b7d0025d`. This is a test of
the existing opt-in scalar toy graph and already native edit/fragment
operations. It is not modeled on any real object or structure and
does not add operating modes to the engine or CLI. No Gate 1 change.

The abstract rig has a 33-cell rooted tile, a suspended 18-cell token
and a separate 4-cell token, all with one toy mass unit per cell.
Use gravity magnitude 1. Give the first token three separate marked
unit-stiffness sockets A, B, C to the root; give the second token
only socket D, stiffness 2 and capacity 5. Sockets themselves are
excluded from applied graph loads. There is no alternate adjacency
between the tokens or across the empty gaps. The two balances are
independent through a single grounded node, so the second token has
potential 2 and load D=4 throughout, regardless of the first token.

| Tested boundaries (pre-automatic equilibrium) | A | B | C | D | Root reaction | Token 1 potential |
|---|---:|---:|---:|---:|---:|---:|
| Both original tokens and all paths | 6 | 6 | 6 | 4 | 22 | 6 |
| After one authored A removal | absent | 9 | 9 | 4 | 22 | 9 |
| After automatic B, before automatic C | absent | absent | 18 | 4 | 22 | 18 |
| After native split through C | absent | absent | absent | 4 | 4 | absent |

These values follow from independent scalar balance `n * u = 18`
for `n` surviving unit paths and `2*v = 4` for D. A capacity 7,
B capacity 8 and C capacity 12 initially hold. One manual A cut at native
boundary 24 (world tick 24) removes one voxel but releases nothing.
Only B is over capacity in the ensuing equilibrium (9 > 8; C=9 < 12).
The stepping subsystem, not the test, must open B, at boundary 24.
No body leaves on the B change and C must remain solid through world
tick 25. The current solver must rebuild at boundary 25, find C=18 > 12,
and open C there, completing world tick 26 with one stock dynamic 18-cell
body. Neither B nor C is enqueued or authored by the harness.

Two matched controls: a stronger B=10 with the same native A cut holds
at B=C=9 for the remainder; baseline B=8 with no A cut holds at A=B=C=6.
Every other input is identical. All scenarios share the prefix over
ticks 1–24, including world hashes. Cell counts: initial 59, authored
A edit 58, automatic B 57, automatic C 38 source cells plus 18 dynamic
cells. Controls finish with 58 and 59 source cells. The unrelated
token's four payloads and D stay connected to the root in all runs.

Once the original token becomes dynamic, its 18 packed cells are
exclusive to a single compact 6x1x3 body with unchanged payload and
normal native motion. For the first six stock steps after release,
check the separate semi-implicit gravity equation for its center and
vertical velocity, before floor contact. Tolerance 1e-12; the
floor authority is the unchanged stock solver. Allow at most 25 mm
native corner intrusion, require final resting corner within 25 mm of
the plane, and a stable sleeping pose throughout the final 60 of 240
ticks. Verify native state and decision tape exactly across rollback and
1/4 total workers. Preserve every previous check and optional/default
behavior. If the fixture fails, save real evidence; do not widen any
of these thresholds or optimize native collision for this narrow proof.
