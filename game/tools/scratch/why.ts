// Scratch: build the island WITHOUT the settle pass result applied? (settle already ran) -> rebuild raw and analyse targets
import { VoxelWorld, INV_VS, VS } from '../../src/engine/world';
import { buildTerrain } from '../../src/game/island/terrain';
import { buildHoles } from '../../src/game/island/holes';
import { buildBackNine } from '../../src/game/island/backnine';
import { buildDistricts } from '../../src/game/island/districts';
import { Builder } from '../../src/game/island/build';
import { WORLD_W, WORLD_D, WORLD_H } from '../../src/game/island/plan';
import { analyzeStructure } from '../../src/engine/structure';
const world = new VoxelWorld(WORLD_W * INV_VS, WORLD_H * INV_VS, WORLD_D * INV_VS);
const t = buildTerrain(world);
const b = new Builder(world);
const holes = buildHoles(b, t); holes.push(...buildBackNine(b, t));
buildDistricts(b, t);
const only = process.argv.slice(2).map(Number);
for (const h of holes) {
  if (only.length && !only.includes(h.n)) continue;
  const bx = b.tagBox.get(h.targetTag)!;
  const seeds: number[] = [];
  for (let y = bx[1]; y <= bx[4]; y++) for (let z = bx[2]; z <= bx[5]; z++) for (let x = bx[0]; x <= bx[3]; x++) if (world.getTag(x, y, z) === h.targetTag && world.get(x, y, z)) seeds.push(x, y, z);
  const res = analyzeStructure(world, seeds, { maxComponent: 4_000_000 });
  console.log(`hole ${h.n} visited ${res.visited} pieces ${res.pieces.length} crushed ${res.crushed.length / 3}`);
  for (const p of res.pieces) {
    let x0 = 1e9, y0 = 1e9, z0 = 1e9, x1 = -1e9, y1 = -1e9, z1 = -1e9;
    for (let i = 0; i < p.coords.length; i += 3) { x0 = Math.min(x0, p.coords[i]); x1 = Math.max(x1, p.coords[i]); y0 = Math.min(y0, p.coords[i + 1]); y1 = Math.max(y1, p.coords[i + 1]); z0 = Math.min(z0, p.coords[i + 2]); z1 = Math.max(z1, p.coords[i + 2]); }
    console.log(`  ${p.reason} n=${p.coords.length / 3} x ${(x0 * VS).toFixed(2)}..${((x1 + 1) * VS).toFixed(2)} y ${(y0 * VS).toFixed(2)}..${((y1 + 1) * VS).toFixed(2)} z ${(z0 * VS).toFixed(2)}..${((z1 + 1) * VS).toFixed(2)} ${p.dir ? 'dir ' + p.dir.map((d) => d.toFixed(2)).join(',') : ''}`);
  }
}
