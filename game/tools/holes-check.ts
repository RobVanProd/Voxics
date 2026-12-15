// Headless solvability check: plays every caddie line on every hole with the
// real destruction loop and prints the scorecard each line would earn.
// node dist/holes-check.mjs [hole numbers...]
//   SEEDS=n   replay every line over destruction RNG seeds SEED0..SEED0+n-1 and print the spread
//   SEED0=k   first seed (default 1); held-out selection uses seeds the acceptance runs do not
//   EXTRA='[{"name":..,"charges":[..]}]'   extra candidate lines for the listed holes
//   WARM=x    override Physics.warmStart (0 = off)

import { generateIsland } from '../src/game/island';
import { Destruction } from '../src/engine/destruction';
import { CLUBS } from '../src/game/clubs';
import { ramBlast } from '../src/game/vehicles';
import { caddieLines } from '../src/game/caddie';
import { collectTagged, countStanding, fallenOf, evaluate, bakeEntries, BakedEntry, bodyTagCount } from '../src/game/score';
import { SEA } from '../src/game/island/plan';
import { VS } from '../src/engine/world';
import { mulberry32 } from '../src/engine/noise';

const only = process.argv.slice(2).map(Number).filter((n) => n > 0);
const t0 = performance.now();
const isl = generateIsland();
console.log(`island ${isl.ms.total.toFixed(0)} ms`);
const world = isl.world;
const d = new Destruction(world, SEA);
if (process.env.WARM !== undefined) d.physics.warmStart = +process.env.WARM;
const SEEDS = +(process.env.SEEDS ?? 0);
const SEED0 = +(process.env.SEED0 ?? 1);
const SEED1 = SEED0 + SEEDS - 1;
const EXTRA = process.env.EXTRA ? JSON.parse(process.env.EXTRA) : [];
const baked: BakedEntry[] = [];
d.events.bake = (b) => { for (const e of bakeEntries(b)) baked.push(e); };
const DT = 1 / 60;
const rows: string[] = [];
const spread: { green: number; total: number; par: number; collat: number }[] = [];

