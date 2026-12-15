// Keystone Isle master plan. All coordinates are world metres:
// x grows east, z grows south, y is height. Sea level is 8 m.

export const WORLD_W = 240; // metres east-west
export const WORLD_D = 216; // metres north-south
export const WORLD_H = 56;
export const SEA = 8.0;

export type V2 = [number, number];

/** Coastline, clockwise from the north-west headland. */
export const COAST: V2[] = [
  [30, 40], [40, 22], [62, 16], [84, 24], [108, 21], [132, 16], [162, 14], [192, 12],
  [214, 22], [225, 44], [221, 70], [227, 94], [229, 118], [223, 142], [214, 162],
  [198, 176], [184, 174], [174, 166], [150, 163], [122, 163], [100, 165], [90, 174],
  [80, 188], [64, 194], [46, 186], [36, 166], [30, 142], [26, 116], [28, 92], [22, 68],
];

export interface Plateau { c: V2; r: number; fall: number; h: number; name: string }

export const PLATEAUS: Plateau[] = [
  { name: 'saltmouth', c: [138, 148], r: 34, fall: 14, h: 9.75 },
  { name: 'meadows', c: [128, 92], r: 34, fall: 24, h: 12.5 },
  { name: 'kirkvell', c: [72, 104], r: 26, fall: 16, h: 17.0 },
  { name: 'gullpoint', c: [50, 46], r: 20, fall: 30, h: 23.0 },
  { name: 'works', c: [170, 56], r: 28, fall: 14, h: 14.0 },
  { name: 'strand', c: [204, 116], r: 22, fall: 8, h: 9.75 },
  { name: 'knoll', c: [118, 64], r: 7, fall: 12, h: 15.5 },
];

export const QUARRY = { c: [192, 44] as V2, r: 17, floor: 9.0, rim: 14.0 };

export const SEA_STACK = { c: [22, 198] as V2, r: 7, h: 17 };

/** Quay line: the harbour's north shore is a straight concrete wall. */
export const QUAY = { z: 162, x0: 100, x1: 172, top: 9.75 };

export interface Road { pts: V2[]; w: number; kind: 'asphalt' | 'cobble' | 'gravel' | 'concrete'; name: string }

export const ROADS: Road[] = [
  { name: 'Harbour Street', kind: 'asphalt', w: 6, pts: [[94, 145], [120, 145], [150, 145], [180, 144]] },
  { name: 'Hill Road', kind: 'asphalt', w: 5, pts: [[104, 145], [104, 134], [96, 126], [86, 121], [78, 116]] },
  { name: 'Kirk Lane', kind: 'cobble', w: 4.5, pts: [[78, 116], [74, 106], [72, 98]] },
  { name: 'Point Road', kind: 'asphalt', w: 4.5, pts: [[66, 92], [60, 80], [54, 66], [50, 54]] },
  { name: 'East Road', kind: 'asphalt', w: 6, pts: [[180, 144], [192, 134], [196, 120], [194, 100], [186, 84], [174, 70]] },
  { name: 'Mill Road', kind: 'asphalt', w: 5, pts: [[174, 70], [152, 76], [130, 84], [108, 94], [90, 100]] },
  { name: 'Quarry Haul', kind: 'gravel', w: 5, pts: [[174, 70], [180, 60], [184, 52]] },
  { name: 'Breakwater', kind: 'concrete', w: 4, pts: [[190, 171], [180, 184], [170, 196]] },
];

/** Signed distance to the coast polygon, positive inland. */
export function coastDistance(x: number, z: number): number {
  let inside = false;
  let best = Infinity;
  const n = COAST.length;
  for (let i = 0, j = n - 1; i < n; j = i++) {
    const [xi, zi] = COAST[i];
    const [xj, zj] = COAST[j];
    if ((zi > z) !== (zj > z) && x < ((xj - xi) * (z - zi)) / (zj - zi) + xi) inside = !inside;
    const ex = xi - xj, ez = zi - zj;
    const t = Math.max(0, Math.min(1, ((x - xj) * ex + (z - zj) * ez) / (ex * ex + ez * ez)));
    const dx = x - (xj + ex * t), dz = z - (zj + ez * t);
    best = Math.min(best, dx * dx + dz * dz);
  }
  const d = Math.sqrt(best);
  return inside ? d : -d;
}

/** distance from point to polyline, with the parameter along it */
export function polylineDistance(pts: V2[], x: number, z: number): { d: number; s: number; seg: number; t: number } {
  let best = Infinity, bs = 0, bseg = 0, bt = 0, acc = 0;
  for (let i = 0; i + 1 < pts.length; i++) {
    const [ax, az] = pts[i], [bx, bz] = pts[i + 1];
    const ex = bx - ax, ez = bz - az;
    const len = Math.hypot(ex, ez);
    const t = Math.max(0, Math.min(1, ((x - ax) * ex + (z - az) * ez) / (len * len)));
    const d = Math.hypot(x - (ax + ex * t), z - (az + ez * t));
    if (d < best) { best = d; bs = acc + t * len; bseg = i; bt = t; }
    acc += len;
  }
  return { d: best, s: bs, seg: bseg, t: bt };
}

export function polylineLength(pts: V2[]): number {
  let L = 0;
  for (let i = 0; i + 1 < pts.length; i++) L += Math.hypot(pts[i + 1][0] - pts[i][0], pts[i + 1][1] - pts[i][1]);
  return L;
}

export function polylinePoint(pts: V2[], s: number): { p: V2; dir: V2 } {
  let acc = 0;
  for (let i = 0; i + 1 < pts.length; i++) {
    const [ax, az] = pts[i], [bx, bz] = pts[i + 1];
    const len = Math.hypot(bx - ax, bz - az);
    if (s <= acc + len || i + 2 === pts.length) {
      const t = Math.max(0, Math.min(1, (s - acc) / len));
      return { p: [ax + (bx - ax) * t, az + (bz - az) * t], dir: [(bx - ax) / len, (bz - az) / len] };
    }
    acc += len;
  }
  return { p: pts[0], dir: [1, 0] };
}

/** Hole and landmark sites (world metres). */
export const SITES = {
  clubhouse: [99, 151] as V2,
  boathouse: [102, 170] as V2,
  westPier: { x: 107, z0: 162, z1: 181 },
  slipway: [94, 168] as V2,
  waterTower: [90, 100] as V2,
  church: [66, 98] as V2,
  plaza: [74, 110] as V2,
  radar: [42, 26.5] as V2,
  bunker: [54, 44] as V2,
  windmill: [118, 63] as V2,
  farm: [134, 76] as V2,
  stack: [156, 44] as V2,
  worksOffice: [146, 56] as V2,
  crusher: [176, 36] as V2,
  conveyor: [180, 37.5] as V2, // 2.5 m north of its first site: clear of the hole-15 hopper it used to land on
  silos: [172, 64] as V2,
  hotel: [196, 110] as V2,
  beachBar: [214, 128] as V2,
  pool: [204, 128] as V2,
  cannery: [163, 166] as V2,
  crane: [171, 168] as V2,
  fishMarket: [144, 152] as V2,
  lighthouse: [168, 198] as V2,
  hut: [26, 200] as V2,
  signal: [18, 196] as V2,
};
