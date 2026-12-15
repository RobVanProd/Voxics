// Keystone Isle world generation: terrain, then holes, then districts.

import { VoxelWorld, INV_VS } from '../../engine/world';
import { buildTerrain, Terrain } from './terrain';
import { buildHoles, HoleSpec } from './holes';
import { buildBackNine } from './backnine';
import { buildDistricts, DistrictInfo } from './districts';
import { Builder } from './build';
import { WORLD_W, WORLD_D, WORLD_H } from './plan';
import { analyzeStructure } from '../../engine/structure';
import { isAnchor } from '../../engine/materials';

export interface Island {
  world: VoxelWorld;
  terrain: Terrain;
  holes: HoleSpec[];
  districts: DistrictInfo;
  tagBox: Map<number, [number, number, number, number, number, number]>;
  /** chimney caps (Builder.chimneys) for ambient smoke */
  chimneys: number[];
  ms: { terrain: number; holes: number; districts: number; settle: number; total: number };
  /** generator residue removed by the settle pass, and loose pieces left in place */
  settle: { removedPieces: number; removedVoxels: number; loose: { n: number; at: [number, number, number] }[] };
}

/**
 * Settle pass: run the structural analysis over every built voxel once.
 * Small pieces that would fall at the first disturbance (trim fragments,
 * sail slats) are generator residue and are removed; larger loose pieces
 * (moored boats) stay and are reported.
 */
function settleWorld(world: VoxelWorld): Island['settle'] {
  const seeds: number[] = [];
  for (let y = 0; y < world.ny; y += 2) for (let z = 0; z < world.nz; z += 2) for (let x = 0; x < world.nx; x += 2) {
    const m = world.get(x, y, z);
    if (m && !isAnchor[m]) seeds.push(x, y, z);
  }
  const res = analyzeStructure(world, seeds, { maxComponent: 4_000_000 });
  const out: Island['settle'] = { removedPieces: 0, removedVoxels: 0, loose: [] };
  for (const p of res.pieces) {
    const n = p.coords.length / 3;
    if (n < 120) {
      for (let i = 0; i < p.coords.length; i += 3) { world.setRaw(p.coords[i], p.coords[i + 1], p.coords[i + 2], 0); world.setTagRaw(p.coords[i], p.coords[i + 1], p.coords[i + 2], 0); }
      out.removedPieces++; out.removedVoxels += n;
    } else out.loose.push({ n, at: [p.coords[0], p.coords[1], p.coords[2]] });
  }
  return out;
}

export function generateIsland(): Island {
  const t0 = performance.now();
  const world = new VoxelWorld(WORLD_W * INV_VS, WORLD_H * INV_VS, WORLD_D * INV_VS);
  const terrain = buildTerrain(world);
  const t1 = performance.now();
  const b = new Builder(world);
  const holes = buildHoles(b, terrain);
  holes.push(...buildBackNine(b, terrain));
  const t2 = performance.now();
  const districts = buildDistricts(b, terrain);
  const t3 = performance.now();
  const settle = settleWorld(world);
  const t4 = performance.now();
  world.compact();
  return { world, terrain, holes, districts, tagBox: b.tagBox, chimneys: b.chimneys, settle, ms: { terrain: t1 - t0, holes: t2 - t1, districts: t3 - t2, settle: t4 - t3, total: performance.now() - t0 } };
}

const nextFrame = () => new Promise<void>((r) => setTimeout(r, 0));

/** the same generation in stages, yielding to the page between them */
export async function generateIslandAsync(progress: (label: string, frac: number) => void): Promise<Island> {
  const t0 = performance.now();
  progress('Raising the island', 0.05); await nextFrame();
  const world = new VoxelWorld(WORLD_W * INV_VS, WORLD_H * INV_VS, WORLD_D * INV_VS);
  const terrain = buildTerrain(world);
  const t1 = performance.now();
  progress('Building the condemned', 0.4); await nextFrame();
  const b = new Builder(world);
  const holes = buildHoles(b, terrain);
  holes.push(...buildBackNine(b, terrain));
  const t2 = performance.now();
  progress('Laying out the districts', 0.55); await nextFrame();
  const districts = buildDistricts(b, terrain);
  const t3 = performance.now();
  progress('Checking every wall stands', 0.8); await nextFrame();
  const settle = settleWorld(world);
  const t4 = performance.now();
  world.compact();
  return { world, terrain, holes, districts, tagBox: b.tagBox, chimneys: b.chimneys, settle, ms: { terrain: t1 - t0, holes: t2 - t1, districts: t3 - t2, settle: t4 - t3, total: performance.now() - t0 } };
}
