# Gate 1 brickmap and mass research

Research completed before implementation, 2026-12-09. This note distinguishes specification targets, mathematical requirements, and measured behavior. Gate 2 is not implemented here.

## Decisions supported by primary sources

The supplied Doc 01 selects a dense, per-body table pointing to sparse 8³ leaves. This is the design implemented. OpenVDB's [NanoVDB leaf reference](https://www.openvdb.org/documentation/doxygen/classnanovdb_1_1LeafNode.html) independently documents the same 8³ leaf size; its [mask reference](https://www.openvdb.org/documentation/doxygen/classnanovdb_1_1Mask.html) exposes 64-bit mask words. These are precedents for the leaf layout, not proof that a two-level table is faster than every octree for every scene. Voxics does not depend on NanoVDB.

Each leaf needs **eight** 64-bit words for 512 exact occupancy bits. A separate 64-bit mask covers the 4³ subcells; each subcell contains 2³ voxels. Clearing its bit requires all eight child bits to be clear. Indexing is `x + 8*y + 64*z`, with a word per local z layer. Occupancy, material payloads, metadata, and surface masks live in separate vectors. Occupancy objects are aligned to, and exactly occupy, 64 bytes.

Doc 01's example header has 96 explicit bytes but requests `alignas(64)`: its C++ size would be 128 bytes, not 96. The implementation avoids that implicit budget error by separating the arrays. Memory reporting includes vector capacity, baseline journal capacity, dense table, palette, and surface cache. It does not include allocator bookkeeping outside the objects.

Material zero is canonical air; indices 1–1023 can name solids. Bits 10–15 preserve damage and flags. A constructor-fixed palette supplies density. Invalid density, unknown material, invalid dimensions, and writes outside the grid raise errors. The surface list comes from derived masks, not a caller-maintained flag in the payload.

## Mass and the complete inertia tensor

