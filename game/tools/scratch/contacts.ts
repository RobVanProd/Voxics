// @ts-nocheck
// Scratch: rebuild the raw island, optionally carve boxes (metres), then list
// target voxels face-touching non-target solids, grouped by material/region.
import { VoxelWorld, INV_VS, VS } from '../../src/engine/world';
import { buildTerrain } from '../../src/game/island/terrain';
import { buildHoles } from '../../src/game/island/holes';
import { buildBackNine } from '../../src/game/island/backnine';
import { buildDistricts } from '../../src/game/island/districts';
import { Builder } from '../../src/game/island/build';
import { WORLD_W, WORLD_D, WORLD_H } from '../../src/game/island/plan';
import { MATERIALS } from '../../src/engine/materials';
const world = new VoxelWorld(WORLD_W * INV_VS, WORLD_H * INV_VS, WORLD_D * INV_VS);
const t = buildTerrain(world);
const b = new Builder(world);
const holes = buildHoles(b, t); holes.push(...buildBackNine(b, t));
buildDistricts(b, t);
const n = +process.argv[2];
const h = holes.find((e) => e.n === n);
const bx = b.tagBox.get(h.targetTag);
const groups = new Map();
for (let y = bx[1]; y <= bx[4]; y++) for (let z = bx[2]; z <= bx[5]; z++) for (let x = bx[0]; x <= bx[3]; x++) {
  if (world.getTag(x, y, z) !== h.targetTag || !world.get(x, y, z)) continue;
  for (const [dx, dy, dz] of [[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[0,0,1],[0,0,-1]]) {
    const m = world.get(x + dx, y + dy, z + dz);
    if (!m || world.getTag(x + dx, y + dy, z + dz) === h.targetTag) continue;
    const key = `${MATERIALS[m]?.name ?? m} tag ${world.getTag(x + dx, y + dy, z + dz)} dir ${dx},${dy},${dz}`;
    const g = groups.get(key) ?? { n: 0, x0: 1e9, x1: -1e9, y0: 1e9, y1: -1e9, z0: 1e9, z1: -1e9 };
    g.n++; g.x0 = Math.min(g.x0, x); g.x1 = Math.max(g.x1, x); g.y0 = Math.min(g.y0, y); g.y1 = Math.max(g.y1, y); g.z0 = Math.min(g.z0, z); g.z1 = Math.max(g.z1, z);
    groups.set(key, g);
  }
}
for (const [k, g] of groups) console.log(`${k.padEnd(40)} n=${g.n} x ${(g.x0 * VS).toFixed(2)}..${((g.x1 + 1) * VS).toFixed(2)} y ${(g.y0 * VS).toFixed(2)}..${((g.y1 + 1) * VS).toFixed(2)} z ${(g.z0 * VS).toFixed(2)}..${((g.z1 + 1) * VS).toFixed(2)}`);
