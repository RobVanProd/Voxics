// Firing-camera audit. When a charge is fired the game cuts to the hole's
// `cam`, so that view is the collapse the player watches. Each camera must:
//   - sit in open air (nothing solid within 1 m);
//   - see the target: line of sight from the camera to sampled target voxels;
//   - see the green: line of sight to sampled ground points on the green;
//   - frame both: target centre and green centre inside the view cone.
//   node dist/cam-check.mjs           report, and suggest a camera where one fails
//   ALL=1 node dist/cam-check.mjs     suggest for every hole
// Exit code 1 when any camera fails.

import { generateIsland } from '../src/game/island';
import { VS, INV_VS, raycastVoxels } from '../src/engine/world';

const isl = generateIsland();
const w = isl.world;
const HALF_V = (70 / 2) * Math.PI / 180;          // renderer vertical FOV is 70 degrees
const HALF_H = Math.atan(Math.tan(HALF_V) * 16 / 9);
// hole 6 at 61% target visibility was visibly blocked by a roof in the audit screenshots
const MIN_TARGET = 0.85, MIN_GREEN = 0.6;

type V3 = [number, number, number];

function solidNear(p: V3, r = 1): boolean {
  const n = Math.ceil(r * INV_VS);
  const cx = Math.floor(p[0] * INV_VS), cy = Math.floor(p[1] * INV_VS), cz = Math.floor(p[2] * INV_VS);
  for (let dy = -n; dy <= n; dy++) for (let dz = -n; dz <= n; dz++) for (let dx = -n; dx <= n; dx++)
    if (dx * dx + dy * dy + dz * dz <= n * n && w.get(cx + dx, cy + dy, cz + dz) !== 0) return true;
  return false;
}

function groundAt(x: number, z: number): number {
  const vx = Math.floor(x * INV_VS), vz = Math.floor(z * INV_VS);
  for (let y = w.ny - 1; y >= 0; y--) if (w.get(vx, y, vz) !== 0) return (y + 1) * VS;
  return 0;
}

/** fraction of points visible from p; a point counts when the ray reaches it, or hits voxels of `tag` */
function visible(p: V3, pts: V3[], tag: number): number {
  if (!pts.length) return 0;
  let seen = 0;
  for (const q of pts) {
    const dx = q[0] - p[0], dy = q[1] - p[1], dz = q[2] - p[2], l = Math.hypot(dx, dy, dz);
    const hit = raycastVoxels(w, p[0] * INV_VS, p[1] * INV_VS, p[2] * INV_VS, dx / l, dy / l, dz / l, l * INV_VS - 2);
    if (!hit || (tag && w.getTag(hit.x, hit.y, hit.z) === tag)) seen++;
  }
  return seen / pts.length;
}

/** is q inside the view cone of a camera at p looking at look? */
function inView(p: V3, look: V3, q: V3): boolean {
  const f = norm([look[0] - p[0], look[1] - p[1], look[2] - p[2]]);
  const r = norm([-f[2], 0, f[0]]);
  const u: V3 = [r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0]];
  const d: V3 = [q[0] - p[0], q[1] - p[1], q[2] - p[2]];
  const z = dot(d, f);
  if (z <= 0) return false;
  return Math.abs(Math.atan2(dot(d, r), z)) < HALF_H * 0.85 && Math.abs(Math.atan2(dot(d, u), z)) < HALF_V * 0.85;
}
const dot = (a: V3, b: V3) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const norm = (a: V3): V3 => { const l = Math.hypot(a[0], a[1], a[2]) || 1; return [a[0] / l, a[1] / l, a[2] / l]; };

