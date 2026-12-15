// Headless engine tests: analytic structure cases and rigid-body behaviour.
// Run: npm test   (bundles to dist/tests.mjs and runs it with node)

import { VoxelWorld, VS } from '../src/engine/world';
import { M, massOf, tensionOf } from '../src/engine/materials';
import { analyzeStructure } from '../src/engine/structure';
import { Destruction } from '../src/engine/destruction';
import { bodyFromVoxels } from '../src/engine/rigid';
import { extraTests } from './more';
import { FrameLog } from '../src/game/framelog';

let failures = 0;
let passes = 0;
export function check(name: string, ok: boolean, detail = ''): void {
  if (ok) { passes++; console.log(`  PASS ${name} ${detail}`); }
  else { failures++; console.log(`  FAIL ${name} ${detail}`); }
}

export function flatWorld(nx = 128, ny = 128, nz = 128, ground = 8): VoxelWorld {
  const w = new VoxelWorld(nx, ny, nz);
  w.fillBox(0, 0, 0, w.nx - 1, ground - 1, w.nz - 1, M.ROCK);
  return w;
}

function seedsOfBox(x0: number, y0: number, z0: number, x1: number, y1: number, z1: number): number[] {
  const s: number[] = [];
  for (let y = y0 - 1; y <= y1 + 1; y++) for (let z = z0 - 1; z <= z1 + 1; z++) for (let x = x0 - 1; x <= x1 + 1; x++) s.push(x, y, z);
  return s;
}

function tower(w: VoxelWorld, x0: number, z0: number, size: number, h: number, ground: number, mat: number): void {
  w.fillBox(x0, ground, z0, x0 + size - 1, ground + h - 1, z0 + size - 1, mat);
}

