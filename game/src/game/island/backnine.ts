// The back nine of the Keystone Isle course (holes 10-18): the coast, the
// water and the vehicles. The lighthouse is built with the districts (tagged
// hole 10); everything else is built in this file. The lighthouse and the
// clubhouse stand through the front nine as protected neighbours.
//
// Two holes are "ram holes": the works truck counts as a club. Each run at the
// target at ramming speed is one stroke (course.ts), and the caddie's lines
// model a ram as the same blast the truck makes (vehicles.ts).

import { M } from '../../engine/materials';
import { INV_VS, VS } from '../../engine/world';
import { Builder } from './build';
import { SEA, SITES, V2 } from './plan';
import { Terrain } from './terrain';
import { hash2 } from '../../engine/noise';
import { HoleSpec, TAG, regionAround } from './holes';
import { pineTree } from './structures';

const v = (m: number) => Math.round(m * INV_VS);

/** extra sites the back nine adds to the plan */
export const BACK = {
  beacon: [176.4, 188.4] as V2,
  wreck: { bow: 58, crack: 70, stern: 77, z: 205 },
  wheel: [68, 169] as V2,
  huts: [48, 180] as V2,
  garden: { x0: 34, x1: 46, z0: 104, z1: 116 },
  pylon: [124, 93] as V2,
  pylonsOther: [[101, 100], [147, 86]] as V2[],
  hopper: [193, 51] as V2,
  barn: { x0: 140, x1: 152, z0: 63, z1: 73 },
  pier: { x0: 212, x1: 238, z: 100 },
};

/**
 * A truck run-up for a ram hole, heading north (-z) into the target: level
 * ground at voxel height `level` from zs to zf, then a straight ramp back to
 * the terrain at ze. Keep the ramp under about 15%: the vehicle sweep starts
 * 0.5 m above the wheels, so a truck cannot climb much past 20%. Cut and fill; tagged voxels (other holes' structures,
 * protected buildings) are never touched. Writes untagged ground.
 */
function runUp(b: Builder, t: Terrain, x0: number, x1: number, zs: number, zf: number, ze: number, level: number): void {
  const tag = b.tag;
  b.tag = 0;
  for (let x = x0; x <= x1; x++) for (let z = zs; z <= ze; z++) {
    const top = t.topY(x, z);
    const end = t.topY(x, ze + 1);
    const f = z <= zf ? 0 : (z - zf) / (ze - zf);
    const want = Math.round(level + (end - level) * f);
    for (let y = want + 1; y <= Math.max(top, want) + 24; y++) if (!b.w.getTag(x, y, z)) b.set(x, y, z, 0);
    for (let y = Math.min(top, want) - 2; y <= want; y++) {
      if (b.w.getTag(x, y, z)) continue;
      b.set(x, y, z, y === want || y > top ? M.GRAVEL : b.get(x, y, z) || M.DIRT);
    }
  }
  b.tag = tag;
}

