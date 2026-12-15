// Tee audit: every tee must be open ground with a view of its target.
//   node dist/tee-check.mjs        report authored tees and the best spot nearby
// A tee is scored on: standing room (2 m clear), line of sight from the eye to
// sampled target voxels, distance to the target centre, and not standing on
// the green (where the target is meant to land) or in a protected box.

import { generateIsland } from '../src/game/island';
import { VS, INV_VS, raycastVoxels } from '../src/engine/world';
import { SEA } from '../src/game/island/plan';

const isl = generateIsland();
const w = isl.world;

function surfaceAt(x: number, z: number): number | null {
  const vx = Math.floor(x * INV_VS), vz = Math.floor(z * INV_VS);
  const top = Math.min(w.ny - 1, Math.floor((isl.terrain.heightAt(x, z) + 6) * INV_VS));
  for (let y = top; y >= 0; y--) if (w.solid(vx, y, vz)) return (y + 1) * VS;
  return null;
}

function clear(x: number, y: number, z: number): boolean {
  for (let yy = y + 0.1; yy < y + 2.2; yy += 0.25)
    for (const [dx, dz] of [[-0.35, -0.35], [0.35, -0.35], [-0.35, 0.35], [0.35, 0.35], [0, 0]])
      if (w.get(Math.floor((x + dx) * INV_VS), Math.floor(yy * INV_VS), Math.floor((z + dz) * INV_VS)) !== 0) return false;
  return true;
}

let bad = 0;
for (const h of isl.holes) {
  const b = isl.tagBox.get(h.targetTag)!;
  const samples: number[] = [];
  for (let y = b[1]; y <= b[4]; y += 3) for (let z = b[2]; z <= b[5]; z += 3) for (let x = b[0]; x <= b[3]; x += 3)
    if (w.get(x, y, z) && w.getTag(x, y, z) === h.targetTag) samples.push(x, y, z);
  const cx = (b[0] + b[3] + 1) * VS / 2, cy = (b[1] + b[4] + 1) * VS / 2, cz = (b[2] + b[5] + 1) * VS / 2;
  const prot = h.protect.map((p) => isl.tagBox.get(p.tag)!).filter(Boolean);
  const evalAt = (x: number, z: number) => {
    const y = surfaceAt(x, z);
    if (y === null) return null;
    const water = y < SEA + 0.1;
    const open = clear(x, y, z);
    const ex = x, ey = y + 1.6, ez = z;
    let seen = 0, n = 0;
    for (let i = 0; i < samples.length; i += 3 * Math.max(1, Math.floor(samples.length / 3 / 60))) {
      const tx = (samples[i] + 0.5) * VS, ty = (samples[i + 1] + 0.5) * VS, tz = (samples[i + 2] + 0.5) * VS;
      const dx = tx - ex, dy = ty - ey, dz = tz - ez, l = Math.hypot(dx, dy, dz);
      const hit = raycastVoxels(w, ex * INV_VS, ey * INV_VS, ez * INV_VS, dx / l, dy / l, dz / l, l * INV_VS + 2);
      n++;
      if (hit && w.getTag(hit.x, hit.y, hit.z) === h.targetTag) seen++;
    }
    const dist = Math.hypot(cx - x, cz - z);
    const g = h.green;
    const onGreen = x >= g.x0 && x <= g.x1 && z >= g.z0 && z <= g.z1;
    const inProt = prot.some((p) => x * INV_VS >= p[0] - 4 && x * INV_VS <= p[3] + 4 && z * INV_VS >= p[2] - 4 && z * INV_VS <= p[5] + 4);
    const los = n ? seen / n : 0;
    const score = (open ? 0 : 100) + (water ? 100 : 0) + (onGreen ? 30 : 0) + (inProt ? 40 : 0) + (1 - los) * 60 + Math.abs(dist - 24) * 0.8;
    return { x, y, z, open, water, onGreen, inProt, los, dist, score };
  };
  const fmt = (r: NonNullable<ReturnType<typeof evalAt>>) => `(${r.x.toFixed(1)}, ${r.z.toFixed(1)}) y ${r.y.toFixed(2)} open ${r.open ? 'Y' : 'N'} los ${(r.los * 100).toFixed(0)}% dist ${r.dist.toFixed(1)}${r.onGreen ? ' ON-GREEN' : ''}${r.inProt ? ' NEAR-PROTECTED' : ''}${r.water ? ' WATER' : ''} score ${r.score.toFixed(1)}`;
  const cur = evalAt(h.tee[0], h.tee[1]);
  let best = cur;
  for (let r = 1; r <= 26; r += 1) for (let a = 0; a < 24; a++) {
    const x = h.tee[0] + Math.cos((a / 24) * Math.PI * 2) * r, z = h.tee[1] + Math.sin((a / 24) * Math.PI * 2) * r;
    const e = evalAt(Math.round(x * 2) / 2, Math.round(z * 2) / 2);
    if (e && (!best || e.score + r * 0.4 < best.score)) best = { ...e, score: e.score + r * 0.4 };
  }
  console.log(`hole ${h.n} ${h.name.padEnd(18)} authored ${cur ? fmt(cur) : 'no ground'}`);
  // an authored tee must stand on open dry ground, off its green, with most of the target in view
  if (!cur || !cur.open || cur.water || cur.onGreen || cur.los < 0.6) { bad++; console.log(`${''.padEnd(26)}BAD TEE`); }
  if (best && best !== cur) console.log(`${''.padEnd(26)}best     ${fmt(best)}`);
}
console.log(bad ? `${bad} bad tee(s)` : 'all tees pass');
process.exitCode = bad ? 1 : 0;