console.log('structure');
{
  const w = flatWorld();
  w.fillBox(40, 30, 40, 45, 35, 45, M.BRICK);
  const r = analyzeStructure(w, [42, 32, 42]);
  check('S1 floating block falls whole', r.pieces.length === 1 && r.pieces[0].reason === 'unanchored' && r.pieces[0].coords.length / 3 === 216, JSON.stringify(r.pieces.map((p) => [p.reason, p.coords.length / 3])));
}
{
  const w = flatWorld();
  tower(w, 60, 60, 8, 60, 8, M.BRICK);
  const r = analyzeStructure(w, [63, 20, 63]);
  check('S2 intact brick tower stands', r.pieces.length === 0, `pieces=${r.pieces.length} ms=${r.ms.toFixed(1)}`);
}
{
  // notch on +x side: remove x in [64,67] (the +x half) for two layers at y=10,11
  const w = flatWorld();
  tower(w, 60, 60, 8, 60, 8, M.BRICK);
  for (let y = 10; y <= 11; y++) for (let z = 60; z < 68; z++) for (let x = 64; x < 68; x++) w.setRaw(x, y, z, 0);
  const r = analyzeStructure(w, seedsOfBox(64, 10, 60, 67, 11, 67));
  const tip = r.pieces.find((p) => p.reason === 'tip');
  check('S3 half-notched tower tips', !!tip, JSON.stringify(r.pieces.map((p) => [p.reason, p.coords.length / 3, p.dir?.map((v) => +v.toFixed(2))])));
  check('S3 tips toward the notch (+x)', !!tip && tip.dir![0] > 0.9, tip ? `dir=${tip.dir!.map((v) => v.toFixed(2))}` : '');
}
{
  // a quarter notch on a wide stone tower should not topple it
  const w = flatWorld();
  tower(w, 60, 60, 12, 30, 8, M.STONE);
  for (let z = 60; z < 72; z++) for (let x = 70; x < 72; x++) w.setRaw(x, 10, z, 0);
  const r = analyzeStructure(w, seedsOfBox(70, 10, 60, 71, 10, 71));
  check('S4 shallow notch on a stout tower holds', r.pieces.length === 0, JSON.stringify(r.pieces.map((p) => [p.reason, p.coords.length / 3])));
}
{
  // cantilevers: concrete span is 36 voxels; the wall is 12 deep so the
  // horizontal sections are strong and the span rule decides
  const w = flatWorld();
  w.fillBox(20, 8, 56, 23, 40, 67, M.CONCRETE); // wall
  w.fillBox(24, 36, 60, 24 + 29, 37, 63, M.CONCRETE); // 30-voxel cantilever
  let r = analyzeStructure(w, [22, 20, 61]);
  check('S5 30-voxel concrete cantilever holds', r.pieces.length === 0, JSON.stringify(r.pieces.map((p) => [p.reason, p.coords.length / 3])));
  w.fillBox(24, 36, 60, 24 + 49, 37, 63, M.CONCRETE); // 50 voxels
  r = analyzeStructure(w, [22, 20, 61]);
  const span = r.pieces.filter((p) => p.reason === 'span');
  const fallen = span.reduce((s, p) => s + p.coords.length / 3, 0);
  // reach from the wall face: voxel k (0-based) keeps 36-k, so k >= 36 falls: 14 columns x 2 x 4
  check('S6 50-voxel cantilever drops exactly the part past its span', fallen === 14 * 2 * 4, `fallen=${fallen} pieces=${JSON.stringify(r.pieces.map((p) => [p.reason, p.coords.length / 3]))}`);
}
{
  // slab on four columns; remove three -> collapse
  const w = flatWorld();
  const cols = [[30, 30], [56, 30], [30, 56], [56, 56]];
  for (const [x, z] of cols) w.fillBox(x, 8, z, x + 1, 27, z + 1, M.CONCRETE);
  w.fillBox(28, 28, 28, 59, 31, 59, M.CONCRETE);
  let r = analyzeStructure(w, [30, 20, 30]);
  check('S7 slab on four columns stands', r.pieces.length === 0, JSON.stringify(r.pieces.map((p) => [p.reason, p.coords.length / 3])));
  for (const [x, z] of cols.slice(1)) for (let y = 8; y < 12; y++) { w.setRaw(x, y, z, 0); w.setRaw(x + 1, y, z, 0); w.setRaw(x, y, z + 1, 0); w.setRaw(x + 1, y, z + 1, 0); }
  r = analyzeStructure(w, seedsOfBox(56, 8, 30, 57, 11, 31));
  const fallen = r.pieces.reduce((s, p) => s + p.coords.length / 3, 0);
  check('S8 slab collapses when three columns are cut', fallen > 32 * 32 * 4 * 0.5, JSON.stringify(r.pieces.map((p) => [p.reason, p.coords.length / 3])));
}
{
  // lever arithmetic, worked by hand: brick column 2x2 (x60-61, z60-61, y8-20)
  // with an arm x62-69 at y19-20. Section below the arm (layer 18) carries
  // 40 voxels: 8 in the column top (x centre 61.0) and 32 in the arm (x centre 66.0).
  // CoM x = (8*61 + 32*66)/40 = 65.0. Supports at layer 18: x centres 60.5, 61.5.
  // Edge at x=62. W = 40 * 29.6875 kg * 9.81 = 11.65 kN; the first row (2 voxels,
  // 520 kN) carries it, strip = max(0.25, 1 * W/520kN) = 0.25 -> pivot x = 61.875.
  // Overhang 3.125 voxels -> Mreq = 11.65 kN * 0.78125 m = 9.10 kNm.
  // Tension arms from the pivot: 1.375 and 0.375 voxels, two rows:
  // Mcap = 2 kN * 0.25 m * 2 * 1.75 = 1.75 kNm < Mreq -> tips.
  const w = flatWorld();
  w.fillBox(60, 8, 60, 61, 20, 61, M.BRICK);
  w.fillBox(62, 19, 60, 69, 20, 61, M.BRICK);
  const r = analyzeStructure(w, [60, 12, 60]);
  const tip = r.pieces.find((p) => p.reason === 'tip');
  check('S9 lever: arm on a 2x2 brick column tips (hand calc Mreq 9.10 > Mcap 1.75 kNm)', !!tip && tip.coords.length / 3 === 40,
    JSON.stringify(r.pieces.map((p) => [p.reason, p.coords.length / 3])));
  // same arm in concrete (T = 40 kN): Mcap = 40 * 0.25 * 3.5 = 35 kNm; W = 40*37.5*9.81 = 14.7 kN,
  // Mreq = 14.7 * 0.78125 = 11.5 kNm < 35 -> holds
  const w2 = flatWorld();
  w2.fillBox(60, 8, 60, 61, 20, 61, M.CONCRETE);
  w2.fillBox(62, 19, 60, 69, 20, 61, M.CONCRETE);
  const r2 = analyzeStructure(w2, [60, 12, 60]);
  check('S10 lever: the same arm in concrete holds (Mreq 11.5 < Mcap 35 kNm)', r2.pieces.length === 0, JSON.stringify(r2.pieces.map((p) => [p.reason, p.coords.length / 3])));
}