[Brian Mirtich's author page](https://people.eecs.berkeley.edu/~jfc/mirtich/massProps.html) describes volume integrals for mass, center of mass, and all inertia products, and records a historical sign correction to the translation of product terms. That is a reason to test the full tensor, including off-diagonal terms, against an independent integration method.

For a cube center `r = h*(voxel_index + 0.5)` and mass `m = density*h³`, the implementation maintains:

```text
M = sum(m)
P = sum(m*r)
Q = sum(m*r*r^T)
c = P/M
Qcenter = Q - M*c*c^T
Icenter = trace(Qcenter)*identity - Qcenter + M*h²/6*identity
```

The last term is each cube's own inertia, not an adjustable correction. Omitting it turns cubes into point masses and gives a single-voxel body zero rotational inertia. Material replacement uses one signed density difference; changes to damage or flags do not change mass. Deleting `k` occupied voxels performs exactly `k` raw moment updates, with no scan of the remaining body. Evaluating center, tensor and inverse is constant work. Double precision limits accumulation error; a bad mass or tensor produces an error instead of a damping or inertia clamp. Empty occupancy has exactly zero mass and moments.

The data remain in a fixed local grid frame. For a moving body, its separate world representation must rebase its COM after carving without moving surviving material:

```text
delta_world = R * (new_local_com - old_local_com)
new_world_com = old_world_com + delta_world
new_linear_velocity = old_linear_velocity + angular_velocity cross delta_world
```

This follows by preserving each retained point's rigid velocity `v + omega cross (point - COM)`. It assumes removed material leaves with its current rigid velocity and no additional blast impulse. Impulses are applied separately. `BrickMap` does not silently change body transforms.

## Local edits and reset

An existing-leaf edit changes one payload, one exact occupancy bit, its subcell summary, and raw moments. Only that voxel and its six neighbors can change their exposed/hidden status; their surface masks update locally. A request for the complete surface vector visits allocated leaf masks and set surface bits, then sorts by global z/y/x. That cache rebuild costs `O(B + S log S)`, where `B` is allocated leaves and `S` is exposed voxels. It does not scan every interior voxel. The collision subsystem's SDF rebuild has a separate cost and must be measured separately.

`captureBaseline()` establishes a single in-memory baseline and clears dirty tracking. Before the first write to an existing leaf, the journal copies its old occupancy, payload, surface mask and metadata. Neighbor leaves whose surface masks change are journaled too. New leaves append after the baseline pool size. `resetBaseline()` restores only journaled leaves, discards appended leaves, and restores raw moments and revision exactly. Reset work is `O(dirty existing leaves + new leaves)`, plus constant mass state. Baseline capture is `O(B)`; it is not claimed to be a constant-time operation.

Leaves with zero occupancy retain their pool slot during an active attempt. This avoids changing stable IDs or allocating repeatedly as the same region is edited. New-leaf allocation has normal amortized vector-allocation cost. There is no live pool compactor or uniform-leaf sentinel optimization in this Gate 1 baseline. A pool reset discards leaves born after the baseline; retained capacity is reported, not hidden.

## Deterministic replay is a world property

[Erin Catto's determinism article](https://box2d.org/posts/2024/08/determinism/) identifies pool/free-list ordering, contact ordering, compiler arithmetic reassociation, and FMA contraction as repeatability hazards. The current [Box2D replay article](https://box2d.org/posts/2026/06/replay/) describes snapshots of internal structures followed by recorded API calls and per-step hashes. These support a whole-world snapshot contract; a transform-only reset is insufficient.

Voxics hashes explicit scalar fields, never padding, pointers or wall-clock timings. Surface iteration has a canonical coordinate order. Compiler settings disable fast math and FMA contraction. Tests currently promise exact same-build, same-machine replay; they do not establish cross-platform bit equality.

`World` must additionally restore body creation/ID state, transforms and velocities, warm-start impulses, feature keys and geometry revisions, sleep timers/island state, broadphase ordering or deterministic reconstruction, pending commands, RNG state, and fixed-step counters. Sequenced detonation times should become integer simulation ticks, with an insertion-order tie-break. At 60 Hz, a 0.35-second delay is 21 ticks. The brick snapshot API alone does not claim to satisfy that world contract.

## Gate 2 prerequisites, not an implementation

[Henri Gavin's Frame3DD manual](https://hpgavin.github.io/frame3dd/web/Frame3DD-manual.html) uses direct stiffness assembly, structural degrees of freedom, restrained nodes, material moduli, section properties, and calculated reactions/internal forces. This is a suitable reference for checking a coarse beam/frame graph. A scalar graph max-flow calculation by itself does not carry bending moments or enforce rotational equilibrium.

The future structural graph needs each connected component **within** a brick to have separate identity. A six-bit neighboring-brick flag cannot distinguish two disconnected components touching different parts of the same boundary. Face occupancy/labels must establish actual component-to-component links. Ordinary union-find handles merges; it does not handle removed bonds without a deletion/rebuild strategy.

For each connection, retain the touching face geometry and material, so area, centroid, second area moments, and extreme-fiber distance can be computed. Area alone cannot determine bending strength. Rotational degrees of freedom and bending stiffness are necessary for a cantilever; anchor constraints must restrain the intended rotations. Concrete/brick tensile failure, compression and pressure-dependent shear need explicit sign conventions and constitutive assumptions. A steel yield model needs an explicit decision rather than being silently equated to brittle concrete. A mechanism or singular stiffness matrix must be reported rather than hidden by arbitrary stiffness.

## Verification and first measured baseline

`tests/test_brickmap.cpp` is an independent executable. It covers exact 512-bit occupancy, all 64 summary groups, last-voxel removal, partial leaves, cross-leaf surface changes against a full reference scan, a single cube's own inertia, an analytical rectangular prism, heterogeneous densities, off-diagonal inertia after arbitrary removals against a separate two-pass integral, no-op edits, error paths, one preimage per touched leaf, birth/discard of leaves, exact state restoration, and exact per-edit replay.

The first release run used GCC, C++20, `-O3 -DNDEBUG -ffp-contract=off -fno-fast-math`. All tests passed. For a 262,144-voxel body and 5,000 removals, **full edit work including local surfaces, journaling and mass evaluation measured 1.009039 ms**. Reset measured **0.002144 ms**, restoring 64 dirty leaves and copying 75,264 bytes. Reported allocated storage was 689,232 bytes. These are one-run observations on the execution host, not promises about the user's workstation or worst-case bounds. The specification's 0.05 ms mass-only estimate has not been verified.

These checks establish the brickmap subcomponent. They do not establish the Gate 1 200-body pile, tunneling, sleep or 4.5 ms physics criteria.