export function buildBackNine(b: Builder, t: Terrain): HoleSpec[] {
  const holes: HoleSpec[] = [];
  const gy = (x: number, z: number) => Math.round(t.heightAt(x, z) * INV_VS);

  // ---------------------------------------------------------- 10 the old light
  // the tower is built by the districts (tagged hole 10); the new harbour
  // beacon on the breakwater is its protected neighbour
  {
    const [bx, bz] = BACK.beacon;
    const gx = v(bx), gz = v(bz), base = t.topY(gx, gz) + 1;
    b.tag = TAG.extra(0);
    b.box(gx - 2, base, gz - 2, gx + 1, base, gz + 1, M.CONCRETE);
    for (const [dx, dz] of [[-1, -1], [0, -1], [-1, 0], [0, 0]]) b.box(gx + dx, base + 1, gz + dz, gx + dx, base + 22, gz + dz, M.STEEL_W);
    for (let y = base + 3; y < base + 22; y += 5) b.box(gx - 2, y, gz - 2, gx + 1, y, gz + 1, M.STEEL);
    b.box(gx - 2, base + 23, gz - 2, gx + 1, base + 23, gz + 1, M.STEEL);
    b.box(gx - 1, base + 24, gz - 1, gx, base + 26, gz, M.GLASS);
    b.set(gx - 1, base + 25, gz - 1, M.LAMP);
    b.box(gx - 1, base + 27, gz - 1, gx, base + 27, gz, M.SHEET_GREEN);
    b.tag = 0;
    const [lx, lz] = SITES.lighthouse;
    holes.push({
      n: 10, name: 'The Old Light', district: 'Saltmouth Harbour', par: 2, targetTag: 10,
      intro: 'The back nine starts at the end of the breakwater. The old light was switched off when the new beacon went up beside it. Put the tower in the sea: the beacon guides the boats in tonight.',
      tip: 'A round tower only goes over when you take more than half of its base. Cut the seaward side and keep the breakwater side whole.',
      protect: [{ tag: TAG.extra(0), name: 'Harbour beacon' }],
      green: { x0: 140, z0: 186, x1: 200, z1: 216, water: true, label: 'Open water off the breakwater' },
      greenNeed: 0.5, downAt: 0.3,
      region: regionAround(150, 178, 196, 216, 2, 32),
      tee: [182.0, 178.5], teeYaw: Math.PI * 0.84, // off the rocks it lands on (tee audit)
      cam: { pos: [150, 20, 186], look: [166, 14, 200] },
      marker: [lx, 30, lz],
    });
  }

  // --------------------------------------------------------------- 11 the wreck
  {
    const W = BACK.wreck;
    const keel = v(SEA - 1.25), deck = keel + 10;
    const bx0 = v(W.bow), bx1 = v(W.stern) - 1, crack = v(W.crack);
    const zc = v(W.z);
    // reef: a rock shelf under the bow, a few heads breaking the surface
    for (let x = bx0 - 10; x < crack + 1; x++) for (let z = zc - 14; z <= zc + 13; z++) {
      const edge = Math.max(0, x - (crack - 4)) * 0.6 + Math.abs(z - zc) * 0.18 + hash2(x, z, 41) * 1.4;
      const top = keel - 1 - Math.floor(edge);
      const floor = t.topY(x, z);
      for (let y = floor + 1; y <= top; y++) b.set(x, y, z, hash2(x, y + z, 43) < 0.3 ? M.ROCK_DARK : M.ROCK);
    }
    for (const [x, z, r] of [[57, 200.5, 1.5], [61, 210.5, 1.3], [66, 199.5, 1.0], [70.5, 211, 1.1], [55, 206, 1.2]] as [number, number, number][])
      b.sphere(v(x), v(SEA - 0.5), v(z), r * INV_VS, M.ROCK_DARK);
    // hull: a 21 m coaster, bow west on the reef, stern over deep water.
    // Her back broke at the reef edge: only the two steel gunwales still
    // carry the stern.
    const half = (x: number) => {
      const f = Math.min(1, (x - bx0 + 3) / 20);
      return Math.max(2, Math.round(7 * Math.sqrt(f)));
    };
    const keelAt = (x: number) => keel + Math.max(0, Math.round((bx0 + 8 - x) * 0.6)) + Math.max(0, x - (bx1 - 5));
    const tagged = (x: number) => x >= crack;
    for (let x = bx0; x <= bx1; x++) {
      b.tag = tagged(x) ? TAG.hole(11) : 0;
      const hb = half(x), kb = keelAt(x);
      const slot = x === crack || x === crack + 1;
      for (let y = kb; y <= deck; y++) for (let dz = -hb; dz <= hb - 1; dz++) {
        const z = zc + dz;
        const side = dz === -hb || dz === hb - 1;
        const bottom = y === kb;
        const top = y === deck;
        const transom = x === bx1;
        if (!(side || bottom || top || transom)) continue;
        const gunwale = (dz <= -hb + 1 || dz >= hb - 2) && y >= deck - 1;
        if (slot && !gunwale) continue;
        let m: number;
        if (gunwale || top) m = M.STEEL;
        else if (y < v(SEA) - 1) m = hash2(x, y * 7 + z, 5) < 0.3 ? M.RUST : M.STEEL_RED;
        else m = hash2(x * 3, y, z, ) < 0.35 ? M.RUST : M.STEEL;
        if (top && !gunwale && x > crack + 4 && x < bx1 - 18 && dz > -hb + 3 && dz < hb - 4) m = 0; // open hold
        if (top && !gunwale && x > bx0 + 10 && x < crack - 4 && dz > -hb + 3 && dz < hb - 4) m = 0; // fore hold
        if (m) b.set(x, y, z, m);
      }
      // ribs every 6 voxels stiffen the plates (and show through the holds)
      if (!slot && x % 6 === 0) for (let dz = -hb + 1; dz <= hb - 2; dz++) b.set(x, kb + 1, zc + dz, M.RUST);
      // the bow rests on the reef: its keel plates sit on the rock shelf
    }
    // bulwark rails and a bow post (untagged, on the reef side)
    b.tag = 0;
    for (let x = bx0 + 2; x < crack - 1; x += 2) { const hb = half(x); b.set(x, deck + 1, zc - hb, M.RUST); b.set(x, deck + 1, zc + hb - 1, M.RUST); }
    b.box(bx0, deck + 1, zc - 1, bx0 + 1, deck + 5, zc, M.RUST);
    // foremast with a derrick, stepped on a deck beam across the fore hold
    b.box(bx0 + 21, deck, zc - half(bx0 + 21), bx0 + 24, deck, zc + half(bx0 + 21) - 1, M.STEEL);
    b.box(bx0 + 22, deck + 1, zc - 1, bx0 + 23, deck + 30, zc, M.STEEL);
    b.box(bx0 + 18, deck + 22, zc - 1, bx0 + 27, deck + 22, zc, M.STEEL); // yard
    b.tag = TAG.hole(11);
    // wheelhouse and funnel on the stern
    const wx0 = bx1 - 16, wx1 = bx1 - 4;
    for (let y = deck + 1; y <= deck + 12; y++) for (let x = wx0; x <= wx1; x++) for (let dz = -5; dz <= 4; dz++) {
      const wall = x === wx0 || x === wx1 || dz === -5 || dz === 4;
      if (!wall) continue;
      const win = y >= deck + 7 && y <= deck + 9 && ((x - wx0) % 3 !== 0 || dz === -5 || dz === 4) && !(x === wx0 && (dz === -5 || dz === 4));
      b.set(x, y, zc + dz, win ? (hash2(x, y, dz) < 0.3 ? 0 : M.GLASS) : (hash2(x, y, dz + 9) < 0.25 ? M.RUST : M.PAINT_W));
    }
    b.box(wx0 - 1, deck + 13, zc - 6, wx1 + 1, deck + 13, zc + 5, M.STEEL);
    for (let y = deck + 14; y <= deck + 24; y++) {
      const m = y >= deck + 21 ? M.BLACK : y >= deck + 19 ? M.STEEL_RED : M.STEEL_YELLOW;
      for (let x = wx0 + 3; x <= wx0 + 7; x++) for (let dz = -2; dz <= 2; dz++) if ((x - wx0 - 5) ** 2 + dz * dz <= 5) b.set(x, y, zc + dz, m);
    }
    b.box(wx1 - 2, deck + 14, zc - 1, wx1 - 2, deck + 22, zc - 1, M.STEEL); // aerial
    b.tag = 0;
    const cx = (W.crack + W.stern) / 2;
    holes.push({
      n: 11, name: 'The Wreck', district: 'Gannet Ledge', par: 2, targetTag: 11,
      intro: 'The coaster Marguerite went onto Gannet Ledge in the gale of \'72 and broke her back. The stern hangs over deep water and the salvage firm wants it at the bottom, where it can\'t snag a net.',
      tip: 'Look at the crack: the plates are gone, and only the two steel gunwales still hold the stern on. Cut both and it goes.',
      protect: [],
      green: { x0: 56, z0: 192, x1: 100, z1: 216, water: true, label: 'The deep water off the ledge' },
      greenNeed: 0.6, downAt: 0.3,
      region: regionAround(52, 192, 92, 216, 0, 22),
      tee: [64, 183], teeYaw: -Math.PI * 0.92, // up the beach, off the green (tee audit)
      cam: { pos: [cx + 6, 15, W.z - 16], look: [cx, 8, W.z] },
      marker: [cx, 16, W.z],
      vehicleHint: 'Take the skiff from the west pier, or swim out from the cove.',
    });
  }

  // ----------------------------------------------------------- 12 the big wheel
  {
    const [wx, wz] = BACK.wheel;
    const xc = v(wx), zc = v(wz);
    const g = Math.max(gy(wx - 4, wz - 2), gy(wx + 4, wz - 2), gy(wx - 4, wz + 2), gy(wx + 4, wz + 2));
    const hubY = g + 26, R = 20;
    // concrete pads under the A-frames (untagged ground works)
    for (const dx of [-15, 13]) { b.box(xc + dx - 1, g - 3, zc - 8, xc + dx + 2, g, zc - 5, M.CONCRETE); b.footing(xc + dx, g - 4, zc - 7, M.CONCRETE); }
    b.tag = TAG.hole(12);
    // the north stand is an A-frame with a king post under the axle
    for (const dz of [-6]) {
      const z = zc + dz - 1;
      b.line(xc - 14, g + 1, z + 0.5, xc - 0.5, hubY, z + 0.5, M.STEEL_RED, 2);
      b.line(xc + 14, g + 1, z + 0.5, xc + 0.5, hubY, z + 0.5, M.STEEL_RED, 2);
      b.box(xc - 7, g + 13, z, xc + 6, g + 13, z + 1, M.STEEL_RED);
      b.line(xc - 7, g + 13, z + 0.5, xc + 6, g + 3, z + 0.5, M.STEEL_RED);
      // the king post straight under the axle carries the weight, on a pad
      b.tag = 0;
      b.box(xc - 2, g - 1, z - 1, xc + 1, g, z + 2, M.CONCRETE);
      for (let px = xc - 2; px <= xc + 1; px++) for (let pz = z - 1; pz <= z + 2; pz++) b.footing(px, g - 2, pz, M.CONCRETE);
      b.tag = TAG.hole(12);
      b.box(xc - 1, g + 1, z, xc, hubY - 1, z + 1, M.STEEL_RED);
    }
    // the south stand is a portal: two posts on pads and a head beam the axle
    // rests on. Its posts stand on their pads with nothing beside them, so a
    // cut at the foot leaves no stub for the wheel to hang on.
    {
      const z = zc + 6;
      b.tag = 0;
      for (const px of [xc - 7, xc + 5]) {
        b.box(px - 1, g - 1, z - 1, px + 2, g, z + 2, M.CONCRETE);
        for (let ax = px - 1; ax <= px + 2; ax++) for (let az = z - 1; az <= z + 2; az++) b.footing(ax, g - 2, az, M.CONCRETE);
      }
      b.tag = TAG.hole(12);
      for (const px of [xc - 7, xc + 5]) b.box(px, g + 1, z, px + 1, hubY - 2, z + 1, M.STEEL_RED);
      b.box(xc - 7, hubY - 2, z, xc + 6, hubY - 2, z + 1, M.STEEL_RED);
      b.line(xc - 6, hubY - 7, z + 0.5, xc - 3, hubY - 2, z + 0.5, M.STEEL_RED);
      b.line(xc + 5, hubY - 7, z + 0.5, xc + 2, hubY - 2, z + 0.5, M.STEEL_RED);
      for (let y = g + 4; y < hubY - 3; y += 3) b.set(xc - 7, y, z + 2, M.STEEL); // ladder rungs
    }
    // axle and hub
    b.box(xc - 1, hubY - 1, zc - 7, xc, hubY, zc + 7, M.STEEL);
    for (let dx = -3; dx <= 2; dx++) for (let dy = -3; dy <= 2; dy++) if ((dx + 0.5) ** 2 + (dy + 0.5) ** 2 <= 9) b.box(xc + dx, hubY + dy, zc - 2, xc + dx, hubY + dy, zc + 1, M.STEEL_RED);
    // rim: an outer and an inner ring tied by short struts, two rims 4 apart
    const ringAt = (r: number, z0: number, z1: number, m: number) => {
      const n = Math.ceil(2 * Math.PI * r * 2);
      let px = -1e9, py = -1e9;
      for (let i = 0; i <= n; i++) {
        const a = (i / n) * Math.PI * 2;
        const x = Math.round(xc + Math.cos(a) * r - 0.5), y = Math.round(hubY + Math.sin(a) * r - 0.5);
        if (x === px && y === py) continue;
        // keep the ring face-connected
        if (px > -1e8 && x !== px && y !== py) b.box(x, py, z0, x, py, z1, m);
        b.box(x, y, z0, x, y, z1, m);
        px = x; py = y;
      }
    };
    for (const zz of [zc - 2, zc + 1]) { ringAt(R, zz, zz, M.STEEL_W); ringAt(R - 4, zz, zz, M.STEEL_W); }
    const spokes = 16;
    for (let k = 0; k < spokes; k++) {
      const a = (k / spokes) * Math.PI * 2;
      const ex = xc + Math.cos(a) * (R - 0.5), ey = hubY + Math.sin(a) * (R - 0.5);
      for (const zz of [zc - 2, zc + 1]) b.line(xc, hubY, zz + 0.5, ex, ey, zz + 0.5, M.STEEL);
      b.line(ex, ey, zc - 1.5, ex, ey, zc + 1.5, M.STEEL_W);
    }
    // gondolas hang below every other spoke end, outside the rims
    const cols = [M.PAINT_R, M.STEEL_YELLOW, M.PLASTER_BLUE, M.PLASTER_MINT, M.PAINT_W, M.PLASTER_PINK];
    for (let k = 0; k < spokes; k += 2) {
      const a = (k / spokes) * Math.PI * 2 + Math.PI / spokes;
      const px = Math.round(xc + Math.cos(a) * R - 0.5), py = Math.round(hubY + Math.sin(a) * R - 0.5);
      const m = cols[(k / 2) % cols.length];
      b.box(px, py - 1, zc - 1, px, py, zc, M.STEEL);
      b.box(px - 1, py - 4, zc - 1, px + 1, py - 2, zc, m);
      b.box(px - 1, py - 3, zc - 1, px + 1, py - 3, zc, M.GLASS);
      b.box(px - 2, py - 2, zc - 2, px + 2, py - 2, zc + 1, m);
    }
    b.tag = 0;
    // ticket booth and a strip of bunting posts (scenery)
    for (let x = xc + 22; x <= xc + 27; x++) for (let z = zc + 10; z <= zc + 15; z++) b.footing(x, g - 1, z, M.CONCRETE);
    b.box(xc + 22, g, zc + 10, xc + 27, g + 9, zc + 15, M.PAINT_W);
    b.box(xc + 22, g + 4, zc + 10, xc + 27, g + 6, zc + 10, M.GLASS);
    for (let k = 0; k < 4; k++) b.box(xc + 21 + k, g + 10 + k, zc + 9 + k, xc + 28 - k, g + 10 + k, zc + 16 - k, k % 2 ? M.PAINT_W : M.PAINT_R);
    // protected: a row of beach huts on the cove's west side
    b.tag = TAG.extra(1);
    const [hx, hz] = BACK.huts;
    const hutCols = [M.PLASTER_BLUE, M.PAINT_W, M.PAINT_R, M.STEEL_YELLOW, M.PLASTER_MINT];
    for (let i = 0; i < 5; i++) {
      const x0 = v(hx - 6 + i * 2.6), z0 = v(hz);
      const base = gy(hx - 6 + i * 2.6, hz) ;
      b.box(x0, base - 2, z0, x0 + 7, base - 1, z0 + 7, M.WOOD_DARK);
      for (let y = base; y <= base + 9; y++) for (let x = x0; x <= x0 + 7; x++) for (let z = z0; z <= z0 + 7; z++) {
        const wall = x === x0 || x === x0 + 7 || z === z0 || z === z0 + 7;
        if (!wall) continue;
        b.set(x, y, z, z === z0 + 7 && x > x0 + 1 && x < x0 + 6 && y < base + 7 ? M.WOOD_PALE : hutCols[i]);
      }
      for (let k = 0; k < 5; k++) b.box(x0 - 1 + k, base + 10 + k, z0 - 1, x0 + 8 - k, base + 10 + k, z0 + 8, M.PAINT_W);
    }
    b.tag = 0;
    holes.push({
      n: 12, name: 'The Big Wheel', district: 'Cove Lawn', par: 2, targetTag: 12,
      intro: 'The summer fair last came in 1998 and left its wheel behind. It goes down the lawn toward the cove, and the beach huts to the west stay exactly as they are.',
      tip: 'The north stand is an A-frame; the south stand is two posts and a beam. Take both posts at the foot and the wheel goes over onto the lawn.',
      protect: [{ tag: TAG.extra(1), name: 'Beach huts' }],
      green: { x0: wx - 12, z0: wz + 4, x1: wx + 18, z1: wz + 26, label: 'Lower lawn and the cove beach' },
      greenNeed: 0.5, downAt: 0.3,
      region: regionAround(wx - 26, wz - 16, wx + 22, wz + 30, 4, 30),
      tee: [wx + 4, wz - 14], teeYaw: 0,
      cam: { pos: [wx + 26, 18, wz + 18], look: [wx, 11, wz + 6] },
      marker: [wx, 30, wz],
    });
  }

  // ------------------------------------------------------- 13 the winter garden
  {
    const G = BACK.garden;
    const x0 = v(G.x0), x1 = v(G.x1) - 1, z0 = v(G.z0), z1 = v(G.z1) - 1;
    const deck = gy(G.x1, (G.z0 + G.z1) / 2) + 1; // a step above the plateau lawn
    // the east end rests on a stone sill on the lawn; nothing else touches the
    // ground but three iron stilts down the bank
    b.tag = 0;
    for (let x = x0; x <= x1; x++) for (let z = z0 - 1; z <= z1 + 1; z++) for (let y = deck - 2; y <= deck + 30; y++) {
      const m = b.get(x, y, z);
      if (m !== 0 && (y >= deck || x < x1 - 1)) b.set(x, y, z, 0);
    }
    // The sill stands on a levelled bed with a drain on both sides, so it
    // touches the ground only from below. (Structure analysis treats any part
    // pressed into the ground sideways as braced and never overturns it; an
    // embedded sill kept the whole house up as a cantilever after the stilts
    // were cut.)
    const bed = deck - 3;
    for (let x = x1 - 3; x <= x1 + 3; x++) for (let z = z0 - 2; z <= z1 + 2; z++) {
      for (let y = bed + 1; y <= deck - 1; y++) b.set(x, y, z, 0);
      for (let y = t.topY(x, z) + 1; y <= bed; y++) b.set(x, y, z, y === bed ? M.GRASS : M.DIRT);
    }
    for (let z = z0; z <= z1; z++) b.box(x1 - 1, bed + 1, z, x1, deck - 1, z, M.STONE_DARK);
    b.tag = TAG.hole(13);
    // the terrace: timber deck on iron girders
    for (let x = x0; x <= x1; x++) for (let z = z0; z <= z1; z++) b.set(x, deck, z, (x + z) % 5 === 0 ? M.WOOD_DARK : M.WOOD);
    const sx = v(G.x0 + 3);
    for (const zz of [z0 + 2, Math.round((z0 + z1) / 2), z1 - 2]) b.box(x0, deck - 1, zz - 1, x1 - 2, deck - 1, zz, M.RUST);
    b.box(sx, deck - 1, z0, sx + 1, deck - 1, z1, M.RUST);
    for (const zz of [z0 + 2, Math.round((z0 + z1) / 2), z1 - 2]) {
      const ground = Math.min(t.topY(sx, zz - 1), t.topY(sx + 1, zz));
      b.box(sx, ground + 1, zz - 1, sx + 1, deck - 2, zz, M.RUST);
      b.line(sx + 0.5, deck - 2, zz - 0.5, sx + 0.5 + 4, deck - 2, zz - 0.5, M.RUST);
    }
    // glasshouse: white iron frame, glass walls, a barrel-vault roof
    const H = 14;
    const gx0 = x0 + 2, gx1 = x1 - 2, gz0 = z0 + 2, gz1 = z1 - 2;
    for (let y = deck + 1; y <= deck + H; y++) {
      for (let x = gx0; x <= gx1; x++) for (const z of [gz0, gz1]) b.set(x, y, z, (x - gx0) % 6 === 0 || y === deck + 1 || y === deck + H ? M.STEEL_W : M.GLASS);
      for (let z = gz0; z <= gz1; z++) for (const x of [gx0, gx1]) b.set(x, y, z, (z - gz0) % 6 === 0 || y === deck + 1 || y === deck + H ? M.STEEL_W : M.GLASS);
    }
    for (let x = gx0; x <= gx1; x++) { b.set(x, deck + H + 1, gz0, M.STEEL_W); b.set(x, deck + H + 1, gz1, M.STEEL_W); } // eaves gutters
    // doors to the lawn (east)
    b.box(gx1, deck + 2, Math.floor((gz0 + gz1) / 2) - 2, gx1, deck + 9, Math.floor((gz0 + gz1) / 2) + 1, 0);
    const span = gz1 - gz0, rz = span / 2, zm = (gz0 + gz1) / 2;
    const vh = (z: number) => z < gz0 || z > gz1 ? 0 : Math.round(Math.sqrt(Math.max(0, 1 - ((z - zm) / rz) ** 2)) * 9);
    for (let x = gx0; x <= gx1; x++) for (let z = gz0; z <= gz1; z++) {
      const hgt = vh(z);
      // the skin steps down to the lower neighbour so every row is face-connected
      const low = Math.min(hgt, vh(z - 1), vh(z + 1));
      const rib = (x - gx0) % 6 === 0 || z === gz0 || z === gz1 || (z - gz0) % 8 === 0;
      for (let y = deck + H + 1; y <= deck + H + hgt; y++) {
        const skin = y - deck - H >= low || x === gx0 || x === gx1;
        if (!skin) continue;
        b.set(x, y, z, rib || x === gx0 || x === gx1 ? M.STEEL_W : M.GLASS);
      }
    }
    // a lantern on the ridge with a weather vane
    const mx = Math.floor((gx0 + gx1) / 2), mz = Math.floor(zm);
    b.box(mx - 3, deck + H + 10, mz - 3, mx + 3, deck + H + 13, mz + 3, M.GLASS);
    b.box(mx - 3, deck + H + 14, mz - 3, mx + 3, deck + H + 14, mz + 3, M.COPPER);
    b.box(mx, deck + H + 15, mz, mx, deck + H + 19, mz, M.BRASS);
    // palms and beds inside
    b.tag = 0;
    for (const [px, pz] of [[gx0 + 7, gz0 + 7], [gx1 - 7, gz1 - 8], [gx0 + 9, gz1 - 7]]) {
      b.box(px - 2, deck + 1, pz - 2, px + 2, deck + 2, pz + 2, M.TILE);
      b.box(px - 1, deck + 3, pz - 1, px + 1, deck + 3, pz + 1, M.HEDGE);
    }
    b.tag = TAG.hole(13);
    for (const [px, pz] of [[gx0 + 7, gz0 + 7], [gx1 - 7, gz1 - 8], [gx0 + 9, gz1 - 7]]) {
      b.box(px, deck + 4, pz, px, deck + 12, pz, M.WOOD_DARK);
      for (const [dx, dz] of [[1, 0], [-1, 0], [0, 1], [0, -1], [1, 1], [-1, -1]]) b.line(px, deck + 12, pz, px + dx * 3, deck + 10, pz + dz * 3, M.PALM);
    }
    b.tag = 0;
    holes.push({
      n: 13, name: 'The Winter Garden', district: 'Kirkvell', par: 3, targetTag: 13,
      intro: 'Kirkvell\'s glasshouse was built out over the bank in 1891 for the sea view, on three iron stilts that have not been painted since. It goes over the edge and down the bank. The church is twenty paces away: not a pane of it.',
      tip: 'The east end only rests on a stone sill. The west end stands on three iron stilts down the bank. Take all three and the whole house goes over the edge, away from the church.',
      protect: [{ tag: TAG.extra(2), name: 'Kirkvell Church' }],
      green: { x0: 18, z0: 98, x1: G.x1 - 3, z1: 124, label: 'The bank below the lawn, down to the shore' },
      greenNeed: 0.5, downAt: 0.3,
      region: regionAround(16, 92, 56, 126, 4, 34),
      tee: [G.x1 + 4, (G.z0 + G.z1) / 2 + 3], teeYaw: Math.PI / 2,
      cam: { pos: [20, 22, 128], look: [38, 14, 110] },
      marker: [(G.x0 + G.x1) / 2, 30, (G.z0 + G.z1) / 2],
    });
  }

  // ------------------------------------------------------------- 14 the pylon
  {
    const pylon = (px: number, pz: number, tag: number) => {
      const xc = v(px), zc = v(pz), g = gy(px, pz);
      b.tag = 0;
      for (const [dx, dz] of [[-8, -8], [7, -8], [-8, 7], [7, 7]]) { b.box(xc + dx - 1, g - 2, zc + dz - 1, xc + dx + 1, g, zc + dz + 1, M.CONCRETE); b.footing(xc + dx, g - 3, zc + dz, M.CONCRETE); }
      b.tag = tag;
      const Hh = 72;
      const legAt = (y: number) => 8 - (y / Hh) * 5.5; // half-width in voxels
      const corners = (y: number): [number, number][] => { const h = legAt(y); return [[-h, -h], [h - 1, -h], [-h, h - 1], [h - 1, h - 1]]; };
      // legs
      for (const k of [0, 1, 2, 3]) {
        const [ax, az] = corners(0)[k], [cx2, cz2] = corners(Hh)[k];
        b.line(xc + ax + 0.5, g + 1, zc + az + 0.5, xc + cx2 + 0.5, g + Hh, zc + cz2 + 0.5, M.STEEL);
      }
      // horizontal girts and cross bracing on each face, panel by panel
      const levels = [1, 14, 28, 42, 56, Hh];
      for (let i = 0; i + 1 < levels.length; i++) {
        const ya = g + levels[i], yb = g + levels[i + 1];
        const A = corners(levels[i]), B = corners(levels[i + 1]);
        for (const [p, q] of [[0, 1], [2, 3], [0, 2], [1, 3]]) {
          b.line(xc + B[p][0] + 0.5, yb, zc + B[p][1] + 0.5, xc + B[q][0] + 0.5, yb, zc + B[q][1] + 0.5, M.STEEL);
          b.line(xc + A[p][0] + 0.5, ya, zc + A[p][1] + 0.5, xc + B[q][0] + 0.5, yb, zc + B[q][1] + 0.5, M.STEEL);
          b.line(xc + A[q][0] + 0.5, ya, zc + A[q][1] + 0.5, xc + B[p][0] + 0.5, yb, zc + B[p][1] + 0.5, M.STEEL);
        }
      }
      // cross arms with insulator strings, and a peak
      for (const [y, w] of [[g + 56, 16], [g + Hh, 12]] as [number, number][]) {
        b.box(xc - w, y, zc - 1, xc + w - 1, y, zc, M.STEEL);
        for (const s of [-w, w - 1]) { b.box(xc + s, y - 4, zc - 1, xc + s, y - 1, zc - 1, M.PAINT_W); b.set(xc + s, y - 5, zc - 1, M.BLACK); }
      }
      b.line(xc - 2.5, g + Hh, zc - 0.5, xc - 0.5, g + Hh + 8, zc - 0.5, M.STEEL);
      b.line(xc + 1.5, g + Hh, zc - 0.5, xc - 0.5, g + Hh + 8, zc - 0.5, M.STEEL);
      b.tag = 0;
    };
    const [px, pz] = BACK.pylon;
    pylon(px, pz, TAG.hole(14));
    BACK.pylonsOther.forEach(([x, z], i) => pylon(x, z, TAG.extra(3 + i)));
    holes.push({
      n: 14, name: 'The Pylon', district: 'Hollin Meadows', par: 2, targetTag: 14,
      intro: 'The island\'s cable went underground last spring and the old line has no wires left to carry. The middle pylon is first. Lay it in the south wheat field, square between its neighbours.',
      tip: 'Four legs, and the lattice is only as strong as them. Cut the two legs on the side you want it to fall.',
      protect: [{ tag: TAG.extra(3), name: 'West pylon' }, { tag: TAG.extra(4), name: 'East pylon' }, { tag: TAG.protect(5), name: 'Hollin farmhouse' }],
      green: { x0: 110, z0: 96, x1: 134, z1: 116, label: 'South wheat field' },
      greenNeed: 0.5, downAt: 0.3,
      region: regionAround(96, 72, 152, 120, 6, 40),
      tee: [px + 10, pz - 8], teeYaw: Math.PI * 0.75,
      cam: { pos: [px + 24, 20, pz + 18], look: [px - 2, 14, pz + 6] },
      marker: [px, 36, pz],
    });
  }

  // ------------------------------------------------------------ 15 the hopper
  {
    const [hx, hz] = BACK.hopper;
    const xc = v(hx), zc = v(hz);
    b.tag = TAG.hole(15);
    // A loading bin cantilevered out north over the pit edge. Two timber
    // front legs carry it; two steel back legs hold its tail down. Lose the
    // back legs and the load takes it over the front legs into the pit.
    // The front legs stand back under the tail (about 1.4 m behind the load's
    // centre of mass) so the bin goes over them instead of coming to rest on
    // them, and 2.5 m from the back legs so a ram cannot take them too. At
    // 1.9 m the steel could not hold the tail down (it tipped at generation).
    const legs: [number, number, number][] = [[-12, -1, M.WOOD_DARK], [9, -1, M.WOOD_DARK], [-12, 10, M.STEEL], [9, 10, M.STEEL]];
    const BX0 = -11, BX1 = 10, BZ0 = -22, BZ1 = 9;
    // The truck's run-up: a gravel apron level with the back legs for 8 m,
    // then a 21 m ramp up to the haul road. Without it the ground steps a
    // metre just short of the legs and a truck at ramming speed takes off and
    // meets the deck instead of the legs. The sides are cut into the slope.
    {
      let ay = 1e9;
      for (const [dx, dz] of [[-12, 10], [9, 10]]) for (let a = 0; a < 3; a++) for (let c = 0; c < 3; c++) ay = Math.min(ay, t.topY(xc + dx + a, zc + dz + c));
      runUp(b, t, xc - 22, xc + 19, zc + 13, zc + 44, zc + 128, ay);
      b.tag = TAG.hole(15);
    }
    const binY = Math.max(...legs.map(([dx, dz]) => t.topY(xc + dx + 1, zc + dz + 1))) + 18;
    for (const [dx, dz, m] of legs) {
      let bot = 1e9;
      for (let a = 0; a < 3; a++) for (let c = 0; c < 3; c++) bot = Math.min(bot, t.topY(xc + dx + a, zc + dz + c));
      b.box(xc + dx, bot + 1, zc + dz, xc + dx + 2, binY - 1, zc + dz + 2, m);
    }
    // girts and knee braces between the legs
    for (const [a, c] of [[0, 1], [2, 3], [0, 2], [1, 3]] as const) {
      const [ax, az] = legs[a], [cx2, cz2] = legs[c];
      b.line(xc + ax + 1.5, binY - 9, zc + az + 1.5, xc + cx2 + 1.5, binY - 9, zc + cz2 + 1.5, M.WOOD);
      b.line(xc + ax + 1.5, binY - 1, zc + az + 1.5, xc + ax + (cx2 - ax) * 0.35 + 1.5, binY - 7, zc + az + (cz2 - az) * 0.35 + 1.5, M.WOOD);
      b.line(xc + cx2 + 1.5, binY - 1, zc + cz2 + 1.5, xc + cx2 + (ax - cx2) * 0.35 + 1.5, binY - 7, zc + cz2 + (az - cz2) * 0.35 + 1.5, M.WOOD);
    }
    // the deck: timber planks on steel edge beams, over the legs and out over the pit
    for (let x = -12; x <= 11; x++) for (let z = BZ0 - 1; z <= 12; z++) {
      const edge = x === -12 || x === 11 || z === BZ0 - 1 || z === 12 || (z >= -3 && z <= -1) || (z >= 10 && z <= 12);
      b.set(xc + x, binY, zc + z, edge ? M.RUST : M.WOOD_DARK);
    }
    // the bin and its load of stone
    for (let y = binY + 1; y <= binY + 8; y++) for (let x = BX0; x <= BX1; x++) for (let z = BZ0; z <= BZ1; z++) {
      const shell = x === BX0 || x === BX1 || z === BZ0 || z === BZ1;
      if (shell) b.set(xc + x, y, zc + z, y === binY + 8 ? M.STEEL_YELLOW : (hash2(x, y, z) < 0.3 ? M.RUST : M.SHEET));
      else if (y <= binY + 3 || (y === binY + 4 && hash2(x, z, 7) < 0.6)) b.set(xc + x, y, zc + z, hash2(x, z, y) < 0.5 ? M.STONE_DARK : M.STONE);
    }
    // chute down toward the pit floor, and a sign on the back
    b.line(xc - 1, binY + 2, zc + BZ0, xc - 1, binY - 3, zc + BZ0 - 6, M.RUST, 2);
    b.box(xc - 6, binY + 9, zc + BZ1, xc + 5, binY + 11, zc + BZ1, M.PAINT_W);
    b.tag = 0;
    holes.push({
      n: 15, name: 'The Hopper', district: 'Quarry', par: 2, targetTag: 15,
      intro: 'A ram hole: the works truck is a club here, and every run you make at the hopper at ramming speed counts as a stroke. The loading bin hangs out over the pit on two timber legs, and two steel back legs hold its tail down. Put the lot into the pit.',
      tip: 'Ram the two steel back legs from the road side. 18 km/h counts as a stroke, but only 27 km/h and up hits with the truck\'s full weight: come down the apron flat out. With its tail free the load takes the bin over the front legs.',
      protect: [],
      green: { x0: 178, z0: 30, x1: 206, z1: 56, yMax: 13, label: 'The quarry pit' },
      greenNeed: 0.5, downAt: 0.3,
      region: regionAround(176, 30, 208, 70, 4, 30),
      tee: [hx - 9, hz + 9], teeYaw: -Math.PI * 0.25,
      cam: { pos: [193, 19, 23], look: [193, 13, 47] }, // firing camera: tools/cam-check.ts
      marker: [hx, 26, hz],
      vehicleHint: 'The works truck waits at the gravel yard by the haul road.',
      ram: 'truck', truckAt: [hx - 5, hz + 21, 0],
    });
  }

  // --------------------------------------------------------------- 16 the barn
  {
    const B = BACK.barn;
    const x0 = v(B.x0), x1 = v(B.x1) - 1, z0 = v(B.z0), z1 = v(B.z1) - 1;
    const g = Math.max(gy(B.x0, B.z0), gy(B.x1, B.z0), gy(B.x0, B.z1), gy(B.x1, B.z1));
    b.tag = 0;
    b.box(x0 - 1, g - 1, z0 - 1, x1 + 1, g - 1, z1 + 1, M.CONCRETE_OLD);
    for (let x = x0 - 1; x <= x1 + 1; x++) for (let z = z0 - 1; z <= z1 + 1; z++) b.footing(x, g - 2, z, M.DIRT);
    // the yard south of the open side, level with the floor: the truck's run-up
    runUp(b, t, x0 - 6, x1 + 6, z1 + 2, z1 + 10, z1 + 48, g - 1);
    b.tag = TAG.hole(16);
    // a Dutch barn: open sides, posts in two rows, a curved tin roof
    const postsX = [x0, Math.round((x0 + x1 - 1) / 2), x1 - 1];
    const H = 20;
    for (const px of postsX) for (const pz of [z0, z1 - 1]) b.box(px, g, pz, px + 1, g + H, pz + 1, M.WOOD_DARK);
    for (const pz of [z0, z1 - 1]) b.box(x0, g + H + 1, pz, x1, g + H + 2, pz + 1, M.WOOD_DARK); // eaves beams
    for (const px of postsX) b.box(px, g + H + 1, z0, px + 1, g + H + 1, z1, M.WOOD_DARK); // tie beams
    const D = z1 - z0 + 1, rz = D / 2 + 2, zm = (z0 + z1) / 2;
    const rh = (z: number) => Math.round(Math.sqrt(Math.max(0, 1 - ((z - zm) / rz) ** 2)) * 10);
    for (let z = z0 - 2; z <= z1 + 2; z++) {
      const h = rh(z);
      const low = Math.min(h, rh(z - 1), rh(z + 1), z === z0 - 2 || z === z1 + 2 ? 0 : 99);
      for (let x = x0 - 2; x <= x1 + 2; x++) for (let y = g + H + 3 + low; y <= g + H + 3 + h; y++)
        b.set(x, y, z, (x - x0) % 5 === 0 ? M.RUST : M.SHEET_GREEN);
    }
    // rafters under the roof skin over the tie beams
    for (const px of postsX) for (let z = z0; z <= z1; z++) for (let y = g + H + 2; y < g + H + 3 + rh(z); y++) b.set(px, y, z, M.WOOD_DARK);
    // boarded north side, half height
    for (let x = x0; x <= x1; x++) for (let y = g + 8; y <= g + H; y++) b.set(x, y, z0 - 1, (x % 3) ? M.PAINT_R : M.WOOD_DARK);
    // hay stacked in the north bay (loose load on the floor)
    b.tag = 0;
    for (let x = x0 + 3; x <= x1 - 3; x += 7) for (let k = 0; k < 3; k++) b.box(x, g + k * 3, z0 + 3, x + 5, g + k * 3 + 2, z0 + 12, M.THATCH);
    holes.push({
      n: 16, name: 'The Hay Barn', district: 'Hollin Meadows', par: 3, targetTag: 16,
      intro: 'Another ram hole. Hollin\'s old Dutch barn is coming down for a new one, and the truck counts as a club. The south side is open: drive in, take the posts and get out from under it. The farmhouse is close: keep it whole.',
      tip: 'The tin roof rests on two rows of three posts. Lose a row and the other cannot hold it up alone. Ram the three south posts.',
      protect: [{ tag: TAG.protect(5), name: 'Hollin farmhouse' }],
      green: { x0: B.x0 - 4, z0: B.z0 - 4, x1: B.x1 + 6, z1: B.z1 + 4, label: 'The barn floor and the yard' },
      greenNeed: 0.6, downAt: 0.3,
      region: regionAround(B.x0 - 14, B.z0 - 10, B.x1 + 12, B.z1 + 12, 8, 32),
      tee: [B.x1 + 5, B.z1 + 6], teeYaw: -Math.PI * 0.75,
      cam: { pos: [B.x1 + 16, 18, B.z1 + 14], look: [(B.x0 + B.x1) / 2, 15, (B.z0 + B.z1) / 2] },
      marker: [(B.x0 + B.x1) / 2, 28, (B.z0 + B.z1) / 2],
      vehicleHint: 'Bring the works truck from the quarry, or take the one waiting in the yard.',
      ram: 'truck', truckAt: [B.x1, B.z1 + 10, 0],
    });
  }

  // ---------------------------------------------------------- 17 strand pier
  // The winter storm took the middle of the pier: the walkway from the beach
  // stops two metres short of the pier head, which stands alone on four piles.
  {
    const P = BACK.pier;
    const zc = v(P.z);
    const deck = v(SEA + 2.25);
    const px0 = v(P.x0), gap0 = v(P.x1 - 13), head0 = v(P.x1 - 11), px1 = v(P.x1) - 1;
    const plank = (x: number, z: number, dz: number) => b.set(x, deck, z, dz % 4 === 0 ? M.WOOD_DARK : M.WOOD_PALE);
    // walkway (untagged): piles every 3 m, railings
    b.tag = 0;
    for (let x = px0; x < gap0; x++) {
      for (let dz = -6; dz < 6; dz++) { const z = zc + dz; if (t.topY(x, z) < deck) plank(x, z, dz); }
      if (x % 2 === 0 || x === gap0 - 1) { b.set(x, deck + 1, zc - 6, M.PAINT_W); b.set(x, deck + 1, zc + 5, M.PAINT_W); }
      b.set(x, deck + 2, zc - 6, M.PAINT_W); b.set(x, deck + 2, zc + 5, M.PAINT_W);
      if ((x - px0) % 12 === 6) for (const dz of [-6, 4]) {
        const z = zc + dz, bot = t.topY(x, z);
        if (bot >= deck - 1) continue;
        b.box(x, bot + 1, z, x + 1, deck - 1, z + 1, M.WOOD_DARK);
      }
    }
    // broken planks hanging into the gap
    for (const dz of [-4, -1, 2]) b.line(gap0 - 0.5, deck, zc + dz + 0.5, gap0 + 2.5, deck - 3, zc + dz + 0.5, M.WOOD_PALE);
    b.box(gap0, deck + 1, zc - 6, gap0 + 1, deck + 3, zc - 6, M.PAINT_R); // barrier
    b.box(gap0, deck + 1, zc + 5, gap0 + 1, deck + 3, zc + 5, M.PAINT_R);
    b.box(gap0 - 1, deck + 3, zc - 6, gap0 - 1, deck + 3, zc + 5, M.PAINT_R);
    // the pier head: deck on girders over four piles
    b.tag = TAG.hole(17);
    const hz = 15;
    for (let x = head0; x <= px1; x++) for (let dz = -hz; dz < hz; dz++) plank(x, zc + dz, dz);
    const pileX = [head0 + 6, px1 - 7], pileZ = [zc - 9, zc + 8];
    for (const zz of pileZ) b.box(head0, deck - 1, zz, px1, deck - 1, zz + 1, M.WOOD_DARK);
    for (const xx of pileX) b.box(xx, deck - 1, zc - hz, xx + 1, deck - 1, zc + hz - 1, M.WOOD_DARK);
    for (const xx of pileX) for (const zz of pileZ) {
      const bot = Math.min(t.topY(xx, zz), t.topY(xx + 1, zz + 1));
      b.box(xx - 1, bot + 1, zz - 1, xx + 2, deck - 2, zz + 2, M.WOOD_DARK);
    }
    // the pavilion: an octagon of white boards and windows, a green dome
    const cx = Math.round((head0 + px1) / 2), R = 12, Hh = 14;
    const oct = (x: number, z: number, r: number) => { const ax = Math.abs(x), az = Math.abs(z); return Math.max(ax, az, (ax + az) * 0.72) <= r; };
    for (let y = deck + 1; y <= deck + Hh; y++) for (let x = -R; x <= R; x++) for (let z = -R; z <= R; z++) {
      if (!oct(x + 0.5, z + 0.5, R) || oct(x + 0.5, z + 0.5, R - 1)) continue;
      const win = y >= deck + 4 && y <= deck + 10 && (Math.abs(x) % 6 > 1 && Math.abs(z) % 6 > 1);
      const door = x < -R + 2 && Math.abs(z) <= 2 && y <= deck + 9;
      b.set(cx + x, y, zc + z, door ? 0 : win ? M.GLASS : (y === deck + Hh ? M.PAINT_W : (y % 4 === 0 ? M.PAINT_W : M.HULL_W)));
    }
    const dr = (k: number) => (R + 1) * Math.cos((Math.min(10, k) / 10) * Math.PI / 2);
    for (let k = 0; k <= 10; k++) {
      // each ring reaches in to the next one's edge so the dome is one shell
      const r = dr(k), rin = Math.min(r - 1.6, dr(k + 1) - 1);
      for (let x = -R - 1; x <= R + 1; x++) for (let z = -R - 1; z <= R + 1; z++)
        if (oct(x + 0.5, z + 0.5, r) && !oct(x + 0.5, z + 0.5, rin)) b.set(cx + x, deck + Hh + 1 + k, zc + z, k === 0 ? M.PAINT_W : M.COPPER);
    }
    b.box(cx, deck + Hh + 10, zc, cx, deck + Hh + 17, zc, M.BRASS);
    b.box(cx + 1, deck + Hh + 15, zc, cx + 4, deck + Hh + 17, zc, M.AWNING_R); // pennant
    for (const [dx, dz] of [[-14, -14], [-14, 13], [13, -14], [13, 13]]) if (cx + dx >= head0 && cx + dx <= px1) { b.box(cx + dx, deck + 1, zc + dz, cx + dx, deck + 6, zc + dz, M.STEEL); b.set(cx + dx, deck + 7, zc + dz, M.LAMP); }
    b.tag = 0;
    const mx = (P.x1 - 11 + P.x1) / 2;
    holes.push({
      n: 17, name: 'Strand Pier', district: 'Coral Strand', par: 2, targetTag: 17,
      intro: 'The winter storm took the middle of the pier, and the pavilion at its head has stood alone since, on four piles. It goes into the sea. The lifeguard tower up the beach has the summer ahead of it.',
      tip: 'Four piles, two a side. Cut the north pair down at the waterline and it goes over into the sea. Cut them high and it can sit down on the stumps and break up on the pier. Jump the gap from the walkway.',
      protect: [{ tag: TAG.extra(5), name: 'Lifeguard tower' }],
      green: { x0: 222, z0: 84, x1: 240, z1: 116, water: true, label: 'The sea round the pier head' },
      greenNeed: 0.5, downAt: 0.3,
      region: regionAround(206, 84, 240, 118, 2, 26),
      tee: [217.5, 81.5], teeYaw: -Math.PI * 0.79, // on the strand, off the green (tee audit)
      cam: { pos: [208, 25, 95], look: [232, 11, 100] }, // firing camera: tools/cam-check.ts
      marker: [mx, 20, P.z],
    });
  }

  // ----------------------------------------------------------- 18 the clubhouse
  // The course ends where it began: hole 1's boathouse stood on six stilts, the
  // clubhouse stands on eight stone piers. Its clubroom is one storey over an
  // open loggia; the flagpole a metre off the east end is protected.
  {
    const x0 = v(95), x1 = x0 + 33, z0 = v(148.5), z1 = z0 + 27;
    let base = -1;
    for (let z = 148; z <= 156; z++) for (let x = 95; x <= 104; x++) base = Math.max(base, gy(x, z));
    // clear the site, lay an untagged stone plinth with a step all round
    b.tag = 0;
    for (let x = x0 - 3; x <= x1 + 3; x++) for (let z = z0 - 3; z <= z1 + 5; z++) for (let y = base; y <= base + 64; y++) b.set(x, y, z, 0);
    for (let x = x0 - 2; x <= x1 + 2; x++) for (let z = z0 - 2; z <= z1 + 2; z++) {
      const edge = x < x0 - 1 || x > x1 + 1 || z < z0 - 1 || z > z1 + 1;
      if (edge) { if (t.topY(x, z) < base - 1) b.footing(x, base - 1, z, M.STONE_DARK); continue; }
      b.set(x, base, z, (x + z) % 2 === 0 ? M.STONE_DARK : M.STONE);
      b.footing(x, base - 1, z, M.STONE_DARK);
    }
    b.tag = TAG.hole(18);
    // the loggia: two rows of four 3x3 piers, arches between them
    const pierX = [x0, x0 + 10, x1 - 12, x1 - 2];
    const pierZ = [z0, z1 - 2];
    const F = base + 12; // clubroom floor
    for (const px of pierX) for (const pz of pierZ) b.box(px, base + 1, pz, px + 2, F - 1, pz + 2, M.STONE);
    // lintels and arch shoulders round the perimeter
    for (const [za, zb] of [[z0, z0 + 2], [z1 - 2, z1]]) {
      b.box(x0, F - 1, za, x1, F - 1, zb, M.STONE);
      for (let i = 0; i + 1 < pierX.length; i++) {
        const a0 = pierX[i] + 3, a1 = pierX[i + 1] - 1;
        b.box(a0, F - 2, za, a0 + 1, F - 2, zb, M.STONE); b.box(a1 - 1, F - 2, za, a1, F - 2, zb, M.STONE);
        b.box(a0, F - 3, za, a0, F - 3, zb, M.STONE); b.box(a1, F - 3, za, a1, F - 3, zb, M.STONE);
      }
    }
    for (const xa of [x0, x1 - 2]) {
      b.box(xa, F - 1, z0, xa + 2, F - 1, z1, M.STONE);
      b.box(xa, F - 2, z0 + 3, xa + 2, F - 2, z0 + 4, M.STONE); b.box(xa, F - 2, z1 - 4, xa + 2, F - 2, z1 - 3, M.STONE);
      b.box(xa, F - 3, z0 + 3, xa + 2, F - 3, z0 + 3, M.STONE); b.box(xa, F - 3, z1 - 3, xa + 2, F - 3, z1 - 3, M.STONE);
    }
    // clubroom: floor, painted walls, the long-room glazing facing the water
    b.box(x0, F, z0, x1, F, z1, M.WOOD_DARK);
    b.box(x0 - 1, F, z0 - 1, x1 + 1, F, z0 - 1, M.STONE); b.box(x0 - 1, F, z1 + 1, x1 + 1, F, z1 + 1, M.STONE);
    b.box(x0 - 1, F, z0, x0 - 1, F, z1, M.STONE); b.box(x1 + 1, F, z0, x1 + 1, F, z1, M.STONE);
    const WH = 12, top = F + WH;
    b.box(x0, F + 1, z0, x1, top, z0, M.PAINT_W); b.box(x0, F + 1, z1, x1, top, z1, M.PAINT_W);
    b.box(x0, F + 1, z0, x0, top, z1, M.PAINT_W); b.box(x1, F + 1, z0, x1, top, z1, M.PAINT_W);
    for (const [ux, uz] of [[x0, z0], [x1, z0], [x0, z1], [x1, z1]]) b.box(ux, F + 1, uz, ux, top, uz, M.WOOD_DARK);
    // north: sash windows; south: the long room, glass between posts
    for (let x = x0 + 3; x + 2 < x1 - 1; x += 7) { b.box(x, F + 3, z0, x + 2, F + 8, z0, M.GLASS); b.box(x - 1, F + 2, z0 - 1, x + 3, F + 2, z0 - 1, M.WOOD_DARK); }
    for (let x = x0 + 2; x <= x1 - 2; x++) if ((x - x0) % 5 !== 1) b.box(x, F + 2, z1, x, F + 9, z1, M.GLASS);
    for (const zc of [z0 + 6, z1 - 9]) { b.box(x0, F + 3, zc, x0, F + 8, zc + 3, M.GLASS); b.box(x1, F + 3, zc, x1, F + 8, zc + 3, M.GLASS); }
    // ceiling and a hipped green roof, two layers thick so every course is face-connected
    b.box(x0 + 1, top, z0 + 1, x1 - 1, top, z1 - 1, M.WOOD);
    const R0 = top + 1;
    let k = 0;
    for (; ; k++) {
      const ax = x0 - 1 + k, bx = x1 + 1 - k, az = z0 - 1 + k, bz = z1 + 1 - k;
      if (az + 1 >= bz - 1) { b.box(ax, R0 + k, az, bx, R0 + k, bz, M.SHEET_GREEN); break; }
      for (let x = ax; x <= bx; x++) for (let z = az; z <= bz; z++) {
        const d = Math.min(x - ax, bx - x, z - az, bz - z);
        if (d <= 1) b.set(x, R0 + k, z, M.SHEET_GREEN);
      }
    }
    const roofTop = R0 + k;
    // clock cupola on the ridge
    const cx0 = x0 + 14, cz0 = z0 + 11;
    b.box(cx0, roofTop + 1, cz0, cx0 + 5, roofTop + 8, cz0 + 5, M.PAINT_W);
    b.box(cx0 + 1, roofTop + 1, cz0 + 1, cx0 + 4, roofTop + 8, cz0 + 4, 0);
    b.box(cx0 + 1, roofTop + 1, cz0 + 1, cx0 + 4, roofTop + 1, cz0 + 4, M.WOOD);
    for (const [fx, fz, ox, oz] of [[cx0 + 1, cz0 - 1, 1, 0], [cx0 + 1, cz0 + 6, 1, 0], [cx0 - 1, cz0 + 1, 0, 1], [cx0 + 6, cz0 + 1, 0, 1]]) {
      for (let i = 0; i < 4; i++) for (let j = 0; j < 4; j++) {
        const edge = i === 0 || i === 3 || j === 0 || j === 3;
        b.set(fx + ox * i, roofTop + 3 + j, fz + oz * i, edge ? M.BRASS : M.PAINT_W);
      }
      b.set(fx + ox * 1, roofTop + 4, fz + oz * 1, M.BLACK); b.set(fx + ox * 1, roofTop + 5, fz + oz * 1, M.BLACK); b.set(fx + ox * 2, roofTop + 5, fz + oz * 2, M.BLACK);
    }
    for (let j = 0; j < 3; j++) b.box(cx0 - 1 + j, roofTop + 9 + j, cz0 - 1 + j, cx0 + 6 - j, roofTop + 9 + j, cz0 + 6 - j, M.SHEET_GREEN);
    b.box(cx0 + 2, roofTop + 12, cz0 + 2, cx0 + 3, roofTop + 15, cz0 + 3, M.BRASS);
    b.box(cx0 + 2, roofTop + 15, cz0 + 2, cx0 + 6, roofTop + 15, cz0 + 2, M.BRASS);
    // the balcony over the water side, and the club crest on the street side
    b.box(x0 + 5, F, z1 + 2, x1 - 5, F, z1 + 4, M.WOOD_PALE);
    for (let x = x0 + 5; x <= x1 - 5; x++) { b.set(x, F + 3, z1 + 4, M.PAINT_W); if ((x - x0) % 2 === 1) b.box(x, F + 1, z1 + 4, x, F + 2, z1 + 4, M.PAINT_W); }
    b.box(x0 + 5, F + 1, z1 + 2, x0 + 5, F + 3, z1 + 3, M.PAINT_W); b.box(x1 - 5, F + 1, z1 + 2, x1 - 5, F + 3, z1 + 3, M.PAINT_W);
    b.box(x0 + 14, F + 9, z0 - 1, x0 + 19, F + 11, z0 - 1, M.SHEET_GREEN);
    b.box(x0 + 15, F + 10, z0 - 2, x0 + 18, F + 10, z0 - 2, M.BRASS);
    // under the loggia: tables and benches (untagged, they stay on the plinth)
    b.tag = 0;
    for (const [tx, tz] of [[x0 + 6, z0 + 8], [x0 + 16, z0 + 8], [x0 + 26, z0 + 8], [x0 + 6, z1 - 10], [x0 + 16, z1 - 10], [x0 + 26, z1 - 10]]) {
      b.set(tx + 1, base + 1, tz + 1, M.WOOD_DARK); b.box(tx, base + 2, tz, tx + 2, base + 2, tz + 2, M.WOOD_PALE);
      b.box(tx, base + 1, tz - 2, tx + 2, base + 1, tz - 2, M.WOOD_DARK); b.box(tx, base + 1, tz + 4, tx + 2, base + 1, tz + 4, M.WOOD_DARK);
    }
    holes.push({
      n: 18, name: 'The Clubhouse', district: 'Saltmouth Harbour', par: 4, targetTag: 18,
      intro: 'The last hole, and the course ends where it began. The boathouse stood on six stilts; the clubhouse stands on eight stone piers. The committee condemned its own clubroom. Put it on the lawn, not in the harbour. The flag stays flying: club rules.',
      tip: 'Two rows of four piers. Take the two west piers of each row and the clubroom tips west onto the lawn. The flagpole is a metre off the east end.',
      protect: [{ tag: TAG.extra(6), name: 'Club flagpole' }],
      green: { x0: 84, z0: 140, x1: 106, z1: 160, label: 'The club lawn and its own footprint' },
      greenNeed: 0.6, downAt: 0.3,
      region: regionAround(82, 134, 118, 166, 6, 34),
      tee: [76.5, 148], teeYaw: -Math.PI * 0.56, // west of the lawn it tips onto (tee audit)
      cam: { pos: [84, 18, 138], look: [99, 13, 152] },
      marker: [99, 30, 152],
    });
  }

  // a few pines around the new sites so they read as places, not plots
  let s = 3100;
  for (const [x, z] of [[34, 98], [36, 124], [58, 178], [80, 160], [116, 100], [132, 88]] as V2[]) {
    if (t.heightAt(x, z) < SEA + 0.5) continue;
    pineTree(b, v(x), gy(x, z), v(z), s++, 0.8);
  }
  void VS;
  return holes;
}
