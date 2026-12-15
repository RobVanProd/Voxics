// Building, vegetation and prop generators. Units are voxels (0.25 m).

import { M } from '../../engine/materials';
import { mulberry32 } from '../../engine/noise';
import { Builder, Frame } from './build';

export type Rng = () => number;
export const pick = <T>(r: Rng, a: readonly T[]): T => a[Math.floor(r() * a.length) % a.length];

export const WALL_COLORS = [M.PLASTER_W, M.PLASTER_PINK, M.PLASTER_YELLOW, M.PLASTER_BLUE, M.PLASTER_MINT, M.PLASTER_OCHRE];
export const SHUTTER_COLORS = [M.SHEET_GREEN, M.HULL_B, M.PAINT_R, M.WOOD_DARK, M.PAINT_W];

export interface HouseOpts {
  w: number; d: number; floors: number;
  wall: number; trim: number; roof: number; shutter: number;
  ridgeAlongU?: boolean;
  ground?: 'house' | 'shop' | 'cafe' | 'open';
  balcony?: boolean;
  chimney?: boolean;
  seed?: number;
  floorH?: number;
  plinth?: number;
  awning?: number;
  windowsSides?: boolean;
  doorOpen?: boolean;
}

/** clear the volume above a footprint and add footings below it */
export function prepareSite(f: Frame, u0: number, v0: number, u1: number, v1: number, height: number, footing: number): void {
  for (let v = v0; v <= v1; v++) for (let u = u0; u <= u1; u++) {
    for (let y = 0; y <= height; y++) f.set(u, y, v, 0);
    f.footing(u, -1, v, footing);
  }
}

function windowAt(f: Frame, u: number, y: number, v: number, w: number, h: number, outward: number, o: HouseOpts, side: 'u' | 'v'): void {
  // side 'v': facade lies in a plane of constant v, runs along u
  const put = (a: number, yy: number, off: number, m: number) => {
    if (side === 'v') f.set(a, yy, v + off * outward, m); else f.set(u + off * outward, yy, a, m);
  };
  const a0 = side === 'v' ? u : v;
  for (let k = 0; k < w; k++) {
    for (let yy = y; yy < y + h; yy++) put(a0 + k, yy, 0, M.GLASS);
    put(a0 + k, y - 1, 1, o.trim); // sill
    put(a0 + k, y + h, 0, o.trim); // lintel
  }
  if (o.shutter !== 0) {
    for (let yy = y; yy < y + h; yy++) { put(a0 - 1, yy, 1, o.shutter); put(a0 + w, yy, 1, o.shutter); }
  }
}

