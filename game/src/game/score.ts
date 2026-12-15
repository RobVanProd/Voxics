// Demolition golf scoring. Pure functions over the voxel world and the rigid
// bodies: how much of a target still stands, where its fallen material came
// to rest, and how much of a protected building was lost.

import { VoxelWorld, VS, TAG_RUBBLE } from '../engine/world';
import { Body } from '../engine/rigid';
import { Green, HoleSpec } from './island/holes';
import { SEA } from './island/plan';

/** voxel coordinates (packed x,y,z triples) of every static voxel with this exact tag */
export function collectTagged(w: VoxelWorld, box: [number, number, number, number, number, number], tag: number): Int32Array {
  const out: number[] = [];
  const [x0, y0, z0, x1, y1, z1] = box;
  for (let y = Math.max(0, y0); y <= Math.min(w.ny - 1, y1); y++)
    for (let z = Math.max(0, z0); z <= Math.min(w.nz - 1, z1); z++)
      for (let x = Math.max(0, x0); x <= Math.min(w.nx - 1, x1); x++) {
        if (w.getTag(x, y, z) === tag && w.get(x, y, z) !== 0) out.push(x, y, z);
      }
  return Int32Array.from(out);
}

/** how many of the recorded voxels are still in place with their tag */
export function countStanding(w: VoxelWorld, coords: Int32Array, tag: number): number {
  let n = 0;
  for (let i = 0; i < coords.length; i += 3) {
    const x = coords[i], y = coords[i + 1], z = coords[i + 2];
    if (w.getTag(x, y, z) === tag && w.get(x, y, z) !== 0) n++;
  }
  return n;
}

/** is material centred at (x, y, z) on the green? submerged is the body's wet fraction */
export function inGreen(g: Green, x: number, y: number, z: number, submerged = 0): boolean {
  if (x < g.x0 || x > g.x1 || z < g.z0 || z > g.z1) return false;
  if (g.water && !(submerged > 0.02 || y <= SEA + 0.6)) return false;
  return g.yMax === undefined || y <= g.yMax;
}

export function bodyTagCount(b: Body, tag: number): number {
  if (!b.tags) return b.tag === tag ? b.voxelCount : 0;
  let n = 0;
  for (let i = 0; i < b.grid.length; i++) if (b.grid[i] !== 0 && (b.tags[i] & 0x7f) === tag) n++;
  return n;
}

/** fallen material ledger: live bodies plus bodies already baked into rubble */
export interface Fallen { total: number; onGreen: number; moving: number; maxSpeed: number }

export interface BakedEntry { tag: number; n: number; x: number; y: number; z: number }

export function fallenOf(bodies: Body[], baked: BakedEntry[], tag: number, g: Green): Fallen {
  const f: Fallen = { total: 0, onGreen: 0, moving: 0, maxSpeed: 0 };
  for (const b of bodies) {
    if (b.kinematic) continue;
    const n = bodyTagCount(b, tag);
    if (n === 0) continue;
    f.total += n;
    if (inGreen(g, b.px, b.py, b.pz, b.submerged)) f.onGreen += n;
    const sp = Math.hypot(b.vx, b.vy, b.vz);
    if (!b.sleeping && sp > 0.35) f.moving += n;
    f.maxSpeed = Math.max(f.maxSpeed, b.sleeping ? 0 : sp);
  }
  for (const e of baked) {
    if (e.tag !== tag) continue;
    f.total += e.n;
    if (inGreen(g, e.x, Math.max(e.y - 0.4, 0), e.z)) f.onGreen += e.n;
  }
  return f;
}

/** per-tag voxel counts of a body about to be baked */
export function bakeEntries(b: Body): BakedEntry[] {
  const counts = new Map<number, number>();
  if (b.tags) {
    for (let i = 0; i < b.grid.length; i++) if (b.grid[i] !== 0) { const t = b.tags[i] & 0x7f; if (t) counts.set(t, (counts.get(t) ?? 0) + 1); }
  } else if (b.tag) counts.set(b.tag, b.voxelCount);
  return [...counts].map(([tag, n]) => ({ tag, n, x: b.px, y: b.py, z: b.pz }));
}

export interface HoleResult {
  strokes: number;
  penalties: { reason: string; strokes: number }[];
  total: number;
  standingFrac: number;
  greenFrac: number;
  down: boolean;
  protectedLoss: { name: string; lost: number; frac: number }[];
  label: string;
  diff: number;
}

export const SCORE_NAMES: Record<number, string> = {
  [-3]: 'Albatross', [-2]: 'Eagle', [-1]: 'Birdie', 0: 'Par', 1: 'Bogey', 2: 'Double bogey', 3: 'Triple bogey',
};

export function scoreLabel(total: number, par: number): string {
  if (total === 1) return 'Hole in one';
  const d = total - par;
  return SCORE_NAMES[d] ?? (d < 0 ? `${-d} under` : `${d} over`);
}

/** protected loss above this many voxels (or fraction) is out of bounds */
export function protectedOut(lost: number, initial: number): boolean {
  return lost > Math.max(24, initial * 0.006);
}

export function evaluate(h: HoleSpec, strokes: number, standing: number, initial: number, fallen: Fallen,
  prot: { name: string; initial: number; standing: number }[]): HoleResult {
  const standingFrac = initial > 0 ? standing / initial : 0;
  const down = standingFrac <= h.downAt;
  const greenFrac = fallen.total > 0 ? fallen.onGreen / fallen.total : 0;
  const penalties: { reason: string; strokes: number }[] = [];
  const protectedLoss = prot.map((p) => ({ name: p.name, lost: p.initial - p.standing, frac: p.initial ? (p.initial - p.standing) / p.initial : 0 }));
  if (down && greenFrac < h.greenNeed) penalties.push({ reason: `Missed the green (${Math.round(greenFrac * 100)}% of ${Math.round(h.greenNeed * 100)}%)`, strokes: 1 });
  for (let i = 0; i < prot.length; i++) {
    if (protectedOut(protectedLoss[i].lost, prot[i].initial)) penalties.push({ reason: `Out of bounds: ${prot[i].name} hit`, strokes: 2 });
  }
  const total = strokes + penalties.reduce((a, p) => a + p.strokes, 0);
  return { strokes, penalties, total, standingFrac, greenFrac, down, protectedLoss, label: scoreLabel(total, h.par), diff: total - h.par };
}

export { VS, TAG_RUBBLE };
