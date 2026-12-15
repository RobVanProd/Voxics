// What does impact fracture do to a hole's falling structure? Plays the first caddie line and logs fractures.
import { generateIsland } from '../../src/game/island';
import { Destruction, dominantMaterial } from '../../src/engine/destruction';
import { MATERIALS } from '../../src/engine/materials';
import { CLUBS } from '../../src/game/clubs';
import { caddieLines } from '../../src/game/caddie';
import { ramBlast } from '../../src/game/vehicles';
import { SEA } from '../../src/game/island/plan';
import { bodyTagCount } from '../../src/game/score';
import { mulberry32 } from '../../src/engine/noise';
const isl = generateIsland(); const w = isl.world; const d = new Destruction(w, SEA);
if (process.env.SEED) d.rng = mulberry32(+process.env.SEED);
const DT = 1 / 60;
for (const n of process.argv.slice(2).map(Number)) {
  const h = isl.holes[n - 1]; const snap = w.snapshot(...h.region);
  const log: string[] = [];
  const orig = d.fracture.bind(d);
  let t = 0; let maxSp = 0, maxImp = 0, nImp = 0;
  const seen = new Map<number, string>();
  d.events.impact = (e) => { if (bodyTagCount(e.body, h.targetTag) > 100) { nImp++; maxSp = Math.max(maxSp, e.speed); maxImp = Math.max(maxImp, e.impulse); const m = MATERIALS[dominantMaterial(e.body)]; const prev = seen.get(e.body.id); const line = `body ${e.body.id} n ${e.body.voxelCount} dom ${m?.name} sound ${m?.sound} tension ${m?.tension} brittle ${!!m?.brittle} speed ${e.speed.toFixed(2)}`; if (!prev || +prev.split('speed ')[1] < e.speed) seen.set(e.body.id, line); } };
  d.fracture = (b, hx, hy, hz, sev) => { const before = d.physics.bodies.length; const nv = b.voxelCount; orig(b, hx, hy, hz, sev); log.push(`t ${t.toFixed(2)} n ${nv} sev ${sev.toFixed(2)} -> +${d.physics.bodies.length - before + 1} bodies`); };
  const line = caddieLines(h, isl.terrain)[0];
  for (const c of line.charges) {
    if (c.club === 'ram') { const rb = ramBlast('truck', c.speed ?? 8, 0, -1); d.blast(c.x, c.y, c.z, rb.radius, rb.power, rb.opts); d.flush(); for (let i = 0; i < 240; i++) { d.update(DT); t += DT; } continue; }
    const club = CLUBS.find((k) => k.id === c.club)!; d.blast(c.x, c.y, c.z, club.radius, club.power, club.push ? { push: c.dir ?? [0, 0, -1], pushImpulse: club.push } : {});
  }
  d.flush();
  let maxBodies = 0;
  for (let i = 0; i < 600; i++) { d.update(DT); t += DT; maxBodies = Math.max(maxBodies, d.physics.bodies.filter((b) => bodyTagCount(b, h.targetTag) > 0).length); }
  const big = d.physics.bodies.map((b) => bodyTagCount(b, h.targetTag)).filter((k) => k > 0).sort((a, b) => b - a);
  console.log(`hole ${n}: impacts ${nImp} max speed ${maxSp.toFixed(2)} max impulse ${maxImp.toFixed(0)}; ${log.length} fractures, max target bodies ${maxBodies}, at 10 s target bodies ${big.length}: ${big.slice(0, 10).join(' ')}`);
  for (const l of log.slice(0, 12)) console.log('   ', l);
  for (const l of seen.values()) console.log('    impact', l);
  d.fracture = orig; d.clearBox(-1e4, -1e4, -1e4, 1e4, 1e4, 1e4); w.restore(snap);
}