export function townhouse(f: Frame, o: HouseOpts): { top: number; height: number } {
  const r = mulberry32(o.seed ?? 1);
  const W = o.w, D = o.d, FH = o.floorH ?? 12;
  const plinth = o.plinth ?? 1;
  const top = plinth + o.floors * FH; // y of the top slab
  const ridgeAlongU = o.ridgeAlongU ?? W >= D;
  const span = ridgeAlongU ? D : W;
  const roofLayers = Math.ceil((span + 2) / 2) + 1;
  prepareSite(f, -1, -1, W, D, top + roofLayers + 6, M.STONE_DARK);
  // plinth
  f.box(0, 0, 0, W - 1, plinth - 1, D - 1, M.STONE_DARK);
  // walls
  f.box(0, plinth, 0, W - 1, top, 0, o.wall);
  f.box(0, plinth, D - 1, W - 1, top, D - 1, o.wall);
  f.box(0, plinth, 0, 0, top, D - 1, o.wall);
  f.box(W - 1, plinth, 0, W - 1, top, D - 1, o.wall);
  // corner quoins
  for (const [u, v] of [[0, 0], [W - 1, 0], [0, D - 1], [W - 1, D - 1]]) {
    for (let y = plinth; y <= top; y++) if ((y >> 1) % 2 === 0) f.set(u, y, v, o.trim);
  }
  // floors
  for (let k = 1; k <= o.floors; k++) f.box(1, plinth + k * FH, 1, W - 2, plinth + k * FH, D - 2, k === o.floors ? M.WOOD_DARK : M.WOOD);
  // string courses and cornice on the front
  for (let k = 1; k < o.floors; k++) f.box(0, plinth + k * FH, -1, W - 1, plinth + k * FH, -1, o.trim);
  f.box(-1, top, -1, W, top, -1, o.trim);
  f.box(-1, top, D, W, top, D, o.trim);
  // windows
  const nWin = Math.max(1, Math.floor((W - 3) / 7));
  const gap = (W - nWin * 3) / (nWin + 1);
  const ground = o.ground ?? 'house';
  for (let k = 0; k < o.floors; k++) {
    const yb = plinth + k * FH;
    for (let i = 0; i < nWin; i++) {
      const u = Math.round(gap * (i + 1) + i * 3);
      if (k === 0) {
        if (ground === 'house' && i !== Math.floor(nWin / 2)) windowAt(f, u, yb + 3, 0, 3, 5, -1, o, 'v');
      } else windowAt(f, u, yb + 3, 0, 3, 6, -1, o, 'v');
      // back facade
      windowAt(f, u, yb + 3, D - 1, 3, 5, 1, { ...o, shutter: 0 }, 'v');
    }
    if (o.windowsSides !== false && D >= 16) {
      const vc = Math.floor(D / 2) - 1;
      windowAt(f, 0, yb + 3, vc, 3, 5, -1, { ...o, shutter: 0 }, 'u');
      windowAt(f, W - 1, yb + 3, vc, 3, 5, 1, { ...o, shutter: 0 }, 'u');
    }
  }
  // ground floor front
  const du = Math.round(gap * (Math.floor(nWin / 2) + 1) + Math.floor(nWin / 2) * 3);
  if (ground === 'house') {
    f.box(du, plinth, 0, du + 2, plinth + 7, 0, o.doorOpen ? 0 : M.WOOD_DARK);
    f.box(du - 1, plinth + 8, -1, du + 3, plinth + 8, -1, o.trim);
    f.set(du - 1, plinth, -1, M.STONE); f.set(du + 3, plinth, -1, M.STONE);
  } else {
    // shop front: big window, open door, awning
    const sw = Math.max(4, W - 9);
    for (let u = 2; u < 2 + sw; u++) for (let y = plinth + 2; y <= plinth + 7; y++) f.set(u, y, 0, M.GLASS);
    f.box(2, plinth + 1, -1, 1 + sw, plinth + 1, -1, o.trim);
    f.box(W - 5, plinth, 0, W - 3, plinth + 7, 0, 0);
    const aw = o.awning ?? pick(r, [M.AWNING_R, M.AWNING_B, M.SHEET_GREEN]);
    for (let k = 0; k < 4; k++) {
      // each step down overlaps the row above, so the canvas is one member
      for (let u = 1; u < W - 1; u++) {
        const m = (u >> 1) % 2 === 0 ? aw : M.PAINT_W;
        f.set(u, plinth + 10 - Math.floor(k / 2), -1 - k, m);
        if (k === 2) f.set(u, plinth + 10, -1 - k, m);
      }
    }
    if (ground === 'cafe') {
      // tables
      for (let i = 0; i < 2; i++) {
        const u = 4 + i * 8;
        if (u + 2 >= W) break;
        f.footing(u + 1, 0, -6, M.STEEL); f.set(u + 1, 1, -6, M.STEEL); f.box(u, 2, -7, u + 2, 2, -5, M.PAINT_W);
      }
    }
  }
  // balcony on the first floor
  if (o.balcony && o.floors >= 2) {
    const yb = plinth + FH;
    const u0 = Math.max(1, du - 2), u1 = Math.min(W - 2, du + 4);
    f.box(u0, yb, -3, u1, yb, -1, M.STONE);
    for (let u = u0; u <= u1; u++) { f.set(u, yb + 3, -3, M.STEEL); if ((u - u0) % 2 === 0) f.box(u, yb + 1, -3, u, yb + 2, -3, M.STEEL); }
    f.box(u0, yb + 3, -2, u0, yb + 3, -1, M.STEEL); f.box(u1, yb + 3, -2, u1, yb + 3, -1, M.STEEL);
    f.box(du, yb + 1, 0, du + 2, yb + 8, 0, M.GLASS);
  }
  // roof: two-thick stepped slopes with overhangs
  const rt = top + 1;
  if (ridgeAlongU) {
    for (let k = 0; k < roofLayers; k++) {
      const vf = k - 1, vb = D - k;
      if (vf > vb) break;
      for (let u = -1; u <= W; u++) {
        f.set(u, rt + k, vf, o.roof); f.set(u, rt + k, vf + 1 <= vb ? vf + 1 : vf, o.roof);
        f.set(u, rt + k, vb, o.roof); f.set(u, rt + k, vb - 1 >= vf ? vb - 1 : vb, o.roof);
      }
      // gable walls
      for (let v = vf + 2; v <= vb - 2; v++) { f.set(0, rt + k, v, o.wall); f.set(W - 1, rt + k, v, o.wall); }
    }
  } else {
    for (let k = 0; k < roofLayers; k++) {
      const ul = k - 1, ur = W - k;
      if (ul > ur) break;
      for (let v = -1; v <= D; v++) {
        f.set(ul, rt + k, v, o.roof); f.set(ul + 1 <= ur ? ul + 1 : ul, rt + k, v, o.roof);
        f.set(ur, rt + k, v, o.roof); f.set(ur - 1 >= ul ? ur - 1 : ur, rt + k, v, o.roof);
      }
      for (let u = ul + 2; u <= ur - 2; u++) { f.set(u, rt + k, 0, o.wall); f.set(u, rt + k, D - 1, o.wall); }
      // round attic window on the street gable
      if (k === 3) for (let u = Math.floor(W / 2) - 1; u <= Math.floor(W / 2); u++) f.set(u, rt + k, 0, M.GLASS);
    }
  }
  if (o.chimney) {
    const cu = ridgeAlongU ? Math.floor(W * 0.7) : Math.floor(W / 2) + 2;
    const cv = Math.floor(D / 2) + (ridgeAlongU ? 1 : 3);
    f.box(cu, top + 1, cv, cu + 1, rt + roofLayers + 2, cv + 1, M.BRICK);
    f.box(cu - 1 + 1, rt + roofLayers + 3, cv, cu + 1, rt + roofLayers + 3, cv + 1, M.BRICK_DARK);
    const [xa, za] = f.map(cu, cv), [xb, zb] = f.map(cu + 1, cv + 1);
    f.b.chimneys.push(xa, f.oy + rt + roofLayers + 3, za, xb, zb);
  }
  return { top, height: rt + roofLayers };
}

