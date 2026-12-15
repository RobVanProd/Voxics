// Keystone Isle districts: everything that is not a hole target.

import { M } from '../../engine/materials';
import { INV_VS, VS } from '../../engine/world';
import { mulberry32, fbm2, hash2 } from '../../engine/noise';
import { Builder, Frame } from './build';
import {
  townhouse, warehouse, deciduousTree, pineTree, palmTree, bush, lampPost, bench, crates, barrel, boat,
  WALL_COLORS, SHUTTER_COLORS, pick, prepareSite,
} from './structures';
import { SEA, SITES, QUAY, QUARRY, ROADS, polylineDistance, coastDistance, V2 } from './plan';
import { Terrain } from './terrain';
import { TAG } from './holes';

const v = (m: number) => Math.round(m * INV_VS);

export interface DistrictInfo {
  /** 1 m occupancy grid: buildings, roads, holes */
  occ: Uint8Array;
  ow: number;
  od: number;
  spawns: { buggy: [number, number, number][]; truck: [number, number, number][]; skiff: [number, number, number][] };
  landmarks: { name: string; x: number; z: number }[];
}

export function buildDistricts(b: Builder, t: Terrain): DistrictInfo {
  const ow = Math.ceil(t.nx * VS), od = Math.ceil(t.nz * VS);
  const occ = new Uint8Array(ow * od);
  const mark = (x0: number, z0: number, x1: number, z1: number, val = 1) => {
    for (let z = Math.max(0, Math.floor(z0)); z <= Math.min(od - 1, Math.ceil(z1)); z++)
      for (let x = Math.max(0, Math.floor(x0)); x <= Math.min(ow - 1, Math.ceil(x1)); x++) occ[x + z * ow] = val;
  };
  // roads
  for (let z = 0; z < od; z++) for (let x = 0; x < ow; x++) {
    if (t.road[v(x + 0.5) + v(z + 0.5) * t.nx]) occ[x + z * ow] = 2;
  }
  const gy = (x: number, z: number) => Math.round(t.heightAt(x, z) * INV_VS);
  const maxGy = (x0: number, z0: number, x1: number, z1: number) => {
    let m = -1;
    for (let z = z0; z <= z1; z += 1) for (let x = x0; x <= x1; x += 1) m = Math.max(m, gy(x, z));
    return Math.max(m, gy(x1, z1));
  };
  const info: DistrictInfo = { occ, ow, od, spawns: { buggy: [], truck: [], skiff: [] }, landmarks: [] };
  const R = mulberry32(2024);

  // reserve hole sites
  mark(96, 163, 106, 176, 3);
  mark(8, 188, 32, 208, 3);
  mark(80, 92, 96, 108, 3);
  mark(34, 20, 50, 38, 3);
  mark(108, 52, 126, 72, 3);
  mark(148, 36, 164, 52, 3);
  mark(170, 30, 200, 50, 3);
  mark(186, 102, 206, 118, 3);
  mark(156, 162, 176, 176, 3);

  // ------------------------------------------------------------ quay & piers
  const quayTop = v(QUAY.top) - 1; // top voxel of the quay surface
  for (let x = v(QUAY.x0); x <= v(QUAY.x1); x++) {
    for (let z = v(QUAY.z) - 2; z <= v(QUAY.z) - 1; z++) {
      for (let y = quayTop; y >= v(SEA - 4); y--) b.set(x, y, z, y === quayTop ? M.STONE : M.CONCRETE_DARK);
    }
    // apron surface
    for (let z = v(156.5); z < v(QUAY.z) - 2; z++) b.set(x, quayTop, z, (x + z) % 9 === 0 ? M.STONE : M.COBBLE);
    if ((x - v(QUAY.x0)) % 20 === 4) b.box(x, quayTop + 1, v(QUAY.z) - 2, x + 1, quayTop + 2, v(QUAY.z) - 1, M.BLACK);
  }
  // west pier (wood) and its piles
  {
    const p = SITES.westPier;
    const x0 = v(p.x - 1), x1 = v(p.x + 1) - 1;
    for (let z = v(p.z0); z <= v(p.z1); z++) for (let x = x0; x <= x1; x++) b.set(x, quayTop, z, (z % 4 === 0) ? M.WOOD_DARK : M.WOOD);
    for (let z = v(p.z0) + 6; z <= v(p.z1); z += 8) for (const x of [x0, x1 - 1]) b.box(x, gy(x * VS, z * VS) - 1, z, x + 1, quayTop - 1, z + 1, M.WOOD_DARK);
    for (let z = v(p.z0); z <= v(p.z1); z += 4) { b.set(x0, quayTop + 1, z, M.WOOD_DARK); b.set(x1, quayTop + 1, z, M.WOOD_DARK); }
    b.box(x0, quayTop + 1, v(p.z0), x0, quayTop + 3, v(p.z1), M.WOOD_DARK);
    lampPost(b, x1, quayTop + 1, v(p.z1) - 2, 0, -1);
    mark(p.x - 1, p.z0, p.x + 1, p.z1, 2);
    info.spawns.skiff.push([p.x - 3.6, SEA, p.z1 - 2.5]);
  }
  // east fishing pier with boats
  {
    const x0 = v(148), x1 = v(150) - 1;
    for (let z = v(162); z <= v(174); z++) for (let x = x0; x <= x1; x++) b.set(x, quayTop, z, z % 4 === 0 ? M.WOOD_DARK : M.WOOD);
    for (let z = v(164); z <= v(174); z += 8) for (const x of [x0, x1 - 1]) b.box(x, gy(x * VS, z * VS) - 1, z, x + 1, quayTop - 1, z + 1, M.WOOD_DARK);
    const hulls = [M.HULL_B, M.HULL_R, M.HULL_W];
    for (let i = 0; i < 3; i++) {
      const side = i % 2 === 0 ? -1 : 1;
      const f = b.frame(side < 0 ? x0 - 10 : x1 + 3, v(SEA) - 2, v(164.5 + i * 3.4), 1);
      boat(f, 20 + (i % 2) * 4, hulls[i], 50 + i);
    }
    mark(147, 162, 151, 175, 2);
  }
  // crane pier (concrete) east of the cannery
  {
    const x0 = v(168), x1 = v(174.5) - 1, z0 = v(162), z1 = v(172) - 1;
    for (let z = z0; z <= z1; z++) for (let x = x0; x <= x1; x++) b.set(x, quayTop, z, M.CONCRETE);
    for (let z = z0; z <= z1; z += 6) for (let x = x0; x <= x1; x += 6) b.box(x, gy(x * VS, z * VS) - 2, z, x + 1, quayTop - 1, z + 1, M.CONCRETE_DARK);
    b.box(x0, quayTop - 2, z1 - 1, x1, quayTop - 1, z1, M.CONCRETE_DARK);
  }

  // ------------------------------------------------------------- clubhouse
  {
    b.tag = TAG.protect(1);
    const f = b.frame(v(95), maxGy(95, 148, 104, 156), v(156), 0);
    // front faces north (street); build with rot 0 at z=148.5
    const g = b.frame(v(95), maxGy(95, 148, 104, 156), v(148.5), 0);
    void f;
    townhouse(g, { w: 34, d: 28, floors: 2, wall: M.PAINT_W, trim: M.SHEET_GREEN, roof: M.SHEET_GREEN, shutter: M.SHEET_GREEN, seed: 5, ridgeAlongU: true, ground: 'house', doorOpen: true, balcony: true });
    // veranda on the water side
    const base = maxGy(95, 148, 104, 156);
    for (let x = v(95); x < v(95) + 34; x++) for (let z = v(155.5); z <= v(156.5); z++) b.set(x, base, z, M.WOOD_PALE);
    for (let x = v(95); x < v(95) + 34; x += 6) b.box(x, base + 1, v(156.5), x, base + 10, v(156.5), M.PAINT_W);
    b.box(v(95), base + 11, v(155.5), v(95) + 33, base + 11, v(156.5), M.SHEET_GREEN);
    // sign
    b.box(v(97), base + 26, v(148.5) - 1, v(102), base + 28, v(148.5) - 1, M.SHEET_GREEN);
    b.box(v(97.5), base + 27, v(148.5) - 2, v(101.5), base + 27, v(148.5) - 2, M.BRASS);
    b.tag = 0;
    // flagpole
    b.box(v(104.5), base, v(150), v(104.5), base + 36, v(150), M.STEEL_W);
    b.footing(v(104.5), base - 1, v(150), M.STONE_DARK);
    b.box(v(104.5) + 1, base + 30, v(150), v(104.5) + 6, base + 35, v(150), M.SHEET_GREEN);
    b.box(v(104.5) + 2, base + 32, v(150), v(104.5) + 4, base + 33, v(150), M.BRASS);
    mark(94, 147, 105, 157);
    info.landmarks.push({ name: 'Keystone Club', x: 99, z: 151 });
    info.spawns.buggy.push([101, 0, 146.5]);
  }

  // ----------------------------------------------------- Harbour Street rows
  const roofs = [M.TILE, M.TILE, M.SLATE];
  // north side, fronts facing south at z=141.5
  {
    let x = 178;
    let i = 0;
    while (x > 108) {
      const w = 22 + Math.floor(R() * 4) * 2;
      const wm = w * VS;
      if (x - wm < 107) break;
      const floors = 2 + (R() < 0.45 ? 1 : 0);
      const f = b.frame(v(x) - 1, maxGy(x - wm, 134, x, 141.5), v(141.5), 2);
      townhouse(f, {
        w, d: 26, floors, wall: pick(R, WALL_COLORS), trim: R() < 0.7 ? M.PLASTER_W : M.STONE, roof: pick(R, roofs),
        shutter: pick(R, SHUTTER_COLORS), seed: 100 + i, ground: R() < 0.35 ? (R() < 0.5 ? 'cafe' : 'shop') : 'house',
        balcony: R() < 0.4, chimney: R() < 0.5, ridgeAlongU: R() < 0.6,
      });
      mark(x - wm, 133, x, 142);
      x -= wm + 0.75;
      i++;
    }
    // one house west of Hill Road
    const f = b.frame(v(101.5), maxGy(95, 134, 101.5, 141.5), v(141.5), 2);
    townhouse(f, { w: 26, d: 26, floors: 2, wall: M.PLASTER_YELLOW, trim: M.PLASTER_W, roof: M.TILE, shutter: M.HULL_B, seed: 91, chimney: true });
    mark(94, 133, 102, 142);
  }
  // quay row, fronts facing the water at z=156
  {
    const spots: [number, number, string][] = [[113, 121, 'cafe'], [121.5, 129, 'shop'], [129.5, 137.5, 'house']];
    let i = 0;
    for (const [xa, xb, kind] of spots) {
      const w = Math.round((xb - xa) * INV_VS);
      const f = b.frame(v(xb) - 1, maxGy(xa, 149, xb, 156), v(156), 2);
      townhouse(f, { w, d: 24, floors: 2 + (i % 2), wall: pick(R, WALL_COLORS), trim: M.PLASTER_W, roof: pick(R, roofs), shutter: pick(R, SHUTTER_COLORS), seed: 300 + i, ground: kind as 'cafe', balcony: i === 1, chimney: i !== 1 });
      mark(xa, 149, xb, 157);
      i++;
    }
    // fish market hall (protected for hole 9)
    b.tag = TAG.protect(10);
    {
      const x0 = v(139.5), x1 = v(152.5) - 1, z0 = v(148.5), z1 = v(156.5) - 1;
      const base = maxGy(139.5, 148.5, 152.5, 156.5);
      prepareSite(b.frame(x0, base, z0, 0), 0, 0, x1 - x0, z1 - z0, 30, M.STONE_DARK);
      b.box(x0, base, z0, x1, base, z1, M.STONE);
      for (let x = x0; x <= x1; x += 9) for (const z of [z0, z1 - 1]) b.box(x, base + 1, z, x + 1, base + 13, z + 1, M.PLASTER_W);
      b.box(x1 - 1, base + 1, z0, x1, base + 13, z0 + 1, M.PLASTER_W); b.box(x1 - 1, base + 1, z1 - 1, x1, base + 13, z1, M.PLASTER_W);
      b.box(x0, base + 14, z0, x1, base + 14, z1, M.WOOD_DARK);
      for (let k = 0; k < 9; k++) for (let x = x0 - 1; x <= x1 + 1; x++) {
        for (let q = -1; q <= 1; q++) { b.set(x, base + 15 + k, z0 + q + k * 2, M.TILE); b.set(x, base + 15 + k, z1 - q - k * 2, M.TILE); }
      }
      for (let k = 0; k < 9; k++) for (let z = z0 + k * 2 + 1; z <= z1 - k * 2 - 1; z++) { b.set(x0, base + 15 + k, z, M.PLASTER_W); b.set(x1, base + 15 + k, z, M.PLASTER_W); }
      // stalls
      for (let x = x0 + 4; x < x1 - 4; x += 12) { b.box(x, base + 1, z0 + 8, x + 6, base + 4, z0 + 10, M.WOOD); b.box(x, base + 5, z0 + 9, x + 6, base + 5, z0 + 9, M.SHEET); b.box(x + 1, base + 5, z0 + 8, x + 5, base + 5, z0 + 8, M.PAINT_W); }
      b.box(x0 + 10, base + 10, z1 + 1, x1 - 10, base + 12, z1 + 1, M.HULL_B);
    }
    b.tag = 0;
    mark(139, 148, 153, 157);
    // harbour master with a clock tower
    {
      const f = b.frame(v(160.5) - 1, maxGy(154, 149, 160.5, 156), v(156), 2);
      const r = townhouse(f, { w: 26, d: 24, floors: 3, wall: M.STONE, trim: M.PLASTER_W, roof: M.SLATE, shutter: M.HULL_B, seed: 410, ridgeAlongU: true });
      const base = maxGy(154, 149, 160.5, 156);
      const tx = v(157), tz = v(152);
      b.box(tx - 3, base + r.top, tz - 3, tx + 2, base + r.top + 16, tz + 2, M.STONE);
      b.box(tx - 1, base + r.top + 10, tz - 4, tx, base + r.top + 13, tz - 4, M.PAINT_W);
      b.box(tx - 2, base + r.top + 11, tz - 4, tx + 1, base + r.top + 12, tz - 4, M.PAINT_W);
      b.set(tx, base + r.top + 11, tz - 5, M.BLACK); b.set(tx, base + r.top + 12, tz - 5, M.BLACK);
      for (let k = 0; k < 5; k++) b.box(tx - 3 + k, base + r.top + 17 + k, tz - 3 + k, tx + 2 - k, base + r.top + 17 + k, tz + 2 - k, M.COPPER);
      mark(153.5, 149, 161, 157);
      info.landmarks.push({ name: 'Harbour Master', x: 157, z: 152 });
    }
    // warehouse near the cannery
    {
      const f = b.frame(v(162), maxGy(162, 147, 174, 156), v(147.5), 0);
      warehouse(f, 44, 34, 20, 7);
      mark(161.5, 147, 174, 156);
    }
    // quay furniture
    for (let x = 102; x < 172; x += 10) {
      if (x > 138 && x < 153) continue;
      lampPost(b, v(x), quayTop + 1, v(157.2), 0, 1);
    }
    for (const x of [116, 132, 158]) bench(b.frame(v(x), quayTop + 1, v(158), 0), 0, 0);
    for (const [x, z] of [[164, 158], [168, 159], [110, 158.5], [154, 159]] as V2[]) crates(b, v(x), quayTop + 1, v(z), Math.floor(x * 7 + z));
    for (const [x, z] of [[166, 160], [166.8, 160.2], [152.5, 159.5]] as V2[]) barrel(b, v(x), quayTop + 1, v(z), R() < 0.5 ? M.HULL_B : M.RUST);
    // nets drying on frames
    for (const x of [136.5, 109.5]) {
      b.box(v(x), quayTop + 1, v(159.5), v(x), quayTop + 8, v(159.5), M.WOOD_DARK);
      b.box(v(x) + 10, quayTop + 1, v(159.5), v(x) + 10, quayTop + 8, v(159.5), M.WOOD_DARK);
      for (let k = 0; k <= 10; k++) for (let y = 3; y <= 8; y++) if ((k + y) % 2 === 0) b.set(v(x) + k, quayTop + y, v(159.5), M.BLACK);
    }
    // street lamps on Harbour Street
    for (let x = 98; x < 180; x += 12) {
      lampPost(b, v(x), gy(x, 141.9), v(141.9), 0, 1);
      if (x > 108) lampPost(b, v(x + 6), gy(x + 6, 148.3), v(148.3), 0, -1);
    }
    info.landmarks.push({ name: 'Saltmouth', x: 135, z: 150 });
  }

  // --------------------------------------------------- breakwater & lighthouse
  {
    const pts = ROADS.find((r) => r.name === 'Breakwater')!.pts;
    for (let s = 0; s <= 1; s += 0.004) {
      const i = s < 0.5 ? 0 : 1, tt = s < 0.5 ? s * 2 : (s - 0.5) * 2;
      const [ax, az] = pts[i], [bx, bz] = pts[i + 1];
      const x = ax + (bx - ax) * tt, z = az + (bz - az) * tt;
      const dx = bx - ax, dz = bz - az, l = Math.hypot(dx, dz);
      const nx = -dz / l, nz = dx / l;
      for (const side of [-1, 1]) {
        const off = 2.6 + hash2(Math.floor(s * 400), side, 3) * 1.6;
        const px = x + nx * off * side, pz = z + nz * off * side;
        const r = 0.8 + hash2(Math.floor(s * 400), side, 9) * 0.9;
        if (hash2(Math.floor(s * 400), side, 1) < 0.35) b.sphere(v(px), v(SEA - 0.3), v(pz), r * INV_VS, hash2(Math.floor(s * 400), side, 2) < 0.5 ? M.ROCK : M.ROCK_DARK);
      }
    }
    // lighthouse (protected for hole 9)
    b.tag = TAG.protect(9);
    const [lx, lz] = SITES.lighthouse;
    const gx = v(lx), gz = v(lz), base = v(SEA + 1.6);
    b.cylinder(gx, gz, base - 8, base, 10, M.CONCRETE_DARK);
    for (let y = 1; y < 52; y++) {
      const r = 6.4 - y * 0.035;
      b.cylinder(gx, gz, base + y, base + y, r, Math.floor(y / 9) % 2 === 1 ? M.PAINT_R : M.PAINT_W, 1.5);
    }
    b.cylinder(gx, gz, base + 52, base + 52, 8.5, M.STEEL);
    for (let a = 0; a < 24; a++) { const an = (a / 24) * Math.PI * 2; b.box(Math.round(gx + Math.cos(an) * 8), base + 53, Math.round(gz + Math.sin(an) * 8), Math.round(gx + Math.cos(an) * 8), base + 54, Math.round(gz + Math.sin(an) * 8), M.STEEL); }
    b.cylinder(gx, gz, base + 53, base + 59, 4.5, M.GLASS, 1);
    b.box(gx - 1, base + 53, gz - 1, gx, base + 57, gz, M.LAMP);
    b.sphere(gx, base + 60, gz, 5, M.PAINT_R, 1.4, true);
    b.box(gx, base + 64, gz, gx, base + 67, gz, M.STEEL);
    b.box(gx - 1, base + 1, gz - 7, gx, base + 8, gz - 6, M.WOOD_DARK);
    b.tag = 0;
    info.landmarks.push({ name: 'Lighthouse', x: lx, z: lz });
  }

  // ------------------------------------------------------------------ Kirkvell
  {
    // plaza
    const pyv = gy(SITES.plaza[0], SITES.plaza[1]);
    for (let z = v(104); z < v(116); z++) for (let x = v(62); x < v(80); x++) {
      const top = t.topY(x, z);
      b.set(x, top, z, (Math.floor(x / 3) + Math.floor(z / 3)) % 5 === 0 ? M.STONE : M.COBBLE);
    }
    // fountain
    const fx = v(71), fz = v(110), fy = gy(71, 110);
    b.cylinder(fx, fz, fy, fy + 2, 9, M.STONE, 1.2);
    b.cylinder(fx, fz, fy, fy, 8, M.STONE);
    b.cylinder(fx, fz, fy + 1, fy + 1, 7.8, M.POOL);
    b.cylinder(fx, fz, fy + 1, fy + 8, 1.5, M.STONE);
    b.cylinder(fx, fz, fy + 9, fy + 9, 3.5, M.STONE);
    b.cylinder(fx, fz, fy + 10, fy + 12, 1, M.COPPER);
    mark(62, 104, 80, 116, 2);
    void pyv;
    // church: nave along x, tower at the east end
    {
      const x0 = v(50), x1 = v(66) - 1, z0 = v(95), z1 = v(102) - 1;
      const base = maxGy(50, 95, 70, 102);
      const f = b.frame(x0, base, z0, 0);
      prepareSite(f, -1, -1, x1 - x0 + 18, z1 - z0 + 1, 90, M.STONE_DARK);
      const W = x1 - x0 + 1, D = z1 - z0 + 1, H = 26;
      f.box(0, 0, 0, W - 1, H, 0, M.STONE); f.box(0, 0, D - 1, W - 1, H, D - 1, M.STONE);
      f.box(0, 0, 0, 0, H, D - 1, M.STONE); f.box(W - 1, 0, 0, W - 1, H, D - 1, M.STONE);
      f.box(1, 0, 1, W - 2, 0, D - 2, M.STONE_DARK);
      // buttresses and tall windows
      for (let u = 4; u < W - 4; u += 10) {
        f.box(u, 0, -2, u + 1, 18, -1, M.STONE_DARK); f.box(u, 0, D, u + 1, 18, D + 1, M.STONE_DARK);
        f.box(u + 4, 8, 0, u + 6, 20, 0, M.GLASS); f.box(u + 4, 8, D - 1, u + 6, 20, D - 1, M.GLASS);
        f.set(u + 5, 21, 0, M.GLASS); f.set(u + 5, 21, D - 1, M.GLASS);
      }
      // rose window at the west gable
      for (let a = -3; a <= 3; a++) for (let c = -3; c <= 3; c++) if (a * a + c * c <= 10) f.set(0, 30 + c, Math.floor(D / 2) + a, (a * a + c * c) % 3 === 0 ? M.STONE_DARK : M.GLASS);
      // slate roof along u
      for (let k = 0; k <= D / 2 + 1; k++) {
        const vf = k - 1, vb = D - k;
        if (vf > vb) break;
        for (let u = -1; u <= W; u++) { f.set(u, H + 1 + k, vf, M.SLATE); f.set(u, H + 1 + k, Math.min(vb, vf + 1), M.SLATE); f.set(u, H + 1 + k, vb, M.SLATE); f.set(u, H + 1 + k, Math.max(vf, vb - 1), M.SLATE); }
        for (let vv = vf + 2; vv <= vb - 2; vv++) { f.set(0, H + 1 + k, vv, M.STONE); f.set(W - 1, H + 1 + k, vv, M.STONE); }
      }
      // tower at the east end, door facing the plaza
      const tu = W, tv0 = 6, tv1 = D - 7;
      const TH = 64;
      f.box(tu, 0, tv0, tu + 15, TH, tv1, M.STONE);
      f.box(tu + 1, 1, tv0 + 1, tu + 14, TH - 1, tv1 - 1, 0);
      for (const y of [20, 40]) f.box(tu + 1, y, tv0 + 1, tu + 14, y, tv1 - 1, M.WOOD);
      f.box(tu + 6, 1, tv1, tu + 9, 10, tv1, M.WOOD_DARK);
      for (const y of [TH - 12]) { f.box(tu + 6, y, tv0, tu + 9, y + 7, tv0, 0); f.box(tu + 6, y, tv1, tu + 9, y + 7, tv1, 0); f.box(tu + 15, y, tv0 + 5, tu + 15, y + 7, tv1 - 5, 0); }
      f.box(tu + 1, TH - 11, tv0 + 1, tu + 14, TH - 11, tv1 - 1, M.WOOD); // belfry floor
      f.box(tu + 6, TH - 10, tv0 + 6, tu + 9, TH - 7, tv1 - 6, M.BRASS); // bell
      f.box(tu + 4, TH - 28, tv1, tu + 11, TH - 24, tv1, M.PAINT_W); // clock
      f.set(tu + 7, TH - 26, tv1 + 1, M.BLACK); f.set(tu + 7, TH - 25, tv1 + 1, M.BLACK); f.set(tu + 8, TH - 26, tv1 + 1, M.BLACK);
      for (let k = 0; k < 10; k++) f.box(tu + Math.floor(k * 0.8), TH + 1 + k * 2, tv0 + Math.floor(k * 0.8), tu + 15 - Math.floor(k * 0.8), TH + 2 + k * 2, tv1 - Math.floor(k * 0.8), M.COPPER);
      f.box(tu + 7, TH + 21, Math.floor((tv0 + tv1) / 2), tu + 8, TH + 27, Math.floor((tv0 + tv1) / 2), M.BRASS);
      mark(49, 94, 71, 103);
      info.landmarks.push({ name: 'Kirkvell Church', x: 60, z: 98 });
    }
    // houses around the plaza and lanes
    const stoneWalls = [M.STONE, M.STONE, M.PLASTER_OCHRE, M.PLASTER_W, M.PLASTER_YELLOW, M.STONE_RED];
    const put = (fx: number, fz: number, rot: number, w: number, d: number, seed: number, floors = 2) => {
      const f = b.frame(v(fx), 0, v(fz), rot);
      // footprint corners for base height
      const c1 = f.map(0, 0), c2 = f.map(w - 1, d - 1);
      const xa = Math.min(c1[0], c2[0]) * VS, xb = Math.max(c1[0], c2[0]) * VS, za = Math.min(c1[1], c2[1]) * VS, zb = Math.max(c1[1], c2[1]) * VS;
      f.oy = maxGy(xa, za, xb, zb);
      for (let zz = Math.floor(za - 0.5); zz <= Math.ceil(zb + 0.5); zz++) for (let xx = Math.floor(xa - 0.5); xx <= Math.ceil(xb + 0.5); xx++) {
        if (occ[xx + zz * ow] === 1 || occ[xx + zz * ow] === 3) return;
      }
      const rr = mulberry32(seed);
      townhouse(f, { w, d, floors, wall: pick(rr, stoneWalls), trim: M.PLASTER_W, roof: rr() < 0.75 ? M.TILE : M.SLATE, shutter: pick(rr, SHUTTER_COLORS), seed, chimney: rr() < 0.6, ridgeAlongU: rr() < 0.5, balcony: rr() < 0.25 });
      mark(xa - 0.5, za - 0.5, xb + 0.5, zb + 0.5);
    };
    put(61.5, 104, 1, 22, 24, 501); put(61.5, 110, 1, 22, 24, 502);
    put(62, 117.5, 0, 24, 24, 503); put(69, 117.5, 0, 24, 22, 504);
    put(82.5, 117.5, 0, 22, 24, 505, 1);
    put(80.5, 115.5, 3, 24, 22, 506);
    put(80.5, 109, 3, 20, 22, 507, 1);
    // lane cottages west and south
    let s = 600;
    for (const [x, z, rot] of [[46, 106, 1], [46, 112, 1], [46, 118, 1], [52, 124, 0], [58, 124, 0], [64, 124, 0], [70, 124.5, 0], [84, 124, 0], [88, 112, 3], [44, 92, 1], [74, 89, 2], [80, 89, 2], [56, 88, 2]] as [number, number, number][]) {
      if (z > 0) put(x, z, rot, 20 + (s % 3) * 2, 20 + (s % 2) * 4, s, 1 + (s % 2));
      s++;
    }
    for (let x = 66; x < 80; x += 6) lampPost(b, v(x), gy(x, 115.6), v(115.6), 0, -1);
    info.landmarks.push({ name: 'Kirkvell', x: 70, z: 108 });
  }

  // ---------------------------------------------------------------- Gull Point
  {
    // battery bunker (protected for hole 4)
    b.tag = TAG.protect(4);
    const [bx, bz] = SITES.bunker;
    const base = maxGy(bx - 5, bz - 4, bx + 5, bz + 4) - 4;
    const f = b.frame(v(bx - 5), base, v(bz - 4), 0);
    prepareSite(f, 0, 0, 39, 31, 24, M.CONCRETE_DARK);
    f.box(0, 0, 0, 39, 15, 31, M.CONCRETE);
    f.box(2, 1, 2, 37, 13, 29, 0);
    f.box(6, 8, 0, 33, 10, 0, M.WINDOW_DARK);
    f.box(16, 1, 31, 22, 9, 31, M.RUST);
    f.box(-2, 16, -2, 41, 17, 33, M.CONCRETE_DARK);
    // turf on the roof
    for (let u = 0; u < 40; u++) for (let vv = 0; vv < 32; vv++) if (hash2(u, vv, 4) < 0.7) f.set(u, 18, vv, M.GRASS);
    b.tag = 0;
    // gun emplacement
    const gx = v(58), gz = v(32), g0 = gy(58, 32);
    b.cylinder(gx, gz, g0 - 2, g0 + 2, 14, M.CONCRETE, 2);
    b.cylinder(gx, gz, g0 - 2, g0, 12, M.CONCRETE);
    b.cylinder(gx, gz, g0 + 1, g0 + 3, 4, M.RUST);
    b.line(gx, g0 + 3, gz, gx - 6, g0 + 6, gz - 22, M.RUST, 2);
    mark(bx - 6, bz - 5, bx + 6, bz + 5); mark(54, 28, 62, 36);
    // cliff fence
    for (let x = 30; x < 70; x += 0.25) {
      const z = 22 + 0.5;
      let zz = z;
      while (zz < 40 && coastDistance(x, zz) < 4) zz += 0.5;
      const y = gy(x, zz);
      if (y * VS > 18 && Math.abs(x - SITES.radar[0]) > 5) {
        const X = v(x), Z = v(zz);
        b.set(X, y, Z, M.WOOD_PALE);
        if (X % 8 === 0) b.box(X, y, Z, X, y + 3, Z, M.WOOD_DARK); else b.set(X, y + 2, Z, M.WOOD_PALE);
      }
    }
    bench(b.frame(v(64), gy(64, 26), v(26), 0), 0, 0);
    info.landmarks.push({ name: 'Gull Point', x: 48, z: 40 });
  }

  // ------------------------------------------------------------- Hollin Meadows
  {
    // farmhouse (protected for hole 5) and barn
    b.tag = TAG.protect(5);
    const [fx, fz] = SITES.farm;
    const f = b.frame(v(fx - 4), maxGy(fx - 4, fz - 3, fx + 3, fz + 3), v(fz - 3), 0);
    townhouse(f, { w: 30, d: 24, floors: 2, wall: M.STONE, trim: M.PLASTER_W, roof: M.TILE, shutter: M.SHEET_GREEN, seed: 701, chimney: true, ridgeAlongU: true });
    b.tag = 0;
    mark(fx - 5, fz - 4, fx + 4, fz + 4);
    const g = b.frame(v(fx + 6), maxGy(fx + 6, fz - 2, fx + 16, fz + 6), v(fz - 2), 0);
    warehouse(g, 40, 32, 18, 33, M.PAINT_R, M.SHEET);
    mark(fx + 5, fz - 3, fx + 17, fz + 7);
    // fields with stone walls
    const fields: [number, number, number, number, number][] = [[98, 74, 112, 90, M.WHEAT], [138, 86, 160, 100, M.LAVENDER], [112, 98, 132, 112, M.WHEAT], [100, 112, 112, 124, M.GRASS2]];
    for (const [x0, z0, x1, z1, m] of fields) {
      for (let z = v(z0); z <= v(z1); z++) for (let x = v(x0); x <= v(x1); x++) {
        if (t.road[x + z * t.nx]) continue;
        const top = t.topY(x, z);
        const edge = x === v(x0) || x === v(x1) || z === v(z0) || z === v(z1);
        if (edge) { b.set(x, top + 1, z, M.STONE_DARK); if ((x + z) % 3) b.set(x, top + 2, z, M.STONE_DARK); continue; }
        const row = m === M.LAVENDER ? (z % 6 < 3) : (z % 4 < 3);
        b.set(x, top, z, row ? m : M.DIRT);
        if (row && m === M.LAVENDER && hash2(x, z, 8) < 0.5) b.set(x, top + 1, z, M.LAVENDER);
      }
      mark(x0, z0, x1, z1, 4);
    }
    // hay bales
    for (const [x, z] of [[104, 80], [106, 84], [118, 104], [124, 108]] as V2[]) {
      const y = t.topY(v(x), v(z));
      for (let k = 0; k < 6; k++) b.box(v(x), y + 1 + Math.floor(k / 3), v(z) + (k % 3) * 2, v(x) + 4, y + 1 + Math.floor(k / 3), v(z) + (k % 3) * 2 + 1, M.THATCH);
    }
    // orchard
    let s = 800;
    for (let x = 142; x < 160; x += 5) for (let z = 104; z < 122; z += 5) {
      if (occ[Math.floor(x) + Math.floor(z) * ow]) continue;
      deciduousTree(b, v(x), gy(x, z), v(z), s++, 0.7);
      mark(x - 1, z - 1, x + 1, z + 1, 5);
    }
    info.landmarks.push({ name: 'Hollin Meadows', x: 126, z: 90 });
  }

  // ------------------------------------------------------------------ The Works
  {
    // works office (protected for hole 6)
    b.tag = TAG.protect(6);
    const [ox, oz] = SITES.worksOffice;
    const f = b.frame(v(ox - 5), maxGy(ox - 5, oz - 3, ox + 4, oz + 4), v(oz - 3), 0);
    townhouse(f, { w: 36, d: 26, floors: 2, wall: M.BRICK, trim: M.CONCRETE, roof: M.SLATE, shutter: 0, seed: 901, ridgeAlongU: true, windowsSides: true });
    b.tag = 0;
    mark(ox - 6, oz - 4, ox + 5, oz + 5);
    // kiln house
    {
      const g = b.frame(v(163), maxGy(163, 47, 177, 60), v(47), 0);
      warehouse(g, 56, 52, 30, 44, M.BRICK, M.SHEET);
      mark(162.5, 46.5, 177.5, 60.5);
    }
    // silos
    {
      const [sx, sz] = SITES.silos;
      for (let i = 0; i < 3; i++) {
        const cx = v(sx - 6 + i * 6), cz = v(sz + 2), base = gy(sx - 6 + i * 6, sz + 2);
        b.cylinder(cx, cz, base - 3, base + 56, 10, M.CONCRETE, 1.6);
        for (let k = 0; k < 4; k++) b.cylinder(cx, cz, base + 57 + k, base + 57 + k, 10 - k * 2.5, M.CONCRETE_DARK);
        b.cylinder(cx, cz, base + 20, base + 21, 10.2, M.RUST, 1.2);
      }
      const base = gy(sx, sz) + 52;
      b.box(v(sx - 6), base, v(sz + 2) - 1, v(sx + 6), base + 3, v(sz + 2) + 1, M.SHEET);
      mark(sx - 9, sz - 1, sx + 9, sz + 5);
    }
    // crusher house (protected for hole 7)
    b.tag = TAG.protect(7);
    {
      const x0 = v(168), x1 = v(176) - 1, z0 = v(36), z1 = v(44) - 1;
      const base = maxGy(168, 36, 173, 44);
      const f = b.frame(x0, base, z0, 0);
      prepareSite(f, 0, 0, x1 - x0, z1 - z0, 40, M.CONCRETE_DARK);
      const W = x1 - x0 + 1, D = z1 - z0 + 1;
      const H = v(21) - base;
      f.box(0, 0, 0, W - 1, 2, D - 1, M.CONCRETE_DARK);
      for (let y = 3; y <= H; y++) { const m = y % 6 < 3 ? M.SHEET : M.SHEET_GREEN; f.box(0, y, 0, W - 1, y, 0, m); f.box(0, y, D - 1, W - 1, y, D - 1, m); f.box(0, y, 0, 0, y, D - 1, m); f.box(W - 1, y, 0, W - 1, y, D - 1, m); }
      f.box(0, H + 1, -1, W - 1, H + 1, D, M.SHEET);
      for (const [u, vv] of [[0, 0], [W - 2, 0], [0, D - 2], [W - 2, D - 2]]) f.box(u, 0, vv, u + 1, H, vv + 1, M.STEEL);
      f.box(10, 3, 0, 20, 14, 0, M.RUST);
      f.box(W - 1, v(16) - base, 12, W - 1, v(20) - base, 20, 0); // conveyor port
    }
    b.tag = 0;
    mark(167, 35, 177, 45);
    // gravel heaps and the truck
    for (const [x, z, r] of [[184, 62, 3.5], [189, 66, 2.5], [150, 36, 3]] as [number, number, number][]) {
      const y = gy(x, z);
      for (let k = 0; k < 10; k++) b.cylinder(v(x), v(z), y + k, y + k, (r - k * r / 10) * INV_VS, M.GRAVEL);
    }
    info.spawns.truck.push([180, 0, 68]);
    info.landmarks.push({ name: 'The Works', x: 166, z: 52 });
    info.landmarks.push({ name: 'Quarry', x: 192, z: 44 });
  }

  // --------------------------------------------------------------- Coral Strand
  {
    // pool
    const [px, pz] = SITES.pool;
    const y0 = gy(px, pz) - 1;
    for (let z = v(pz - 3.5); z <= v(pz + 3.5); z++) for (let x = v(px - 6); x <= v(px + 6); x++) {
      const edge = x <= v(px - 6) + 1 || x >= v(px + 6) - 1 || z <= v(pz - 3.5) + 1 || z >= v(pz + 3.5) - 1;
      b.set(x, y0, z, M.TILE_FLOOR);
      if (!edge) { b.set(x, y0, z, M.POOL); b.set(x, y0 - 1, z, M.POOL); b.set(x, y0 - 2, z, M.POOL); b.set(x, y0 - 3, z, M.TILE_FLOOR); }
    }
    for (let z = v(pz - 5); z <= v(pz + 5); z++) for (let x = v(px - 8); x <= v(px + 8); x++) {
      if (b.get(x, y0, z) !== M.POOL && b.get(x, y0, z) !== M.TILE_FLOOR && !t.road[x + z * t.nx]) b.set(x, y0, z, M.TILE_FLOOR);
    }
    mark(px - 8, pz - 5, px + 8, pz + 5, 2);
    // loungers and umbrellas
    for (let i = 0; i < 5; i++) {
      const x = px - 6 + i * 3, z = pz + 4.5;
      const y = y0 + 1;
      b.box(v(x), y, v(z), v(x) + 2, y, v(z) + 6, M.PAINT_W);
      b.box(v(x), y + 1, v(z) + 5, v(x) + 2, y + 2, v(z) + 6, M.PAINT_W);
    }
    // beach bar (protected for hole 8)
    b.tag = TAG.protect(8);
    {
      const [bx, bz] = SITES.beachBar;
      const x0 = v(bx - 3), z0 = v(bz - 2.5);
      const base = maxGy(bx - 3, bz - 2.5, bx + 3, bz + 2.5);
      const f = b.frame(x0, base, z0, 0);
      prepareSite(f, -2, -2, 25, 21, 24, M.WOOD_DARK);
      f.box(0, 0, 0, 23, 0, 19, M.WOOD_PALE);
      for (const [u, vv] of [[0, 0], [22, 0], [0, 18], [22, 18]]) f.box(u, 1, vv, u + 1, 11, vv + 1, M.WOOD_DARK);
      f.box(2, 1, 2, 21, 4, 3, M.WOOD); f.box(2, 5, 2, 21, 5, 3, M.WOOD_PALE);
      f.box(2, 1, 16, 21, 8, 17, M.WOOD);
      for (const u of [4, 9, 14, 19]) { f.set(u, 1, -1, M.STEEL); f.set(u, 2, -1, M.WOOD_DARK); }
      f.box(0, 11, 0, 23, 11, 1, M.WOOD_DARK); f.box(0, 11, 18, 23, 11, 19, M.WOOD_DARK);
      f.box(0, 11, 0, 1, 11, 19, M.WOOD_DARK); f.box(22, 11, 0, 23, 11, 19, M.WOOD_DARK);
      f.box(11, 11, 0, 12, 11, 19, M.WOOD_DARK); f.box(11, 1, 9, 12, 10, 10, M.WOOD_DARK);
      for (let k = 0; k < 7; k++) f.box(-2 + k, 12 + k, -2 + k, 25 - k, 12 + k, 21 - k, M.THATCH);
      f.box(6, 9, -1, 17, 11, -1, M.AWNING_B);
      for (let u = 7; u <= 16; u += 3) f.set(u, 10, -2, M.LAMP);
    }
    b.tag = 0;
    mark(209, 124, 219, 132);
    // boardwalk
    for (let z = v(92); z <= v(146); z++) for (let x = v(209.5); x <= v(211.5); x++) {
      const top = t.topY(x, z);
      if (top * VS < SEA - 0.2) continue;
      b.set(x, top + 1, z, z % 3 === 0 ? M.WOOD : M.WOOD_PALE);
    }
    // umbrellas on the sand
    for (let i = 0; i < 7; i++) {
      const x = 216 + (i % 2) * 4, z = 96 + i * 6;
      const y = gy(x, z);
      if (y * VS < SEA + 0.2) continue;
      b.box(v(x), y, v(z), v(x), y + 9, v(z), M.PAINT_W);
      const m = i % 2 ? M.AWNING_R : M.AWNING_B;
      for (let k = 0; k < 3; k++) b.cylinder(v(x) + 0.5, v(z) + 0.5, y + 10 + k, y + 10 + k, 6 - k * 2, k === 0 ? m : (i % 2 ? M.PAINT_W : m));
    }
    // lifeguard tower
    {
      const x = v(221), z = v(112), y = gy(221, 112);
      for (const [dx, dz] of [[0, 0], [7, 0], [0, 7], [7, 7]]) b.box(x + dx, y - 2, z + dz, x + dx, y + 12, z + dz, M.WOOD_PALE);
      b.box(x - 1, y + 13, z - 1, x + 8, y + 13, z + 8, M.WOOD);
      b.box(x, y + 14, z, x + 7, y + 19, z, M.PAINT_R); b.box(x, y + 14, z + 7, x + 7, y + 19, z + 7, M.PAINT_R);
      b.box(x, y + 14, z, x, y + 19, z + 7, M.PAINT_W);
      b.box(x - 1, y + 20, z - 1, x + 8, y + 20, z + 8, M.PAINT_R);
    }
    info.spawns.buggy.push([192, 0, 122]);
    info.landmarks.push({ name: 'Coral Strand', x: 206, z: 118 });
  }

  // ------------------------------------------------------- sea stack landing
  {
    // jetty on the east side and stairs up the rock
    const jx = v(31), jz = v(198);
    for (let z = jz - 3; z <= jz + 3; z++) for (let x = jx; x <= jx + 14; x++) b.set(x, v(SEA + 0.6), z, M.WOOD);
    for (let x = jx; x <= jx + 14; x += 6) for (const z of [jz - 3, jz + 3]) b.footing(x, v(SEA + 0.5), z, M.WOOD_DARK);
    b.box(jx - 6, v(SEA + 0.6), jz - 3, jx, v(SEA + 0.6), jz + 3, M.WOOD); b.footing(jx - 6, v(SEA + 0.5), jz, M.WOOD_DARK);
    // stairs: spiral up the south flank
    const [cx, cz] = [22, 198];
    const steps = 40;
    for (let i = 0; i < steps; i++) {
      const a = (i / steps) * Math.PI * 0.85; // from east toward south-west
      const r = 7.6;
      const x = cx + Math.cos(a) * r, z = cz + Math.sin(a) * r;
      const y = v(SEA + 0.6) + Math.round((i / (steps - 1)) * (v(17) - v(SEA + 0.6)));
      for (let dx = -2; dx <= 2; dx++) for (let dz = -2; dz <= 2; dz++) {
        const X = v(x) + dx, Z = v(z) + dz;
        b.footing(X, y, Z, M.STONE_DARK);
        for (let k = 1; k < 10; k++) if (b.get(X, y + k, Z) !== 0 && b.get(X, y + k, Z) !== M.STONE_DARK) b.set(X, y + k, Z, 0);
      }
    }
    info.landmarks.push({ name: 'The Stack', x: 22, z: 198 });
  }

  // ------------------------------------------------------------- vegetation
  {
    const r = mulberry32(99);
    const tries = 5200;
    for (let i = 0; i < tries; i++) {
      const x = 14 + r() * (ow - 28), z = 12 + r() * (od - 24);
      const xi = Math.floor(x), zi = Math.floor(z);
      let blocked = false;
      for (let dz = -3; dz <= 3 && !blocked; dz++) for (let dx = -3; dx <= 3; dx++) {
        const ox = xi + dx, oz = zi + dz;
        if (ox < 0 || oz < 0 || ox >= ow || oz >= od) continue;
        const o = occ[ox + oz * ow];
        if (o && (o !== 5 || (Math.abs(dx) <= 1 && Math.abs(dz) <= 1))) { blocked = true; break; }
      }
      if (blocked) continue;
      const h = t.heightAt(x, z);
      if (h < SEA + 0.6) continue;
      const surf = t.surface[v(x) + v(z) * t.nx];
      const grassy = surf === M.GRASS || surf === M.GRASS2 || surf === M.GRASS_DRY || surf === M.DIRT;
      const sandy = surf === M.SAND;
      const dist = coastDistance(x, z);
      const strand = x > 186 && z > 80 && z < 152;
      const pineZone = (x < 76 && z < 80) || (z < 40 && x < 160) || (x > 140 && z < 36);
      // trunks start in the top soil voxel so every plant is anchored
      const vx = v(x), vz = v(z), y = t.topY(vx, vz);
      const density = fbm2(x * 0.03, z * 0.03, 2, 61);
      if (strand && (sandy || dist < 16) && dist > 2 && r() < 0.16) { palmTree(b, vx, y, vz, i); mark(x - 3, z - 3, x + 3, z + 3, 6); continue; }
      if (strand && r() < 0.7) continue;
      if (!grassy) continue;
      if (pineZone && density > -0.1 && r() < 0.5) { pineTree(b, vx, y, vz, i, 0.8 + r() * 0.4); mark(x - 2, z - 2, x + 2, z + 2, 5); continue; }
      if (density > 0.12 && r() < 0.28) { deciduousTree(b, vx, y, vz, i, 0.8 + r() * 0.5); mark(x - 2, z - 2, x + 2, z + 2, 5); continue; }
      if (r() < 0.06) { bush(b, vx, y, vz, i, r() < 0.3 ? M.LEAVES : M.HEDGE); mark(x - 1, z - 1, x + 1, z + 1, 5); }
    }
  }
  return info;
}

export { Frame, QUARRY, polylineDistance };
