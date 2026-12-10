# Third opt-in Gate 2 proof: native alternate-support redistribution

A real edit changes which paths carry the load. The cargo and gravity are
unchanged. Both routes initially hold; removing only A gives B more load.
The controller, not the input file, decides whether B opens and gives its
detached cargo to the native rigid-body solver.

| Measured condition | Cargo load | A carries | B carries | Native outcome |
|---|---:|---:|---:|---|
| Both paths, B capacity 9 | 12 | 4 | 8 | Holds before the edit |
| A manually opened at boundary 20, B capacity 9 | 12 | absent | 12 | B opens automatically; releases the 12-cell cargo |
| Same edit, stronger B capacity 13 | 12 | absent | 12 | Holds with B intact |
| No edit, B capacity 9 | 12 | 4 | 8 | Holds all 220 ticks |

The authored operation was just a single ordinary native lab cut on A.
It returned **no** detached bodies. B's separate automatic decision was
made at the same fixed-step boundary after recomputing the topology.
The original rooted body retains all 8 packed anchor-side cells. The
12-cell fragment falls under stock gravity, matches the independent early
gravity-only trajectory, and first naturally sleeps at tick **134**.
The sampled floor intrusion was below **0.249 mm** in engine coordinates,
with an exact 60-tick asleep tail. All three cases replay all 220 ticks
and the same graph decisions after snapshot reset, and at 1 versus 4
configured workers.

## Rule and evidence

The optional controller copies the retained voxel mask, temporarily
punches out only the explicitly marked connector cells, and assigns an
equilibrium node to each remaining connected island. Each live connector
joins the nodes of its two non-connector face neighbors. For a free
node the sum of signed link flows equals its normalized cargo load.
A link's flow is its authored stiffness times the difference in the two
virtual node values; rooted values are zero. The deterministic reduced
linear solve checks both per-node balance and the aggregate rooted
reaction. There is no real deformation. At most one strictly over-capacity
link opens per native boundary through the existing atomic split.

An independent series fixture exercised two free nodes, values **1** and
**4/3**, with loads **2** and **1** on different links, verifying that
the rule is not a two-branch proportion hard-coded to this demonstration.
The analytical parallel and series [protocol](gate2-support-graph-protocol.md)
was frozen first:
`db0290c9581fdcbcd0f81de5e509b45dd2c2917068163b572cb7058f3a64413e`.
The initial harness's unsigned velocity negation was corrected before
the final check; neither the frozen physics oracle nor controller source
changed. Unsupported rigid bypasses, adjacent/overconnected sockets,
bad metadata, nonlocal-down gravity, and a queued conflicting cut are
rejected without changing the World. Ordinary World stepping never
uses the graph.

## Reproduce

```sh
make gate2-support-graph-check
./build/test_gate2_support_graph support-poses.csv support-geometry.csv
```

CMake uses the existing, default-off `VOXICS_LAB_GATE2_TOY` switch. The
existing research correctness runner opts in to the ordinary gravity and
bending labs and this new test; neither CI workflow was modified.
The pose export contains both per-link loads and graph residual, boundary
events, actual COM and native grid transforms, sleeping state and replay
hash. The geometry sidecar contains intact, after-A, retained and released
masks. The analytic game floor is at y=0 and has no voxel rows.

The boundary is a compact scalar graph (up to 33 nodes and 32 marked
sockets, bounded dimensionless stiffnesses). It does not model material
stress, bending, impacts, force direction inside an island, or actual
structural behavior. It establishes no throughput target, stock solver
replacement, strict Gate 1 qualification, or full Gate 2 qualification.

Local verification: **33/33 existing CTest cases** with the Gate 2 labs
disabled (replay enabled), and **36/36** with the unchanged research
correctness runner, plus **10/10** assessment-contract checks. Direct Make
target and the stock Make regressions passed. Address and undefined-behavior
checks passed with host leak checking disabled, and both native exports
matched Release byte-for-byte. The independent data audit reconciled
all 660 pose rows and 128 geometry rows. Pose CSV SHA-256:
`232a832f43f265e5094ee0321dbebb75046baeca8688b5e91d8b85cace2df620`.
Geometry CSV SHA-256:
`723924b928ec945a96d115ea3873af909e164a074bc28eafab49e7a7ef3fdc7a`.