export function warehouse(f: Frame, W: number, D: number, H: number, seed: number, wall = M.BRICK, roof = M.SHEET): void {
  const r = mulberry32(seed);
  prepareSite(f, -1, -1, W, D, H + Math.ceil(W / 4) + 4, M.CONCRETE_DARK);
  f.box(0, 0, 0, W - 1, 0, D - 1, M.CONCRETE_DARK);
  f.box(0, 1, 0, W - 1, H, 0, wall); f.box(0, 1, D - 1, W - 1, H, D - 1, wall);
  f.box(0, 1, 0, 0, H, D - 1, wall); f.box(W - 1, 1, 0, W - 1, H, D - 1, wall);
  // pilasters
  for (let u = 0; u < W; u += 8) { f.box(u, 1, -1, u, H, -1, M.BRICK_DARK); f.box(u, 1, D, u, H, D, M.BRICK_DARK); }
  // big door
  const dw = Math.min(14, W - 8), du = Math.floor((W - dw) / 2);
  f.box(du, 1, 0, du + dw - 1, Math.min(H - 3, 14), 0, r() < 0.5 ? M.SHEET_GREEN : M.WOOD_DARK);
  // clerestory windows
  for (let v = 4; v < D - 4; v += 6) { f.box(0, H - 5, v, 0, H - 3, v + 2, M.WINDOW_DARK); f.box(W - 1, H - 5, v, W - 1, H - 3, v + 2, M.WINDOW_DARK); }
  // shallow gable roof along v, on a ridge beam carried by posts
  const layers = Math.ceil(W / 4) + 1;
  const ru = Math.floor((W - 1) / 2);
  for (let v = 0; v < D; v += 10) f.box(ru, 1, Math.min(v, D - 2), ru + 1, H + layers, Math.min(v, D - 2) + 1, M.STEEL);
  f.box(ru, H + layers - 1, 0, ru + 1, H + layers - 1, D - 1, M.STEEL);
  for (let k = 0; k < layers; k++) {
    const ul = -1 + k * 2, ur = W - k * 2;
    if (ul > ur) break;
    for (let v = -1; v <= D; v++) for (let u = ul; u <= ur; u++) {
      if (u <= ul + 2 || u >= ur - 2 || k === layers - 1) f.set(u, H + 1 + k, v, roof);
    }
    for (let u = ul + 2; u <= ur - 2; u++) { f.set(u, H + 1 + k, 0, wall); f.set(u, H + 1 + k, D - 1, wall); }
  }
}

// ---------------------------------------------------------------- vegetation

