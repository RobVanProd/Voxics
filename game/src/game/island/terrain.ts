// Keystone Isle terrain: art-directed height field filled into voxels.

import { VoxelWorld, CS, VS, INV_VS } from '../../engine/world';
import { M } from '../../engine/materials';
import { fbm2, noise2, smoothstep, lerp, clamp, hash2 } from '../../engine/noise';
import {
  SEA, PLATEAUS, QUARRY, SEA_STACK, QUAY, ROADS, coastDistance, polylineDistance, polylineLength, polylinePoint, V2,
} from './plan';

export interface Terrain {
  /** per voxel column, metres */
  height: Float32Array;
  /** surface material per column */
  surface: Uint8Array;
  /** 1 where a road surface lies */
  road: Uint8Array;
  nx: number;
  nz: number;
  heightAt(xm: number, zm: number): number;
  /** top voxel y index (inclusive) at a voxel column */
  topY(vx: number, vz: number): number;
}

function cliffiness(x: number, z: number, d: number): number {
  // Gull Point and the north coast are cliffs; the sea stack too
  const gp = smoothstep(46, 26, Math.hypot(x - 46, z - 46));
  const north = smoothstep(30, 18, z) * smoothstep(150, 120, x) * 0.85;
  const west = smoothstep(40, 30, x) * smoothstep(120, 90, z) * 0.7;
  return clamp(Math.max(gp, north, west) + noise2(x * 0.05, z * 0.05, 77) * 0.3, 0, 1) * smoothstep(-14, -2, d);
}

function beachiness(x: number, z: number): number {
  const east = smoothstep(196, 214, x) * smoothstep(64, 84, z) * smoothstep(160, 146, z);
  const cove = smoothstep(26, 12, Math.hypot(x - 62, z - 186));
  const southwest = smoothstep(18, 6, Math.hypot(x - 40, z - 176));
  return clamp(Math.max(east, cove, southwest), 0, 1);
}

function baseHeight(x: number, z: number): number {
  const dn = fbm2(x * 0.02, z * 0.02, 3, 11) * 6;
  const d = coastDistance(x, z) + dn;
  const seabed = SEA - 2.2 - 4.5 * smoothstep(0, 30, -d) + fbm2(x * 0.05, z * 0.05, 2, 5) * 0.8;
  const hills = 11.5 + fbm2(x * 0.012, z * 0.012, 4, 3) * 9 + Math.max(0, fbm2(x * 0.03, z * 0.03, 3, 9)) * 4;
  // generic coast
  let inland = hills;
  for (const p of PLATEAUS) {
    const dist = Math.hypot(x - p.c[0], z - p.c[1]);
    const w = smoothstep(p.r + p.fall, p.r, dist);
    const ph = p.h + fbm2(x * 0.04, z * 0.04, 2, 21) * (p.name === 'gullpoint' ? 0.8 : 0.35);
    inland = lerp(inland, ph, w);
  }
  const normal = lerp(seabed, inland, smoothstep(-3, 12, d));
  const beachTop = Math.min(inland, SEA - 1.0 + Math.max(0, d + 6) * 0.13);
  const beach = d < -6 ? seabed : Math.max(seabed, beachTop);
  const cliffH = d > 1.0 ? inland : lerp(seabed, inland, smoothstep(-0.5, 1.0, d) * 0.4);
  let h = lerp(normal, beach, beachiness(x, z));
  h = lerp(h, cliffH, cliffiness(x, z, d));
  // sea stack
  const ds = Math.hypot(x - SEA_STACK.c[0], z - SEA_STACK.c[1]) + noise2(x * 0.3, z * 0.3, 4) * 1.5;
  if (ds < SEA_STACK.r + 6) {
    const top = SEA_STACK.h + noise2(x * 0.2, z * 0.2, 8) * 0.6;
    const sh = ds < SEA_STACK.r ? top : lerp(top, seabed, smoothstep(SEA_STACK.r, SEA_STACK.r + 2.5, ds));
    h = Math.max(h, sh);
  }
  // harbour: dredged basin south of the quay line
  if (x > QUAY.x0 - 2 && x < QUAY.x1 + 2 && z > QUAY.z - 1 && z < 182) {
    if (z >= QUAY.z) h = Math.min(h, SEA - 3.2 + fbm2(x * 0.1, z * 0.1, 2, 2) * 0.3);
  }
  if (x > QUAY.x0 && x < QUAY.x1 && z > 150 && z < QUAY.z) h = Math.max(h, QUAY.top);
  // quarry pit with benches
  const dq = Math.hypot(x - QUARRY.c[0], z - QUARRY.c[1]) + noise2(x * 0.08, z * 0.08, 31) * 1.5;
  if (dq < QUARRY.r + 4) {
    const t = clamp((dq - 4) / QUARRY.r, 0, 1);
    const raw = lerp(QUARRY.floor, QUARRY.rim + 1, t);
    const benched = Math.floor(raw / 1.5) * 1.5 + smoothstep(0.6, 1.0, (raw / 1.5) % 1) * 1.5;
    h = Math.min(h, benched);
  }
  return h;
}

