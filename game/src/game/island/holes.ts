// The nine holes of the Keystone Isle course: target structures, protected
// neighbours and greens. Builders write tagged voxels so scoring can follow
// them through collapse.

import { M } from '../../engine/materials';
import { INV_VS, VS } from '../../engine/world';
import { Builder } from './build';
import { townhouse, warehouse, prepareSite, deciduousTree } from './structures';
import { SEA, SITES, SEA_STACK, V2 } from './plan';
import { Terrain } from './terrain';
import { hash2 } from '../../engine/noise';

export interface ProtectedSpec { tag: number; name: string }

export interface Green {
  /** xz rectangle in metres */
  x0: number; z0: number; x1: number; z1: number;
  /** count only material whose centre is below this height (metres) */
  yMax?: number;
  /** a water hazard played as a green: floating or sunk wreckage counts */
  water?: boolean;
  label: string;
}

export interface HoleSpec {
  n: number;
  name: string;
  district: string;
  par: number;
  intro: string;
  tip: string;
  targetTag: number;
  protect: ProtectedSpec[];
  green: Green;
  /** fraction of the fallen target that must finish on the green */
  greenNeed: number;
  /** standing fraction at or below which the target counts as down */
  downAt: number;
  /** reset box in voxels */
  region: [number, number, number, number, number, number];
  tee: V2;
  teeYaw: number;
  cam: { pos: [number, number, number]; look: [number, number, number] };
  /** world-metre point the marker hovers over */
  marker: [number, number, number];
  vehicleHint?: string;
  /** a ram hole: this vehicle counts as a club against the target */
  ram?: 'truck';
  /** where that vehicle waits when the hole starts, if none is already near: x, z, yaw (0 faces north) */
  truckAt?: [number, number, number];
}

export const TAG = {
  hole: (n: number) => n,
  /** front-nine protected neighbours (21-31) */
  protect: (n: number) => 20 + n,
  /** back-nine protected neighbours (32-49; boats use 50+) */
  extra: (k: number) => 32 + k,
};

const v = (m: number) => Math.round(m * INV_VS);

/** golf flag at a tee */
export function teeFlag(b: Builder, x: number, y: number, z: number, n: number): void {
  const t = b.tag; b.tag = 0;
  b.box(x, y, z, x, y + 9, z, M.PAINT_W);
  b.box(x + 1, y + 7, z, x + 3, y + 9, z, n % 2 ? M.PAINT_R : M.STEEL_YELLOW);
  b.box(x - 1, y - 1, z - 1, x + 1, y - 1, z + 1, M.STONE);
  b.tag = t;
}

export function regionAround(x0: number, z0: number, x1: number, z1: number, yLo: number, yHi: number): [number, number, number, number, number, number] {
  return [v(x0), v(yLo), v(z0), v(x1), v(yHi), v(z1)];
}