export function deciduousTree(b: Builder, x: number, y: number, z: number, seed: number, scale = 1): void {
  const r = mulberry32(seed);
  const h = Math.round((14 + r() * 8) * scale);
  const tk = scale >= 1 ? 2 : 1; // big crowns need a 3x3 trunk to carry them
  b.box(x, y, z, x + tk, y + h, z + tk, M.WOOD_DARK);
  const cr = (6 + r() * 3) * scale;
  const cy = y + h + cr * 0.3;
  const leaves = r() < 0.3 ? M.LEAVES_DARK : M.LEAVES;
  for (let k = 0; k < 4; k++) {
    const ox = (r() - 0.5) * cr * 0.6, oz = (r() - 0.5) * cr * 0.6, oy = (r() - 0.3) * cr * 0.6;
    const rr = cr * (0.6 + r() * 0.35);
    const ri = Math.ceil(rr);
    for (let yy = -ri; yy <= ri; yy++) for (let zz = -ri; zz <= ri; zz++) for (let xx = -ri; xx <= ri; xx++) {
      const d = Math.hypot(xx, yy * 1.25, zz);
      if (d > rr || (d > rr - 1.5 && ((xx * 7 + yy * 13 + zz * 3 + seed) & 3) === 0)) continue;
      const px = Math.round(x + 1 + ox + xx), py = Math.round(cy + oy + yy), pz = Math.round(z + 1 + oz + zz);
      if (b.get(px, py, pz) === 0) b.set(px, py, pz, leaves);
    }
  }
  // branches connect canopy blobs to the trunk
  b.line(x + 1, y + h - 4, z + 1, x + 1, y + h + 2, z + 1, M.WOOD_DARK, 2);
}

export function pineTree(b: Builder, x: number, y: number, z: number, seed: number, scale = 1): void {
  const r = mulberry32(seed);
  const h = Math.round((22 + r() * 12) * scale);
  b.box(x, y, z, x + 1, y + h, z + 1, M.WOOD_DARK);
  const base = Math.round(h * 0.3);
  for (let yy = base; yy <= h + 3; yy++) {
    const t = (yy - base) / (h + 3 - base);
    const rr = (1 - t) * (6 + r() * 0.8) * scale + 1;
    const ring = (yy - base) % 4;
    const rad = rr * (ring === 0 ? 1 : ring === 1 ? 0.85 : 0.7);
    // rings centred on the 2x2 trunk axis (voxel corner x+1, z+1): no gaps
    const ri = Math.ceil(rad) + 1;
    for (let pz = z + 1 - ri; pz <= z + ri; pz++) for (let px = x + 1 - ri; px <= x + ri; px++) {
      if (Math.hypot(px + 0.5 - x - 1, pz + 0.5 - z - 1) > rad) continue;
      if (b.get(px, y + yy, pz) === 0) b.set(px, y + yy, pz, M.LEAVES_DARK);
    }
  }
}

export function palmTree(b: Builder, x: number, y: number, z: number, seed: number): void {
  const r = mulberry32(seed);
  const h = 24 + Math.floor(r() * 10);
  const lean = (r() - 0.5) * 0.35, leanZ = (r() - 0.5) * 0.35;
  let tx = x, tz = z;
  for (let yy = 0; yy <= h; yy++) {
    tx = x + Math.round(lean * yy * yy / h);
    tz = z + Math.round(leanZ * yy * yy / h);
    b.box(tx, y + yy, tz, tx + 1, y + yy, tz + 1, yy % 3 === 0 ? M.WOOD : M.WOOD_PALE);
    if (yy > 0) b.box(tx, y + yy - 1, tz, tx + 1, y + yy - 1, tz + 1, b.get(tx, y + yy - 1, tz) || M.WOOD_PALE);
  }
  const top = y + h;
  b.box(tx - 1, top, tz - 1, tx + 2, top + 1, tz + 2, M.PALM);
  const fronds = 7;
  for (let i = 0; i < fronds; i++) {
    const a = (i / fronds) * Math.PI * 2 + r();
    const len = 9 + r() * 4;
    for (let s = 0; s <= len; s++) {
      const fx = tx + 0.5 + Math.cos(a) * s, fz = tz + 0.5 + Math.sin(a) * s;
      const fy = top + 2 + s * 0.5 - (s * s) / 14;
      b.set(Math.round(fx), Math.round(fy), Math.round(fz), M.PALM);
      b.set(Math.round(fx), Math.round(fy) - 1, Math.round(fz), M.PALM);
    }
  }
  if (r() < 0.6) { b.set(tx, top - 1, tz - 1, M.WOOD_DARK); b.set(tx + 1, top - 1, tz + 2, M.WOOD_DARK); }
}