for (const h of isl.holes) {
  if (only.length && !only.includes(h.n)) continue;
  const tb = isl.tagBox.get(h.targetTag)!;
  const snap = world.snapshot(...h.region);
  const target = collectTagged(world, tb, h.targetTag);
  const prot = h.protect.map((p) => { const b = isl.tagBox.get(p.tag)!; return { ...p, coords: collectTagged(world, b, p.tag) }; });
  // other holes' structures inside this hole's region: a line must not damage them
  const others = isl.holes.filter((o) => o.n !== h.n).map((o) => ({ n: o.n, b: isl.tagBox.get(o.targetTag)!, tag: o.targetTag }))
    .filter(({ b }) => b[0] <= h.region[3] && b[3] >= h.region[0] && b[2] <= h.region[5] && b[5] >= h.region[2] && b[1] <= h.region[4] && b[4] >= h.region[1])
    .map((o) => ({ ...o, coords: collectTagged(world, o.b, o.tag) }));
  const lines = caddieLines(h, isl.terrain).concat(only.includes(h.n) ? EXTRA : []);
  for (const line of lines) for (let seed = SEEDS ? SEED0 : 0; seed <= (SEEDS ? SEED1 : 0); seed++) {
    if (SEEDS) d.rng = mulberry32(seed);
    baked.length = 0;
    const w0 = performance.now();
    let simT = 0, maxStep = 0;
    const step = () => { const s = performance.now(); d.update(DT); maxStep = Math.max(maxStep, performance.now() - s); simT += DT; };
    // Charges in a line are fired together. Rams are not: each is a stroke of
    // its own and the course settles and judges between them (course.ts), so
    // the harness does the same and stops early if the target is down.
    const rams = line.charges.every((c) => c.club === 'ram');
    let used = 0;
    for (const c of line.charges) {
      used++;
      if (c.club === 'ram') {
        const [fx, , fz] = c.dir ?? [0, 0, -1];
        const rb = ramBlast('truck', c.speed ?? 8, fx, fz);
        d.blast(c.x, c.y, c.z, rb.radius, rb.power, rb.opts);
        d.flush();
        if (rams && used < line.charges.length) {
          let t = 0, calm = 0;
          while (t < 16) {
            step(); t += DT;
            const f = fallenOf(d.physics.bodies, baked, h.targetTag, h.green);
            calm = f.moving === 0 ? calm + DT : 0;
            if (calm > 1.5 && t > 2.5) break;
          }
          if (countStanding(world, target, h.targetTag) / (target.length / 3) <= h.downAt) break;
        }
        continue;
      } else {
        const club = CLUBS.find((k) => k.id === c.club)!;
        d.blast(c.x, c.y, c.z, club.radius, club.power, club.push ? { push: c.dir ?? [0, 0, -1], pushImpulse: club.push } : {});
      }
      d.flush();
      for (let i = 0; i < 10; i++) step();
    }
    let calm = 0;
    while (simT < 16) {
      step();
      const f = fallenOf(d.physics.bodies, baked, h.targetTag, h.green);
      calm = f.moving === 0 ? calm + DT : 0;
      if (calm > 1.5 && simT > 3) break;
    }
    const standing = countStanding(world, target, h.targetTag);
    const fallen = fallenOf(d.physics.bodies, baked, h.targetTag, h.green);
    const res = evaluate(h, rams ? used : line.charges.length, standing, target.length / 3,
      fallen, prot.map((p) => ({ name: p.name, initial: p.coords.length / 3, standing: countStanding(world, p.coords, p.tag) })));
    const collat = others.map((o) => ({ n: o.n, lost: o.coords.length / 3 - countStanding(world, o.coords, o.tag) })).filter((o) => o.lost > 0);
    const collatStr = collat.length ? ` | COLLATERAL ${collat.map((o) => `hole ${o.n} -${o.lost}`).join(', ')}` : '';
    const row = `hole ${h.n} par ${h.par} | ${line.name.padEnd(26)} | strokes ${res.strokes} -> ${res.down ? res.total + ' ' + res.label.padEnd(12) : 'NOT DOWN       '} | down ${res.down ? 'Y' : 'N'} standing ${(res.standingFrac * 100).toFixed(1)}% | green ${(res.greenFrac * 100).toFixed(1)}% of fallen ${fallen.total} | prot ${res.protectedLoss.map((p) => p.lost).join(',')} | sim ${simT.toFixed(1)} s wall ${((performance.now() - w0) / 1000).toFixed(1)} s maxStep ${maxStep.toFixed(0)} ms bodies ${d.physics.bodies.length}${collatStr}`;
    if (!SEEDS) console.log(row);
    rows.push(row);
    if (SEEDS) {
      spread.push({ green: res.greenFrac, total: res.down ? res.total : Infinity, par: h.par, collat: collat.reduce((a, o) => a + o.lost, 0) });
      if (seed === SEED1) {
        const g = spread.map((e) => e.green * 100).sort((a, b) => a - b);
        const atPar = spread.filter((e) => e.total <= e.par).length;
        console.log(`hole ${h.n} par ${h.par} | ${line.name.padEnd(26)} | par or better ${atPar}/${SEEDS} | green min ${g[0].toFixed(1)} median ${g[Math.floor(g.length / 2)].toFixed(1)} max ${g[g.length - 1].toFixed(1)} (need ${(h.greenNeed * 100).toFixed(0)})${spread.some((e) => e.collat) ? ` | COLLATERAL on ${spread.filter((e) => e.collat).length}/${SEEDS}, max ${Math.max(...spread.map((e) => e.collat))} voxels` : ''}`);
        spread.length = 0;
      }
    }
    if (process.env.VERBOSE) {
      const bs = d.physics.bodies.map((b) => ({ b, n: bodyTagCount(b, h.targetTag) })).filter((e) => e.n > 0).sort((a, b) => b.n - a.n).slice(0, 6);
      for (const { b, n } of bs) console.log(`    body n=${n} at (${b.px.toFixed(1)}, ${b.py.toFixed(1)}, ${b.pz.toFixed(1)}) ${b.sleeping ? 'asleep' : 'awake'} v=${Math.hypot(b.vx, b.vy, b.vz).toFixed(2)} sub=${b.submerged.toFixed(2)}`);
      let sx = 0, sy = 0, sz = 0, sn = 0, x0 = 1e9, x1 = -1e9;
      for (let i = 0; i < target.length; i += 3) if (world.getTag(target[i], target[i + 1], target[i + 2]) === h.targetTag && world.get(target[i], target[i + 1], target[i + 2])) { sx += target[i]; sy += target[i + 1]; sz += target[i + 2]; sn++; x0 = Math.min(x0, target[i]); x1 = Math.max(x1, target[i]); }
      if (sn) console.log(`    standing ${sn} centroid (${(sx / sn * VS).toFixed(1)}, ${(sy / sn * VS).toFixed(1)}, ${(sz / sn * VS).toFixed(1)}) x ${(x0 * VS).toFixed(1)}..${(x1 * VS).toFixed(1)}`);
      for (const p of prot) {
        let n = 0, x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9, z0 = 1e9, z1 = -1e9;
        for (let i = 0; i < p.coords.length; i += 3) {
          const [x, y, z] = [p.coords[i], p.coords[i + 1], p.coords[i + 2]];
          if (world.getTag(x, y, z) === p.tag && world.get(x, y, z)) continue;
          n++; x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); z0 = Math.min(z0, z); z1 = Math.max(z1, z);
        }
        if (n) console.log(`    ${p.name} lost ${n} in x ${(x0 * VS).toFixed(1)}..${(x1 * VS).toFixed(1)} y ${(y0 * VS).toFixed(1)}..${(y1 * VS).toFixed(1)} z ${(z0 * VS).toFixed(1)}..${(z1 * VS).toFixed(1)}`);
      }
      const bk = baked.filter((e) => e.tag === h.targetTag);
      if (bk.length) console.log(`    baked ${bk.reduce((a, e) => a + e.n, 0)} in ${bk.length} entries, mean (${(bk.reduce((a, e) => a + e.x * e.n, 0) / bk.reduce((a, e) => a + e.n, 0)).toFixed(1)}, ${(bk.reduce((a, e) => a + e.z * e.n, 0) / bk.reduce((a, e) => a + e.n, 0)).toFixed(1)})`);
    }
    // reset the hole
    const [x0, y0, z0, x1, y1, z1] = h.region;
    d.clearBox(x0 * VS - 40, y0 * VS - 40, z0 * VS - 40, x1 * VS + 40, y1 * VS + 40, z1 * VS + 40);
    world.restore(snap);
  }
}
console.log(`total ${((performance.now() - t0) / 1000).toFixed(1)} s`);