export function buildTerrain(world: VoxelWorld): Terrain {
  const nx = world.nx, nz = world.nz;
  const height = new Float32Array(nx * nz);
  const surface = new Uint8Array(nx * nz);
  const road = new Uint8Array(nx * nz);
  // coarse base height at 1 m, bilinear up to voxel columns
  const cw = Math.ceil(nx * VS) + 2, cd = Math.ceil(nz * VS) + 2;
  const coarse = new Float32Array(cw * cd);
  for (let j = 0; j < cd; j++) for (let i = 0; i < cw; i++) coarse[i + j * cw] = baseHeight(i, j);
  const sampleCoarse = (x: number, z: number) => {
    const i = clamp(Math.floor(x), 0, cw - 2), j = clamp(Math.floor(z), 0, cd - 2);
    const fx = clamp(x - i, 0, 1), fz = clamp(z - j, 0, 1);
    const a = coarse[i + j * cw], b = coarse[i + 1 + j * cw], c = coarse[i + (j + 1) * cw], d = coarse[i + 1 + (j + 1) * cw];
    return lerp(lerp(a, b, fx), lerp(c, d, fx), fz);
  };

  // road profiles: smoothed terrain along each road, sampled every metre
  const profiles = ROADS.map((r) => {
    const L = polylineLength(r.pts);
    const n = Math.ceil(L) + 1;
    const raw = new Float32Array(n);
    for (let i = 0; i < n; i++) {
      const { p } = polylinePoint(r.pts, Math.min(i, L));
      raw[i] = Math.max(sampleCoarse(p[0], p[1]), SEA + 1.4);
    }
    const sm = new Float32Array(n);
    const win = r.kind === 'concrete' ? 2 : 9;
    for (let i = 0; i < n; i++) {
      let s = 0, c = 0;
      for (let k = -win; k <= win; k++) { const q = clamp(i + k, 0, n - 1); s += raw[q]; c++; }
      sm[i] = s / c;
    }
    if (r.kind === 'concrete') sm.fill(SEA + 1.6);
    return { road: r, L, h: sm };
  });

  for (let vz = 0; vz < nz; vz++) {
    for (let vx = 0; vx < nx; vx++) {
      const x = (vx + 0.5) * VS, z = (vz + 0.5) * VS;
      let h = sampleCoarse(x, z);
      let roadKind = -1, best = 1e9, lateral = 0, along = 0;
      for (let ri = 0; ri < profiles.length; ri++) {
        const pr = profiles[ri];
        const q = polylineDistance(pr.road.pts, x, z);
        const half = pr.road.w / 2;
        if (q.d > half + 7) continue;
        const rh = pr.h[clamp(Math.round(q.s), 0, pr.h.length - 1)];
        const wgt = smoothstep(half + 7, half + 0.6, q.d);
        if (pr.road.kind === 'concrete') {
          if (q.d < half) h = rh;
        } else {
          h = lerp(h, rh, wgt);
        }
        if (q.d < half && q.d < best) { best = q.d; roadKind = ri; lateral = q.d; along = q.s; }
      }
      const idx = vx + vz * nx;
      height[idx] = h;
      if (roadKind >= 0) {
        const r = ROADS[roadKind];
        road[idx] = 1;
        let m: number = r.kind === 'asphalt' ? M.ASPHALT : r.kind === 'cobble' ? M.COBBLE : r.kind === 'gravel' ? M.GRAVEL : M.CONCRETE;
        if (r.kind === 'asphalt' && r.w >= 5 && lateral < 0.14 && (along % 3) < 1.6) m = M.ROAD_LINE;
        if (r.kind === 'asphalt' && lateral > r.w / 2 - 0.3) m = M.GRAVEL;
        surface[idx] = m;
      }
    }
  }

  // surface materials from slope, height and noise
  const topY = (vx: number, vz: number) => Math.round(height[vx + vz * nx] * INV_VS) - 1;
  for (let vz = 0; vz < nz; vz++) {
    for (let vx = 0; vx < nx; vx++) {
      const idx = vx + vz * nx;
      if (road[idx]) continue;
      const x = vx * VS, z = vz * VS;
      const h = height[idx];
      const hx0 = height[Math.max(0, vx - 4) + vz * nx], hx1 = height[Math.min(nx - 1, vx + 4) + vz * nx];
      const hz0 = height[vx + Math.max(0, vz - 4) * nx], hz1 = height[vx + Math.min(nz - 1, vz + 4) * nx];
      const slope = Math.hypot(hx1 - hx0, hz1 - hz0) / 2.0;
      let m: number;
      const n1 = fbm2(x * 0.06, z * 0.06, 3, 41);
      const n2 = hash2(vx, vz, 7);
      if (h < SEA - 0.25) m = slope > 0.9 ? M.ROCK : (h < SEA - 2.5 && n1 > 0.1 ? M.ROCK_DARK : M.SAND);
      else if (h < SEA + 0.35) m = slope > 1.1 ? M.ROCK : M.SAND_WET;
      else if (slope > 1.25) m = n1 > 0 ? M.CLIFF : M.ROCK;
      else if (h < SEA + 1.3 && beachiness(x, z) > 0.3) m = M.SAND;
      else if (slope > 0.8) m = n2 > 0.5 ? M.DIRT : M.ROCK;
      else if (n1 > 0.22) m = M.GRASS_DRY;
      else if (n1 > -0.05) m = n2 > 0.985 && n1 > 0.1 ? M.FLOWER_Y : M.GRASS2;
      else m = M.GRASS;
      // quarry pit floor and benches
      const dq = Math.hypot(x - QUARRY.c[0], z - QUARRY.c[1]);
      if (dq < QUARRY.r + 3) m = n2 > 0.4 ? M.GRAVEL : M.ROCK;
      surface[idx] = m;
    }
  }

  // fill voxels. Chunks entirely below the lowest surface minus margin stay uniform rock.
  const cyN = world.cy, cxN = world.cx, czN = world.cz;
  for (let cz = 0; cz < czN; cz++) {
    for (let cx = 0; cx < cxN; cx++) {
      let minTop = 1e9;
      for (let z = 0; z < CS; z++) for (let x = 0; x < CS; x++) {
        const vx = cx * CS + x, vz = cz * CS + z;
        minTop = Math.min(minTop, topY(vx, vz));
      }
      const solidBelow = minTop - 5; // voxels below this y are rock in every column
      for (let cy = 0; cy < cyN; cy++) {
        const ci = world.chunkIndex(cx, cy, cz);
        if ((cy + 1) * CS - 1 <= solidBelow) { world.uniform[ci] = M.ROCK; world.chunks[ci] = null; }
      }
      for (let z = 0; z < CS; z++) for (let x = 0; x < CS; x++) {
        const vx = cx * CS + x, vz = cz * CS + z;
        const idx = vx + vz * nx;
        const top = topY(vx, vz);
        const sm = surface[idx];
        const startY = Math.max(0, Math.floor((solidBelow + 1) / CS) * CS);
        for (let y = startY; y <= top && y < world.ny; y++) {
          let m: number = M.ROCK;
          const depth = top - y;
          if (depth === 0) m = sm;
          else if (depth < 4) {
            if (sm === M.SAND || sm === M.SAND_WET) m = M.SAND;
            else if (sm === M.ROCK || sm === M.CLIFF || sm === M.ROCK_DARK) m = sm;
            else if (sm === M.ASPHALT || sm === M.ROAD_LINE || sm === M.COBBLE || sm === M.CONCRETE) m = M.GRAVEL;
            else m = M.DIRT;
          } else if (depth < 9 && (sm === M.CLIFF)) m = M.CLIFF;
          world.setRaw(vx, y, vz, m);
        }
      }
    }
  }

  const heightAt = (xm: number, zm: number) => {
    const vx = clamp(Math.floor(xm * INV_VS), 0, nx - 1), vz = clamp(Math.floor(zm * INV_VS), 0, nz - 1);
    return height[vx + vz * nx];
  };
  return {
    height, surface, road, nx, nz, heightAt,
    topY: (vx, vz) => topY(clamp(vx, 0, nx - 1), clamp(vz, 0, nz - 1)),
  };
}

export type { V2 };