console.log('rigid bodies');
{
  const w = flatWorld();
  w.fillBox(60, 12, 60, 63, 15, 63, M.CONCRETE);
  const coords: number[] = [];
  for (let y = 12; y <= 15; y++) for (let z = 60; z <= 63; z++) for (let x = 60; x <= 63; x++) coords.push(x, y, z);
  const b = bodyFromVoxels(w, coords)!;
  w.fillBox(60, 12, 60, 63, 15, 63, 0);
  const d = new Destruction(w, -100);
  d.physics.add(b);
  for (let i = 0; i < 240; i++) d.update(1 / 60);
  const restY = 8 * VS + 2 * VS; // ground top + half height
  console.log(`    R1 v=${Math.hypot(b.vx,b.vy,b.vz).toExponential(2)} w=${Math.hypot(b.wx,b.wy,b.wz).toExponential(2)} contacts=${b.user.nContacts} timer=${b.sleepTimer.toFixed(3)}`);
  check('R1 dropped cube rests on the ground', Math.abs(b.py - restY) < 0.06 && b.sleeping, `py=${b.py.toFixed(3)} expect=${restY.toFixed(3)} sleeping=${b.sleeping}`);
  const q = Math.hypot(b.qx, b.qy, b.qz);
  check('R1 cube stays upright', q < 0.05, `qxyz=${q.toFixed(3)}`);
}
{
  const w = flatWorld();
  const d = new Destruction(w, -100);
  const mk = (y0: number) => {
    const c: number[] = [];
    w.fillBox(60, y0, 60, 67, y0 + 3, 67, M.STONE);
    for (let y = y0; y <= y0 + 3; y++) for (let z = 60; z <= 67; z++) for (let x = 60; x <= 67; x++) c.push(x, y, z);
    const b = bodyFromVoxels(w, c)!;
    w.fillBox(60, y0, 60, 67, y0 + 3, 67, 0);
    d.physics.add(b);
    return b;
  };
  const b1 = mk(9), b2 = mk(16);
  for (let i = 0; i < 300; i++) d.update(1 / 60);
  check('R2 two slabs stack and rest', b1.sleeping && b2.sleeping && Math.abs(b2.py - b1.py - 1.0) < 0.12, `dy=${(b2.py - b1.py).toFixed(3)} s1=${b1.sleeping} s2=${b2.sleeping}`);
}
{
  // notched tower topples toward the notch under physics
  const w = flatWorld(160, 128, 160);
  tower(w, 60, 60, 8, 60, 8, M.BRICK);
  const d = new Destruction(w, -100);
  for (let y = 10; y <= 11; y++) for (let z = 60; z < 68; z++) for (let x = 64; x < 68; x++) d.removeVoxel(x, y, z, false);
  let released = 0;
  d.events.release = () => { released++; };
  d.flush();
  const b = d.physics.bodies[0];
  const x0 = b ? b.px : 0;
  let t = 0;
  for (; t < 8; t += 1 / 60) d.update(1 / 60);
  const moved = d.physics.bodies.length ? d.physics.bodies.reduce((s, q) => s + q.px * q.mass, 0) / d.physics.bodies.reduce((s, q) => s + q.mass, 0) - x0 : 0;
  const maxY = d.physics.bodies.length ? Math.max(...d.physics.bodies.map((q) => q.py)) : 0;
  check('R3 notched tower falls toward the notch', released >= 1 && moved > 4, `released=${released} dx=${moved.toFixed(2)} bodies=${d.physics.bodies.length} maxY=${maxY.toFixed(2)} fractures=${d.stats.fractures}`);
}

