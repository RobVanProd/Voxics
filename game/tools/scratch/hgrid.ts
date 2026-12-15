// @ts-nocheck
// Scratch: terrain height grid. args: x0 x1 z0 z1 step
import { buildTerrain } from '../../src/game/island/terrain';
import { VoxelWorld, INV_VS } from '../../src/engine/world';
import { WORLD_W, WORLD_D, WORLD_H } from '../../src/game/island/plan';
const [x0, x1, z0, z1, st] = process.argv.slice(2).map(Number);
const world = new VoxelWorld(WORLD_W * INV_VS, WORLD_H * INV_VS, WORLD_D * INV_VS);
const t = buildTerrain(world);
let hdr = '      '; for (let x = x0; x <= x1; x += st) hdr += String(x).padStart(5); console.log(hdr);
for (let z = z0; z <= z1; z += st) { let r = String(z).padStart(5) + ' '; for (let x = x0; x <= x1; x += st) r += t.heightAt(x, z).toFixed(1).padStart(5); console.log(r); }