let failed = 0;
for (const h of isl.holes) {
  const b = isl.tagBox.get(h.targetTag)!;
  const tpts: V3[] = [];
  const step = Math.max(2, Math.round(Math.cbrt((b[3] - b[0]) * (b[4] - b[1]) * (b[5] - b[2]) / 400)));
  for (let y = b[1]; y <= b[4]; y += step) for (let z = b[2]; z <= b[5]; z += step) for (let x = b[0]; x <= b[3]; x += step)
    if (w.get(x, y, z) && w.getTag(x, y, z) === h.targetTag) tpts.push([(x + 0.5) * VS, (y + 0.5) * VS, (z + 0.5) * VS]);
  const g = h.green;
  const gpts: V3[] = [];
  for (let i = 0; i < 5; i++) for (let j = 0; j < 5; j++) {
    const x = g.x0 + (g.x1 - g.x0) * (i + 0.5) / 5, z = g.z0 + (g.z1 - g.z0) * (j + 0.5) / 5;
    gpts.push([x, Math.max(groundAt(x, z), g.water ? 8 : 0) + 0.6, z]);
  }
  const tc: V3 = [(b[0] + b[3] + 1) * VS / 2, (b[1] + b[4] + 1) * VS / 2, (b[2] + b[5] + 1) * VS / 2];
  const gc: V3 = [(g.x0 + g.x1) / 2, gpts.reduce((s, q) => s + q[1], 0) / gpts.length, (g.z0 + g.z1) / 2];
  const judge = (pos: V3, look: V3) => {
    const clear = !solidNear(pos);
    const tv = visible(pos, tpts, h.targetTag), gv = visible(pos, gpts, 0);
    const frame = inView(pos, look, tc) && inView(pos, look, gc);
    const ok = clear && tv >= MIN_TARGET && gv >= MIN_GREEN && frame;
    return { clear, tv, gv, frame, ok };
  };
  const cur = judge(h.cam.pos, h.cam.look);
  const fmt = (r: ReturnType<typeof judge>) => `${r.ok ? 'ok  ' : 'FAIL'} clear ${r.clear ? 'Y' : 'N'} target ${(r.tv * 100).toFixed(0).padStart(3)}% green ${(r.gv * 100).toFixed(0).padStart(3)}% framed ${r.frame ? 'Y' : 'N'}`;
  console.log(`hole ${String(h.n).padStart(2)} ${h.name.padEnd(18)} ${fmt(cur)}  pos [${h.cam.pos.join(', ')}]`);
  if (!cur.ok && !h.ram) failed++;
  if (cur.ok && !process.env.ALL) continue;
  // suggest: a ring round the midpoint of target and green, looking at that midpoint
  const mid: V3 = [(tc[0] * 2 + gc[0]) / 3, (tc[1] * 2 + gc[1]) / 3, (tc[2] * 2 + gc[2]) / 3];
  let best: { pos: V3; s: number; r: ReturnType<typeof judge> } | null = null;
  for (let rad = 16; rad <= 40; rad += 4) for (let a = 0; a < 32; a++) for (const up of [6, 10, 14]) {
    const x = mid[0] + Math.sin(a / 32 * Math.PI * 2) * rad, z = mid[2] + Math.cos(a / 32 * Math.PI * 2) * rad;
    if (x < 2 || z < 2 || x > w.nx * VS - 2 || z > w.nz * VS - 2) continue;
    const pos: V3 = [Math.round(x), Math.round(Math.max(mid[1] + up, groundAt(x, z) + 4)), Math.round(z)];
    const r = judge(pos, mid);
    const s = (r.clear ? 0 : 10) + (r.frame ? 0 : 3) + (1 - r.tv) * 4 + (1 - r.gv) * 3 + Math.abs(rad - 26) * 0.03;
    if (!best || s < best.s) best = { pos, s, r };
  }
  if (best) console.log(`${''.padEnd(26)}suggest pos [${best.pos.join(', ')}] look [${mid.map((m) => Math.round(m)).join(', ')}]  ${fmt(best.r)}`);
}
console.log(failed ? `${failed} firing camera(s) fail (ram holes are watched from the truck and not counted)` : 'all firing cameras pass');
process.exitCode = failed ? 1 : 0;