export function buildHoles(b: Builder, t: Terrain): HoleSpec[] {
  const holes: HoleSpec[] = [];
  const gy = (x: number, z: number) => Math.round(t.heightAt(x, z) * INV_VS);

  // ------------------------------------------------------------- 1 boathouse
  {
    const [cx, cz] = SITES.boathouse;
    const x0 = v(cx - 3), x1 = v(cx + 3) - 1, z0 = v(cz - 4), z1 = v(cz + 4) - 1;
    const deck = v(SEA + 1.0);
    b.tag = TAG.hole(1);
    // stilts: three per long side, anchored in the seabed
    const stiltZ = [z0, Math.round((z0 + z1) / 2) - 1, z1 - 1];
    for (const sx of [x0, x1 - 1]) for (const sz of stiltZ) {
      const bottom = gy((sx + 1) * VS, (sz + 1) * VS) - 1;
      b.box(sx, bottom, sz, sx + 1, deck - 1, sz + 1, M.WOOD_DARK);
    }
    // deck and cross beams
    b.box(x0, deck, z0, x1, deck, z1, M.WOOD);
    for (const sz of stiltZ) b.box(x0, deck - 1, sz, x1, deck - 1, sz + 1, M.WOOD_DARK);
    // plank walls
    const H = 11;
    for (let y = deck + 1; y <= deck + H; y++) {
      const m = y % 4 === 0 ? M.WOOD : M.WOOD_PALE;
      b.box(x0, y, z0, x1, y, z0, m); b.box(x0, y, z1, x1, y, z1, m);
      b.box(x0, y, z0, x0, y, z1, m); b.box(x1, y, z0, x1, y, z1, m);
    }
    // boat door on the water side, windows on the sides
    b.box(x0 + 4, deck + 1, z1, x1 - 4, deck + 8, z1, 0);
    for (const zz of [z0 + 6, z0 + 18]) { b.box(x0, deck + 5, zz, x0, deck + 7, zz + 3, M.GLASS); b.box(x1, deck + 5, zz, x1, deck + 7, zz + 3, M.GLASS); }
    // gable roof along z
    const W = x1 - x0 + 1;
    for (let k = 0; k <= W / 2 + 1; k++) {
      const a = x0 - 1 + k, c = x1 + 1 - k;
      if (a > c) break;
      for (let z = z0 - 1; z <= z1 + 1; z++) { b.set(a, deck + H + 1 + k, z, M.SHEET_GREEN); b.set(Math.min(c, a + 1), deck + H + 1 + k, z, M.SHEET_GREEN); b.set(c, deck + H + 1 + k, z, M.SHEET_GREEN); b.set(Math.max(a, c - 1), deck + H + 1 + k, z, M.SHEET_GREEN); }
      for (let x = a + 2; x <= c - 2; x++) { b.set(x, deck + H + 1 + k, z0, M.WOOD_PALE); b.set(x, deck + H + 1 + k, z1, M.WOOD_PALE); }
    }
    // name board
    b.box(x0 + 6, deck + H - 1, z0 - 1, x1 - 6, deck + H, z0 - 1, M.PAINT_W);
    b.tag = 0;
    holes.push({
      n: 1, name: 'The Boathouse', district: 'Saltmouth Harbour', par: 3, targetTag: 1,
      intro: 'Old Pell\'s boathouse has stood on six rotten stilts since the war. The council wants it in the harbour, not on the slipway.',
      tip: 'Six stilts, three a side. Take out one whole row and the deck goes over that way. Fewer than three, and it may just sag.',
      protect: [{ tag: TAG.hole(18), name: 'Clubhouse' }],
      green: { x0: 95, z0: 163, x1: 112, z1: 184, water: true, label: 'Harbour water' },
      greenNeed: 0.5, downAt: 0.3,
      region: regionAround(92, 146, 114, 186, 2, 22),
      tee: [103, 159], teeYaw: Math.PI,
      cam: { pos: [98, 24, 195], look: [103, 10, 171] }, // firing camera: tools/cam-check.ts
      marker: [cx, SEA + 6, cz],
    });
  }

  // ---------------------------------------------------------- 2 signal tower
  {
    const [cx, cz] = SITES.signal;
    const base = gy(cx, cz);
    b.tag = TAG.hole(2);
    const R = 6; // voxels
    const gx = v(cx), gz = v(cz);
    b.cylinder(gx, gz, base - 3, base + 44, R, M.STONE, 1.4);
    // floors and a stair window column
    for (const fy of [base + 14, base + 28]) b.cylinder(gx, gz, fy, fy, R - 1, M.WOOD);
    for (let y = base + 6; y < base + 40; y += 9) { b.box(gx - R, y, gz - 1, gx - R + 1, y + 3, gz, M.GLASS); b.box(gx + R - 2, y + 4, gz - 1, gx + R - 1, y + 7, gz, M.GLASS); }
    // gallery, lantern and dome
    b.cylinder(gx, gz, base + 45, base + 45, R + 2, M.STONE_DARK);
    b.cylinder(gx, gz, base + 46, base + 52, R - 1, M.GLASS, 1);
    for (let k = 0; k < 4; k++) { const a = (k / 4) * Math.PI * 2; b.box(Math.round(gx + Math.cos(a) * (R - 1.5)), base + 46, Math.round(gz + Math.sin(a) * (R - 1.5)), Math.round(gx + Math.cos(a) * (R - 1.5)), base + 52, Math.round(gz + Math.sin(a) * (R - 1.5)), M.STEEL); }
    b.cylinder(gx, gz, base + 46, base + 46, R - 2, M.STONE_DARK);
    b.box(gx - 1, base + 47, gz - 1, gx, base + 48, gz, M.LAMP);
    b.sphere(gx, base + 53, gz, R, M.COPPER, 1.5, true);
    b.box(gx, base + 53, gz, gx, base + 61, gz, M.STEEL);
    b.box(gx, base + 59, gz + 1, gx, base + 60, gz + 3, M.PAINT_R);
    // red band
    b.cylinder(gx, gz, base + 30, base + 33, R, M.PAINT_R, 1.4);
    b.tag = 0;
    // protected hut on the east of the stack
    b.tag = TAG.protect(2);
    const [hx, hz] = SITES.hut;
    const f = b.frame(v(hx) - 10, gy(hx, hz), v(hz) - 8, 0);
    townhouse(f, { w: 18, d: 16, floors: 1, wall: M.PLASTER_W, trim: M.PLASTER_BLUE, roof: M.SLATE, shutter: M.HULL_B, seed: 77, ridgeAlongU: true, chimney: true });
    b.tag = 0;
    holes.push({
      n: 2, name: 'The Signal Tower', district: 'The Stack', par: 2, targetTag: 2,
      intro: 'The old signal tower on the Stack lost its keeper in 1962. Drop it in the sea to the west, and mind Agnes\'s hut: she still mends nets there.',
      tip: 'A round tower falls toward the side you remove, but only once the cut passes its centre line. A single charge leaves too much ring standing.',
      protect: [{ tag: TAG.protect(2), name: 'Net-mender\'s hut' }],
      green: { x0: 0, z0: 180, x1: 15.5, z1: 216, water: true, label: 'Open sea, west' },
      greenNeed: 0.4, downAt: 0.3,
      region: regionAround(2, 184, 34, 212, 0, 40),
      tee: [24, 194], teeYaw: Math.PI / 2,
      cam: { pos: [10, 29, 173], look: [15, 19, 197] }, // firing camera: tools/cam-check.ts
      marker: [cx, SEA_STACK.h + 16, cz],
      vehicleHint: 'Take the skiff from the harbour slipway.',
    });
  }

  // ----------------------------------------------------------- 3 water tower
  {
    const [cx, cz] = SITES.waterTower;
    const gx = v(cx), gz = v(cz);
    const ground = Math.max(gy(cx - 2, cz - 2), gy(cx + 2, cz - 2), gy(cx - 2, cz + 2), gy(cx + 2, cz + 2));
    b.tag = TAG.hole(3);
    const half = 8; // legs at +-2 m
    const legTop = ground + 48;
    const legs: [number, number][] = [[-half, -half], [half - 2, -half], [-half, half - 2], [half - 2, half - 2]];
    for (const [dx, dz] of legs) {
      b.box(gx + dx, ground - 4, gz + dz, gx + dx + 1, legTop, gz + dz + 1, M.RUST);
      b.tag = 0;
      b.box(gx + dx - 1, ground - 4, gz + dz - 1, gx + dx + 2, ground, gz + dz + 2, M.CONCRETE);
      b.tag = TAG.hole(3);
    }
    // bracing rings and X braces
    for (const ry of [ground + 14, ground + 30]) {
      b.line(gx - half, ry, gz - half, gx + half - 1, ry, gz - half, M.STEEL);
      b.line(gx - half, ry, gz + half - 1, gx + half - 1, ry, gz + half - 1, M.STEEL);
      b.line(gx - half, ry, gz - half, gx - half, ry, gz + half - 1, M.STEEL);
      b.line(gx + half - 1, ry, gz - half, gx + half - 1, ry, gz + half - 1, M.STEEL);
    }
    for (const [a, c] of [[0, 1], [2, 3], [0, 2], [1, 3]] as const) {
      const [ax, az] = legs[a], [bx, bz] = legs[c];
      b.line(gx + ax + 0.5, ground + 14, gz + az + 0.5, gx + bx + 0.5, ground + 30, gz + bz + 0.5, M.STEEL);
      b.line(gx + bx + 0.5, ground + 14, gz + bz + 0.5, gx + ax + 0.5, ground + 30, gz + az + 0.5, M.STEEL);
    }
    // tank
    b.cylinder(gx, gz, legTop + 1, legTop + 1, 11, M.STEEL);
    b.cylinder(gx, gz, legTop + 2, legTop + 17, 10.5, M.STEEL_RED, 1.2);
    for (let k = 0; k < 6; k++) b.cylinder(gx, gz, legTop + 18 + k, legTop + 18 + k, 10.5 - k * 1.8, M.STEEL);
    b.cylinder(gx, gz, legTop + 9, legTop + 10, 10.6, M.PAINT_W, 1.2);
    // ladder
    b.box(gx - half - 1, ground, gz, gx - half - 1, legTop + 18, gz, M.STEEL);
    b.tag = 0;
    // east paddock: dry-stone wall on three sides, open toward the tower
    {
      const x0 = v(cx + 3), x1 = v(cx + 42), z0 = v(cz - 14), z1 = v(cz + 12);
      for (let z = z0; z <= z1; z++) for (let x = x0; x <= x1; x++) {
        if (x < x1 - 1 && z > z0 + 1 && z < z1 - 1) continue;
        if (t.road[x + z * t.nx]) continue;
        const top = t.topY(x, z);
        const hgt = 3 + (hash2(x, z, 31) < 0.35 ? 1 : 0);
        for (let y = top + 1; y <= top + hgt; y++) b.set(x, y, z, (x + y + z) % 5 ? M.STONE_DARK : M.STONE);
      }
    }
    // protected cottage just west
    b.tag = TAG.protect(3);
    const f = b.frame(v(cx - 12), gy(cx - 9, cz + 2), v(cz - 3), 1);
    townhouse(f, { w: 20, d: 18, floors: 1, wall: M.STONE, trim: M.PLASTER_W, roof: M.TILE, shutter: M.SHEET_GREEN, seed: 33, chimney: true, ridgeAlongU: true });
    b.tag = 0;
    holes.push({
      n: 3, name: 'The Water Tower', district: 'Kirkvell', par: 3, targetTag: 3,
      intro: 'Kirkvell\'s water tower has been empty since the reservoir opened. Lay it down in the walled paddock to the east. Mrs Abernathy\'s cottage is right behind it.',
      tip: 'Four legs, braced. Remove the two legs on the paddock side and the tank will follow its weight.',
      protect: [{ tag: TAG.protect(3), name: 'Abernathy cottage' }],
      green: { x0: cx + 3, z0: cz - 14, x1: cx + 42, z1: cz + 12, label: 'East paddock' },
      greenNeed: 0.5, downAt: 0.3,
      region: regionAround(cx - 18, cz - 14, cx + 26, cz + 14, 8, 42),
      tee: [cx - 2, cz + 9], teeYaw: 0,
      cam: { pos: [cx + 12, 26, cz + 22], look: [cx + 6, 18, cz] },
      marker: [cx, 36, cz],
    });
  }

  // ------------------------------------------------------------- 4 radar mast
  {
    const [cx, cz] = SITES.radar;
    const gx = v(cx), gz = v(cz);
    const ground = Math.max(gy(cx - 1.5, cz - 1.5), gy(cx + 1.5, cz + 1.5), gy(cx - 1.5, cz + 1.5), gy(cx + 1.5, cz - 1.5));
    b.tag = TAG.hole(4);
    const h = 6, top = ground + 56;
    const legs: [number, number][] = [[-h, -h], [h - 2, -h], [-h, h - 2], [h - 2, h - 2]];
    for (const [dx, dz] of legs) {
      b.box(gx + dx, ground - 3, gz + dz, gx + dx + 1, top, gz + dz + 1, M.STEEL_W);
      b.tag = 0;
      b.box(gx + dx - 1, ground - 3, gz + dz - 1, gx + dx + 2, ground, gz + dz + 2, M.CONCRETE);
      b.tag = TAG.hole(4);
    }
    for (let y = ground + 8; y < top; y += 12) {
      for (const [a, c] of [[0, 1], [2, 3], [0, 2], [1, 3]] as const) {
        const [ax, az] = legs[a], [bx, bz] = legs[c];
        b.line(gx + ax + 0.5, y, gz + az + 0.5, gx + bx + 0.5, y + 12, gz + bz + 0.5, M.STEEL_RED, 2);
        b.line(gx + ax + 0.5, y + 12, gz + az + 0.5, gx + bx + 0.5, y + 12, gz + bz + 0.5, M.STEEL_W, 2);
      }
    }
    b.box(gx - h, top + 1, gz - h, gx + h - 1, top + 1, gz + h - 1, M.STEEL);
    b.sphere(gx, top + 9, gz, 8.5, M.STEEL_W, 1.3);
    b.box(gx, top + 17, gz, gx, top + 21, gz, M.STEEL);
    b.set(gx, top + 22, gz, M.LAMP);
    b.tag = 0;
    holes.push({
      n: 4, name: 'The Radar Mast', district: 'Gull Point', par: 2, targetTag: 4,
      intro: 'The Navy left a radar mast on Gull Point and never came back for it. It belongs in the sea below the cliffs, not on the battery bunker.',
      tip: 'Legs on the cliff side. Two clean hits and gravity does the rest.',
      protect: [{ tag: TAG.protect(4), name: 'Battery bunker' }],
      green: { x0: 0, z0: 0, x1: 120, z1: 21.5, label: 'Below the north cliffs' },
      greenNeed: 0.45, downAt: 0.3,
      region: regionAround(28, 8, 68, 56, 4, 52),
      tee: [cx + 5, cz + 8], teeYaw: Math.PI * 0.85,
      cam: { pos: [28, 38, -6], look: [48, 25, 21] }, // firing camera: tools/cam-check.ts
      marker: [cx, ground * VS + 20, cz],
    });
  }

  // ---------------------------------------------------------------- 5 windmill
  {
    const [cx, cz] = SITES.windmill;
    const gx = v(cx), gz = v(cz);
    const ground = gy(cx, cz);
    b.tag = TAG.hole(5);
    for (let y = 0; y < 40; y++) {
      const r = 10.5 - y * 0.07;
      b.cylinder(gx, gz, ground - 3 + y, ground - 3 + y, r, y % 7 === 0 ? M.STONE_DARK : M.STONE, 1.6);
    }
    for (const fy of [ground + 12, ground + 24]) b.cylinder(gx, gz, fy, fy, 8.5, M.WOOD);
    b.box(gx - 1, ground - 1, gz - 10, gx + 1, ground + 7, gz - 9, M.WOOD_DARK); // door north
    for (const [y, dz] of [[14, -10], [26, 8], [18, 8]] as const) b.box(gx - 1, ground + y, gz + dz, gx, ground + y + 3, gz + dz + 1, M.GLASS);
    // cap
    for (let k = 0; k < 8; k++) b.cylinder(gx, gz, ground + 37 + k, ground + 37 + k, 9 - k * 1.1, k < 2 ? M.WOOD_DARK : M.THATCH);
    // sails on the south face
    const hub: [number, number, number] = [gx, ground + 39, gz + 9];
    b.box(hub[0] - 1, hub[1] - 1, hub[2] - 3, hub[0] + 1, hub[1] + 1, hub[2] + 2, M.WOOD_DARK);
    for (let k = 0; k < 4; k++) {
      const a = (k / 4) * Math.PI * 2 + 0.4;
      const ex = hub[0] + Math.cos(a) * 16, ey = hub[1] + Math.sin(a) * 16;
      b.line(hub[0], hub[1], hub[2] + 2, ex, ey, hub[2] + 2, M.WOOD_DARK, 2);
      for (let s = 6; s <= 16; s += 2) {
        const px = hub[0] + Math.cos(a) * s, py = hub[1] + Math.sin(a) * s;
        const ox = -Math.sin(a), oy = Math.cos(a);
        b.line(px, py, hub[2] + 2, px + ox * 4, py + oy * 4, hub[2] + 2, s % 4 === 2 ? M.WOOD : M.WOOD_PALE, 1);
      }
    }
    b.tag = 0;
    holes.push({
      n: 5, name: 'The Windmill', district: 'Hollin Meadows', par: 3, targetTag: 5,
      intro: 'The Hollin windmill has not turned in forty years. The farm wants the knoll back. Fell it into the north meadow, away from the farmhouse.',
      tip: 'Stone is strong in compression and weak in tension. Notch more than half the meadow side of the base and its own weight does the rest.',
      protect: [{ tag: TAG.protect(5), name: 'Hollin farmhouse' }],
      green: { x0: cx - 18, z0: cz - 22, x1: cx + 6, z1: cz - 2, label: 'North meadow' },
      greenNeed: 0.5, downAt: 0.3,
      region: regionAround(cx - 22, cz - 26, cx + 24, cz + 22, 6, 34),
      tee: [cx + 6, cz + 6], teeYaw: Math.PI * 0.75,
      cam: { pos: [cx + 18, 24, cz + 4], look: [cx - 4, 18, cz - 6] },
      marker: [cx, 32, cz],
    });
  }

  // -------------------------------------------------------------- 6 smokestack
  {
    const [cx, cz] = SITES.stack;
    const gx = v(cx), gz = v(cz);
    const ground = gy(cx, cz);
    b.box(gx - 9, ground - 4, gz - 9, gx + 8, ground + 5, gz + 8, M.CONCRETE_DARK);
    b.tag = TAG.hole(6);
    for (let y = 6; y < 92; y++) {
      const r = 7.2 - y * 0.018;
      b.cylinder(gx, gz, ground + y, ground + y, r, y % 16 < 2 ? M.BRICK_DARK : M.BRICK, 1.5);
    }
    b.cylinder(gx, gz, ground + 88, ground + 91, 7, M.STEEL, 1.2);
    b.box(gx - 2, ground + 1, gz + 8, gx + 1, ground + 4, gz + 8, M.STEEL); // flue door
    b.tag = 0;
    holes.push({
      n: 6, name: 'The Smokestack', district: 'The Works', par: 2, targetTag: 6,
      intro: 'The cement works\' old stack leans a little more every winter. Bring it down along the haul yard to the north, clear of the works office.',
      tip: 'Classic directional felling: blow out the side facing where you want it to land. Stay away from the plinth\'s far side.',
      protect: [{ tag: TAG.protect(6), name: 'Works office' }],
      green: { x0: cx - 9, z0: 0, x1: cx + 9, z1: cz + 2, label: 'North haul yard and the shore below' },
      greenNeed: 0.5, downAt: 0.3,
      region: regionAround(cx - 16, cz - 32, cx + 14, cz + 20, 8, 40),
      tee: [163, 67], teeYaw: Math.PI * 0.8,
      cam: { pos: [124, 34, 42], look: [156, 23, 37] }, // firing camera: tools/cam-check.ts
      marker: [cx, 38, cz],
    });
  }

  // ---------------------------------------------------------------- 7 conveyor
  {
    const [cx, cz] = SITES.conveyor;
    b.tag = TAG.hole(7);
    const deckY = v(17.5);
    const xa = v(cx - 4), xb = v(cx + 16), za = v(cz) - 2, zb = v(cz) + 2;
    // truss deck: bottom chords, top rails, diagonals
    b.box(xa, deckY, za, xb, deckY, zb, M.RUST);
    b.box(xa, deckY + 1, za + 1, xb, deckY + 1, zb - 1, M.BLACK); // belt
    for (const zz of [za, zb]) {
      b.box(xa, deckY + 6, zz, xb, deckY + 6, zz, M.RUST);
      for (let x = xa; x < xb; x += 6) { b.line(x, deckY, zz, x + 3, deckY + 6, zz, M.RUST); b.line(x + 3, deckY + 6, zz, x + 6, deckY, zz, M.RUST); }
    }
    for (let x = xa; x <= xb; x += 6) b.box(x, deckY + 6, za, x, deckY + 6, zb, M.RUST);
    // trestles: one on the rim, one in the pit
    for (const tx of [v(cx + 2), v(cx + 10)]) {
      const g = gy(tx * VS, cz) - 1;
      for (const zz of [za, zb - 1]) b.box(tx, g, zz, tx + 1, deckY - 1, zz + 1, M.STEEL);
      b.line(tx, g + 4, za, tx, deckY - 2, zb, M.STEEL);
      b.line(tx, g + 4, zb, tx, deckY - 2, za, M.STEEL);
    }
    // hopper on legs at the far end
    const hx = xb - 4;
    const hg = gy(hx * VS, cz) - 1;
    void hg;
    for (let k = 0; k < 7; k++) b.box(hx - 5 + Math.floor(k / 2), deckY + 3 + k, v(cz) - 5 + Math.floor(k / 2), hx + 5 - Math.floor(k / 2), deckY + 3 + k, v(cz) + 5 - Math.floor(k / 2), k % 2 ? M.STEEL_YELLOW : M.RUST);
    b.tag = 0;
    holes.push({
      n: 7, name: 'The Conveyor', district: 'Quarry', par: 3, targetTag: 7,
      intro: 'The quarry conveyor runs from the crusher house out over the pit. The crusher stays. Everything past it goes to the bottom of the pit.',
      tip: 'Steel spans a long way. Cut the belt free of the crusher house, then take its legs.',
      protect: [{ tag: TAG.protect(7), name: 'Crusher house' }],
      green: { x0: 178, z0: 30, x1: 206, z1: 58, yMax: 13, label: 'Quarry floor' },
      greenNeed: 0.5, downAt: 0.35,
      // the belt moved 2.5 m north off the hopper; tee and reset box stay where they were
      region: regionAround(cx - 16, 24, cx + 24, 58, 6, 34),
      tee: [178, 60.5], teeYaw: -Math.PI * 0.11, // south rim: the whole belt in view (tee-check)
      cam: { pos: [cx + 6, 26, cz + 20], look: [cx + 6, 14, cz] },
      marker: [cx + 6, 26, cz],
    });
  }

  // ------------------------------------------------------------------- 8 hotel
  {
    const [cx, cz] = SITES.hotel;
    const x0 = v(cx - 8), x1 = v(cx + 8) - 1, z0 = v(cz - 5), z1 = v(cz + 5) - 1;
    const ground = Math.max(gy(cx - 8, cz - 5), gy(cx + 8, cz + 5), gy(cx - 8, cz + 5), gy(cx + 8, cz - 5));
    b.tag = TAG.hole(8);
    const f = b.frame(x0, ground, z0, 0);
    prepareSite(f, -2, -2, x1 - x0 + 2, z1 - z0 + 2, 70, M.CONCRETE_DARK);
    const FH = 12, floors = 4;
    const W = x1 - x0 + 1, D = z1 - z0 + 1;
    f.box(0, 0, 0, W - 1, 0, D - 1, M.CONCRETE_DARK);
    const colU = [0, 16, 31, 47, 62], colV = [0, 19, 38];
    for (let k = 0; k < floors; k++) {
      const yb = 1 + k * FH;
      // the ground floor stands on pilotis of tired 1974 concrete
      for (const cu of colU) for (const cv of colV) f.box(cu, yb, cv, cu + 1, yb + FH - 2, cv + 1, k === 0 ? M.CONCRETE_OLD : M.CONCRETE);
      f.box(0, yb + FH - 1, 0, W - 1, yb + FH - 1, D - 1, M.CONCRETE);
      if (k === 0) continue;
      // facades: plaster west/north/south walls with windows, glass east
      for (let u = 0; u < W; u++) for (let y = yb; y < yb + FH - 1; y++) {
        const win = (u % 8) >= 2 && (u % 8) <= 6 && y >= yb + 3 && y <= yb + 8;
        f.set(u, y, 0, win ? M.GLASS : M.PLASTER_W);
        f.set(u, y, D - 1, win ? M.GLASS : M.PLASTER_W);
      }
      for (let vv = 0; vv < D; vv++) for (let y = yb; y < yb + FH - 1; y++) {
        f.set(0, y, vv, (vv % 8 >= 2 && vv % 8 <= 6 && y >= yb + 3 && y <= yb + 8) ? M.GLASS : M.PLASTER_PINK);
        f.set(W - 1, y, vv, M.GLASS);
      }
      // balconies on the south side
      for (let u = 2; u < W - 2; u++) { f.set(u, yb - 1, D, M.CONCRETE); f.set(u, yb - 1, D + 1, M.CONCRETE); if (u % 2 === 0) { f.set(u, yb, D + 1, M.STEEL); } f.set(u, yb + 1, D + 1, M.STEEL); }
    }
    // open lobby under the pilotis: desk, planters, a parked scooter (loose
    // furniture, not structure: none of it reaches the first floor slab)
    b.tag = 0;
    f.box(24, 1, 16, 38, 4, 18, M.WOOD_DARK); f.box(24, 5, 16, 38, 5, 18, M.WOOD_PALE);
    for (const [pu, pv] of [[6, 4], [56, 4], [6, 33], [56, 33]]) { f.box(pu, 1, pv, pu + 3, 3, pv + 3, M.TILE); f.box(pu, 4, pv, pu + 3, 6, pv + 3, M.HEDGE); }
    f.box(10, 1, 24, 15, 3, 25, M.PAINT_R); f.box(10, 4, 24, 11, 5, 25, M.BLACK);
    b.tag = TAG.hole(8);
    // roof parapet and sign
    const ry = 1 + floors * FH;
    for (let u = 0; u < W; u++) { f.set(u, ry, 0, M.CONCRETE); f.set(u, ry, D - 1, M.CONCRETE); }
    for (let vv = 0; vv < D; vv++) { f.set(0, ry, vv, M.CONCRETE); f.set(W - 1, ry, vv, M.CONCRETE); }
    for (let u = 16; u <= 46; u += 6) { f.box(u, ry - 1, 2, u, ry + 6, 3, M.STEEL); f.box(u, ry - 1, 4, u, ry + 3, 4, M.STEEL); }
    f.box(16, ry + 7, 2, 46, ry + 11, 2, M.PLASTER_BLUE);
    for (let u = 18; u <= 44; u += 3) f.box(u, ry + 8, 1, u + 1, ry + 10, 1, M.LAMP);
    b.tag = 0;
    holes.push({
      n: 8, name: 'Hotel Coral', district: 'Coral Strand', par: 3, targetTag: 8,
      intro: 'Hotel Coral was built in 1974 with more optimism than cement. It has to come straight down into its own footprint: the beach bar opens at six.',
      tip: 'Fifteen tired columns carry four floors, with little to spare. Take the middle row and the rest are overloaded: the whole frame drops straight down.',
      protect: [{ tag: TAG.protect(8), name: 'Beach bar' }],
      green: { x0: cx - 11, z0: cz - 8, x1: cx + 11, z1: cz + 8, label: 'Its own footprint' },
      greenNeed: 0.65, downAt: 0.3,
      region: regionAround(cx - 16, cz - 12, cx + 22, cz + 22, 6, 36),
      tee: [cx - 12, cz - 8], teeYaw: -Math.PI * 0.75,
      cam: { pos: [209, 22, 130], look: [196, 16, 110] }, // firing camera: tools/cam-check.ts
      marker: [cx, 32, cz],
    });
  }

  // ------------------------------------------------------- 9 crane and cannery
  {
    const [kx, kz] = SITES.cannery;
    b.tag = TAG.protect(11);
    // cannery shed on piles over the water
    const x0 = v(kx - 6), x1 = v(kx + 4.5) - 1, z0 = v(163.5), z1 = v(171) - 1;
    const deck = v(SEA + 1.4);
    for (let x = x0; x <= x1; x += 8) for (let z = z0; z <= z1; z += 8) {
      const bot = gy((x + 1) * VS, (z + 1) * VS) - 1;
      b.box(x, bot, z, x + 1, deck - 1, z + 1, M.WOOD_DARK);
    }
    b.box(x0, deck, z0, x1, deck, z1, M.WOOD);
    const H = 16;
    for (let y = deck + 1; y <= deck + H; y++) {
      const m = y > deck + 12 ? M.BRICK_DARK : M.BRICK;
      b.box(x0, y, z0, x1, y, z0, m); b.box(x0, y, z1, x1, y, z1, m);
      b.box(x0, y, z0, x0, y, z1, m); b.box(x1, y, z0, x1, y, z1, m);
    }
    for (let z = z0 + 4; z < z1 - 4; z += 7) { b.box(x0, deck + 6, z, x0, deck + 10, z + 3, M.WINDOW_DARK); b.box(x1, deck + 6, z, x1, deck + 10, z + 3, M.WINDOW_DARK); }
    b.box(x0 + 10, deck + 1, z1, x1 - 10, deck + 11, z1, M.SHEET_GREEN);
    // roof rows overlap the row below by one voxel so the sheet is one member
    for (let k = 0; k < 6; k++) for (let x = x0 - 1; x <= x1 + 1; x++) {
      for (let q = -1; q <= 2; q++) { b.set(x, deck + H + 1 + k, Math.min(z0 + q + k * 3, z1), M.SHEET); b.set(x, deck + H + 1 + k, Math.max(z1 - q - k * 3, z0), M.SHEET); }
    }
    for (let k = 0; k < 6; k++) for (let z = z0 + 2 + k * 3; z <= z1 - 2 - k * 3; z++) { b.set(x0, deck + H + 1 + k, z, M.BRICK_DARK); b.set(x1, deck + H + 1 + k, z, M.BRICK_DARK); }
    b.box(x0 + 8, deck + H + 2, z0 - 1, x1 - 8, deck + H + 5, z0 - 1, M.PAINT_W);
    b.tag = TAG.hole(9);
    // crane: portal on four legs at the quay edge, tower, jib reaching over the water
    const [qx, qz] = SITES.crane;
    const gx = v(qx), gz = v(qz);
    const base = v(SEA + 1.75);
    const legs: [number, number][] = [[-8, -8], [6, -8], [-8, 6], [6, 6]];
    for (const [dx, dz] of legs) {
      const bot = gy((gx + dx + 1) * VS, (gz + dz + 1) * VS) - 1;
      b.box(gx + dx, Math.min(bot, base - 2), gz + dz, gx + dx + 1, base + 20, gz + dz + 1, M.STEEL_YELLOW);
    }
    b.box(gx - 8, base + 21, gz - 8, gx + 7, base + 22, gz + 7, M.STEEL_YELLOW);
    for (const [a, c] of [[0, 1], [2, 3], [0, 2], [1, 3]] as const) {
      const [ax, az] = legs[a], [bx, bz] = legs[c];
      b.line(gx + ax + 0.5, base + 4, gz + az + 0.5, gx + bx + 0.5, base + 20, gz + bz + 0.5, M.STEEL_YELLOW);
    }
    b.box(gx - 3, base + 23, gz - 3, gx + 2, base + 52, gz + 2, M.STEEL_YELLOW);
    b.box(gx - 2, base + 24, gz - 2, gx + 1, base + 51, gz + 1, 0);
    b.box(gx - 4, base + 44, gz + 3, gx + 3, base + 50, gz + 7, M.PAINT_W); // cab
    b.box(gx - 3, base + 46, gz + 7, gx + 2, base + 48, gz + 7, M.GLASS);
    // jib west over the cannery, counter-jib east
    b.box(gx - 52, base + 53, gz - 1, gx + 14, base + 53, gz, M.STEEL_YELLOW);
    b.box(gx - 52, base + 57, gz - 1, gx + 2, base + 57, gz, M.STEEL_YELLOW);
    for (let x = gx - 52; x < gx; x += 4) b.line(x, base + 53, gz - 0.5, x + 2, base + 57, gz - 0.5, M.STEEL_YELLOW);
    b.box(gx + 7, base + 47, gz - 4, gx + 15, base + 52, gz + 3, M.CONCRETE_DARK); // counterweight
    b.line(gx, base + 62, gz - 0.5, gx - 50, base + 57, gz - 0.5, M.STEEL);
    b.line(gx, base + 62, gz - 0.5, gx + 12, base + 53, gz - 0.5, M.STEEL);
    b.box(gx - 1, base + 53, gz - 1, gx, base + 62, gz, M.STEEL_YELLOW);
    b.box(gx - 24, base + 47, gz - 1, gx - 24, base + 52, gz - 1, M.STEEL); // hook line
    b.box(gx - 25, base + 45, gz - 2, gx - 23, base + 46, gz, M.STEEL_RED);
    b.tag = 0;
    holes.push({
      n: 9, name: 'The Harbour Crane', district: 'Saltmouth Harbour', par: 2, targetTag: 9,
      intro: 'The turn. The old dock crane goes into the harbour. The cannery under its jib is about to become the island museum and the fish market is the island\'s pride. The lighthouse is the next hole: it comes down your way, not the crane\'s. Touch none of them.',
      tip: 'The crane is top-heavy and its jib already hangs west over the cannery. Make it fall south, into open water.',
      protect: [{ tag: TAG.hole(10), name: 'Lighthouse' }, { tag: TAG.protect(10), name: 'Fish market' }, { tag: TAG.protect(11), name: 'Cannery' }],
      green: { x0: 140, z0: 162.5, x1: 186, z1: 192, water: true, label: 'Harbour water' },
      greenNeed: 0.45, downAt: 0.3,
      region: regionAround(136, 146, 190, 200, 2, 46),
      tee: [177, 147], teeYaw: Math.PI * 0.85,
      cam: { pos: [150, 22, 186], look: [166, 14, 168] },
      marker: [168, 26, 168],
    });
  }
  return holes;
}

export { deciduousTree, warehouse };