{
  // a big masonry block dropped 10 m breaks into several pieces.
  // Fracture uses the seeded Destruction.rng (default 0x5eed). Measured over
  // seeds 1..20 (2026-12-15): 16/20 meet the 80%-asleep-at-5 s check; time to
  // all-asleep ranges 3.0–9.8 s. Slow cases are fragments resting on each other
  // with few body-body contacts; known game-grade limitation, threshold unchanged.
  const w = flatWorld(160, 160, 160);
  const c: number[] = [];
  w.fillBox(60, 48, 60, 75, 55, 75, M.STONE);
  for (let y = 48; y <= 55; y++) for (let z = 60; z <= 75; z++) for (let x = 60; x <= 75; x++) c.push(x, y, z);
  const b = bodyFromVoxels(w, c)!;
  w.fillBox(60, 48, 60, 75, 55, 75, 0);
  const d = new Destruction(w, -100);
  d.physics.add(b);
  for (let i = 0; i < 300; i++) d.update(1 / 60);
  const bodies = d.physics.bodies;
  const total = bodies.reduce((s, q) => s + q.voxelCount, 0);
  check('R4 masonry block dropped 10 m fractures', d.stats.fractures >= 1 && bodies.length >= 3, `bodies=${bodies.length} voxels=${total}/2048 fractures=${d.stats.fractures}`);
  const settled = bodies.filter((q) => q.sleeping).length;
  check('R4 fragments settle within 5 s', settled >= bodies.length * 0.8, `${settled}/${bodies.length} asleep, active ${d.physics.activeCount}`);
}

console.log('frame log');
{
  // F1: histogram quantiles agree with exact sorted quantiles within the 0.25 ms bin half-width
  let seed = 12345;
  const rnd = () => { seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0; return seed / 4294967296; };
  const ms: number[] = [];
  for (let i = 0; i < 20000; i++) ms.push(rnd() < 0.97 ? 6 + rnd() * 6 : 20 + rnd() * 120);
  for (let i = 0; i < 300; i++) ms.push(150 + rnd() * 700); // a slow stretch in the coarse bins
  ms.push(1000); // one frame at the loop's 1 s clamp
  const f = new FrameLog();
  for (const m of ms) f.add(m);
  const st = f.stats()!;
  const sorted = ms.slice().sort((a, b) => a - b);
  const exact = (q: number) => sorted[Math.min(sorted.length - 1, Math.floor(q * sorted.length))];
  const err = Math.max(Math.abs(st.medianMs - exact(0.5)), Math.abs(st.p95Ms - exact(0.95)));
  const errHi = Math.abs(st.p99Ms - exact(0.99));
  check('F1 frame log quantiles: within 0.3 ms below 100 ms, 2.6 ms above; exact worst', err <= 0.3 && errHi <= 2.6 && st.worstMs === 1000 && st.frames === ms.length, JSON.stringify({ ...st, exact: [exact(0.5), exact(0.95), exact(0.99)].map((x) => +x.toFixed(2)) }));
}

extraTests();

console.log(`\n${passes} passed, ${failures} failed`);
if (failures) process.exitCode = 1;
