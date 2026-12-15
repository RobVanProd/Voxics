// Per falling target body: drop of its centroid, peak speed, peak contact approach speed
// (no impact threshold), peak total contact impulse in one step, and material makeup by voxel count.
import { generateIsland } from '../../src/game/island';
import { Destruction } from '../../src/engine/destruction';
import { MATERIALS } from '../../src/engine/materials';
import { CLUBS } from '../../src/game/clubs';
import { caddieLines } from '../../src/game/caddie';
import { ramBlast } from '../../src/game/vehicles';
import { SEA } from '../../src/game/island/plan';
import { bodyTagCount } from '../../src/game/score';
import type { Body } from '../../src/engine/rigid';
const isl = generateIsland(); const w = isl.world; const d = new Destruction(w, SEA);
const DT = 1 / 60;
for (const n of process.argv.slice(2).map(Number)) {
  const h = isl.holes[n - 1]; const snap = w.snapshot(...h.region);
  type S = { b: Body; y0: number; ymin: number; vmax: number; wmax: number; cmax: number; jmax: number; t0: number };
  const st = new Map<number, S>();
  const line = caddieLines(h, isl.terrain)[0];
  let t = 0;
  const step = () => {
    d.update(DT); t += DT;
    const jsum = new Map<number, number>(), cmax = new Map<number, number>();
    for (const c of d.physics.contacts) { if (c.jn > 0) { jsum.set(c.a.id, (jsum.get(c.a.id) ?? 0) + c.jn); cmax.set(c.a.id, Math.max(cmax.get(c.a.id) ?? 0, -c.vn0)); } }
    for (const b of d.physics.bodies) {
      if (bodyTagCount(b, h.targetTag) < 200) continue;
      let s = st.get(b.id);
      if (!s) { s = { b, y0: b.py, ymin: b.py, vmax: 0, wmax: 0, cmax: 0, jmax: 0, t0: t }; st.set(b.id, s); }
      s.ymin = Math.min(s.ymin, b.py); s.vmax = Math.max(s.vmax, Math.hypot(b.vx, b.vy, b.vz)); s.wmax = Math.max(s.wmax, Math.hypot(b.wx, b.wy, b.wz));
      s.cmax = Math.max(s.cmax, cmax.get(b.id) ?? 0); s.jmax = Math.max(s.jmax, jsum.get(b.id) ?? 0);
    }
  };
  for (const c of line.charges) {
    if (c.club === 'ram') { const rb = ramBlast('truck', c.speed ?? 8, 0, -1); d.blast(c.x, c.y, c.z, rb.radius, rb.power, rb.opts); d.flush(); for (let i = 0; i < 240; i++) step(); continue; }
    const club = CLUBS.find((k) => k.id === c.club)!; d.blast(c.x, c.y, c.z, club.radius, club.power, club.push ? { push: c.dir ?? [0, 0, -1], pushImpulse: club.push } : {});
  }
  d.flush();
  for (let i = 0; i < 600; i++) step();
  console.log(`hole ${n} ${h.name}`);
  for (const s of st.values()) {
    const mats = new Map<string, number>();
    for (let i = 0; i < s.b.grid.length; i++) if (s.b.grid[i]) { const m = MATERIALS[s.b.grid[i]]; const k = `${m.name}${m.brittle ? '*' : ''}/${m.sound}`; mats.set(k, (mats.get(k) ?? 0) + 1); }
    const top = [...mats].sort((a, b) => b[1] - a[1]).slice(0, 4).map(([k, c]) => `${k} ${c}`).join(', ');
    console.log(`  body ${s.b.id} n ${s.b.voxelCount} mass ${(s.b.mass / 1000).toFixed(1)} t: drop ${(s.y0 - s.ymin).toFixed(2)} m, vmax ${s.vmax.toFixed(2)}, wmax ${s.wmax.toFixed(2)}, contact vn max ${s.cmax.toFixed(2)}, step impulse max ${(s.jmax / 1000).toFixed(0)} kNs | ${top}`);
  }
  d.clearBox(-1e4, -1e4, -1e4, 1e4, 1e4, 1e4); w.restore(snap);
}