export function bush(b: Builder, x: number, y: number, z: number, seed: number, m = M.HEDGE): void {
  const r = mulberry32(seed);
  const rr = 2 + r() * 2;
  for (let yy = 0; yy <= rr; yy++) for (let zz = -3; zz <= 3; zz++) for (let xx = -3; xx <= 3; xx++) {
    if (Math.hypot(xx, yy * 1.4, zz) > rr) continue;
    if (b.get(x + xx, y + yy, z + zz) === 0) b.set(x + xx, y + yy, z + zz, r() < 0.08 ? (r() < 0.5 ? M.FLOWER_R : M.FLOWER_Y) : m);
  }
}

// ---------------------------------------------------------------- props

export function lampPost(b: Builder, x: number, y: number, z: number, dx: number, dz: number): void {
  b.box(x, y, z, x, y + 15, z, M.STEEL);
  b.set(x, y, z, M.STEEL);
  b.box(x + dx, y + 15, z + dz, x + dx * 2, y + 15, z + dz * 2, M.STEEL);
  b.set(x + dx * 2, y + 14, z + dz * 2, M.LAMP);
}

export function bench(f: Frame, u: number, v: number): void {
  f.set(u, 0, v, M.STEEL); f.set(u + 4, 0, v, M.STEEL);
  f.box(u, 1, v, u + 4, 1, v, M.WOOD);
  f.box(u, 2, v + 1, u + 4, 3, v + 1, M.WOOD);
  f.set(u, 1, v + 1, M.STEEL); f.set(u + 4, 1, v + 1, M.STEEL);
}

export function crates(b: Builder, x: number, y: number, z: number, seed: number): void {
  const r = mulberry32(seed);
  const n = 1 + Math.floor(r() * 4);
  for (let i = 0; i < n; i++) {
    const cx = x + Math.floor(r() * 5), cz = z + Math.floor(r() * 5);
    let cy = y;
    while (b.get(cx, cy, cz) !== 0 && cy < y + 8) cy++;
    const m = r() < 0.5 ? M.WOOD_PALE : M.WOOD;
    b.box(cx, cy, cz, cx + 2, cy + 2, cz + 2, m);
  }
}

export function barrel(b: Builder, x: number, y: number, z: number, m: number): void {
  b.box(x, y, z, x + 1, y + 3, z + 1, m);
}

export function fence(b: Builder, x0: number, z0: number, x1: number, z1: number, yAt: (x: number, z: number) => number, m = M.WOOD_PALE): void {
  const n = Math.max(Math.abs(x1 - x0), Math.abs(z1 - z0));
  for (let i = 0; i <= n; i++) {
    const x = Math.round(x0 + ((x1 - x0) * i) / n), z = Math.round(z0 + ((z1 - z0) * i) / n);
    const y = yAt(x, z);
    if (i % 4 === 0) b.box(x, y, z, x, y + 3, z, m);
    b.set(x, y + 2, z, m);
  }
}

/** a small moored boat: floats on the sea when released */
export function boat(f: Frame, len: number, hull: number, seed: number): void {
  const r = mulberry32(seed);
  const W = 7;
  for (let u = 0; u < len; u++) {
    const t = u / (len - 1);
    const taper = t > 0.75 ? Math.round((t - 0.75) * 4 * 3) : 0;
    for (let y = 0; y < 4; y++) {
      const inset = taper + (y === 0 ? 1 : 0);
      for (let v = inset; v < W - inset; v++) {
        const edge = v === inset || v === W - 1 - inset || u === 0 || (y === 0);
        if (y === 3 && !edge) continue;
        if (y > 0 && y < 3 && !edge) continue;
        f.set(u, y, v, y === 3 ? M.WOOD : hull);
      }
    }
  }
  // deck and cabin
  f.box(1, 1, 1, len - 3, 1, W - 2, M.WOOD_PALE);
  if (r() < 0.7) {
    const cu = Math.floor(len * 0.35);
    f.box(cu, 2, 1, cu + 5, 6, W - 2, M.PAINT_W);
    f.box(cu + 1, 4, 1, cu + 4, 5, 1, M.GLASS);
    f.box(cu - 1, 7, 0, cu + 6, 7, W - 1, hull);
  }
}
