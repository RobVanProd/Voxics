# Frozen acceptance: runnable toy support replay

Base: `50974332af73fdfaf1995dfb170e148065b1b143`. Scope is opt-in
game test tooling, not a new solver, force law, general scene editor,
or production physics. Enable both existing lab build options to run
the new profile through `voxics_replay`; replay alone must leave it
unavailable. Ordinary CMake and Make defaults, existing test behavior,
staged-wall version 1, and both workflow files are held fixed.

The text program selects the fixed abstract `toy-support-v1` preset.
Required version, scene, end tick (1..600), and positive whole-number
B capacity (8..24 inclusive) appear in that order; at most one optional
`cut-a <tick>` follows (0..end-1). The two original supports, normalized
non-editable load, gravity, masks and capacities other than B do not
change. No arbitrary geometry, material, force, or edit coordinates
are accepted. Invalid or disabled profiles and malformed programs
fail before a receipt; no partial replay is a successful result.

Positive reference profiles run to tick 220: B capacity 9 and A cut at
boundary 20, B capacity 13 and same cut, and capacity 9 with no edit.
For every native step, match the previous independent native fixture's
source/world tick, authored/automatic decisions, support magnitudes and
count, rooted reaction/residual, source cells, visible body's ID/voxel
count and pose, sleep, and state hash. The selected hash receipts below
were captured from its existing evidence before coding this runner;
the test compares the prior fixture at runtime on the same platform
rather than assuming floating-point state hashes match between compilers.

At boundary 20 the single native A edit changes 22 to 21 cells and
releases nothing. Only weak capacity 9 auto-opens B at that boundary,
where the graph sees B = 12 and the post-step world becomes tick 21.
The 8-root/12-moving cell split, first packed cargo pose, first sleep
tick 134 and stable final pose must come from the stock world. Strong B
holds all 21, and the no-edit control retains 22 and loads 4+8. Exact
equality (capacity 12) holds; shifting the authored cut to tick 0
shifts the failure to its very first native boundary. No extra failure
is simulated by the replay driver itself.

Serialize immutable receipts for initial state, manual boundary edit,
native per-step solve/automatic decision and post-step source/chunk
poses. The JSONL receipt must be byte-identical over in-process reset
against the native baseline (same world, not fresh construction) and
CLI runs at 1 and 4 workers. Receipts contain no nondeterministic timing
or worker metadata. Invalid/unsupported syntax is rejected with
diagnostics and no stdout. Test staged-wall stdout against the archived
before-run at the documented entry point, and retain both legacy suites
and unchanged default/integration layering.

## Frozen Dot Cloud reference

Tuple columns: `source_tick,tick,manual_A,auto_B,links,load_A,load_B,reaction,residual,source_cells,body,cells,state_hash,sleeping`.
Comma-separated ASCII, no header, one newline per tick.

- weak-redistributed: 220 rows, SHA-256 `c2c7b6c0df51d730e322a40627b1d1a39d98571216d0e8184616e8d813e6c7fd`.
- strong-redistributed: 220 rows, SHA-256 `c6e734382d03c02257f5bfd574711af13ef99b50bca8250a7d830d773ee347ef`.
- no-edit: 220 rows, SHA-256 `192654f99100074b94c88aed82664a97477ec814310734eff3d890167133ded1`.
- Staged-wall version 1 JSONL from before this work: SHA-256 `87ceaec95743a6d18b3182a45fbc349c1bd7e57801a71a418027f6c42231e80a`.
