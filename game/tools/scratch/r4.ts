// R4 diagnosis: drop the 16x8x16 masonry block over seeds 1..N and report, at
// 5 s, the state of every awake fragment. Read-only diagnostic.
import { VoxelWorld } from '../../src/engine/world';
import { M } from '../../src/engine/materials';
import { Destruction } from '../../src/engine/destruction';
import { bodyFromVoxels } from '../../src/engine/rigid';
import { mulberry32 } from '../../src/engine/noise';

const N = +(process.argv[2] ?? 20);
let pass = 0;
const allAsleepT: number[] = [];
for (let seed = 1; seed <= N; seed++) {
  const w = new VoxelWorld(160, 160, 160);
  w.fillBox(0, 0, 0, w.nx - 1, 7, w.nz - 1, M.ROCK);
  const c: number[] = [];
  w.fillBox(60, 48, 60, 75, 55, 75, M.STONE);
  for (let y = 48; y <= 55; y++) for (let z = 60; z <= 75; z++) for (let x = 60; x <= 75; x++) c.push(x, y, z);
  const b = bodyFromVoxels(w, c)!;
  w.fillBox(60, 48, 60, 75, 55, 75, 0);
  const d = new Destruction(w, -100);
  d.rng = mulberry32(seed);
  d.physics.add(b);
  if (process.env.ITER) d.physics.iterations = +process.env.ITER;
  if (process.env.SUB) d.physics.substeps = +process.env.SUB;
  for (let i = 0; i < 300; i++) d.update(1 / 60);
  const bodies = d.physics.bodies;
  const asleep = bodies.filter((q) => q.sleeping).length;
  const ok = asleep >= bodies.length * 0.8;
  if (ok) pass++;
  const awake = bodies.filter((q) => !q.sleeping).map((q) => {
    const u = q.user as Record<string, number>;
    return `#${q.id} vox ${q.voxelCount} y ${q.py.toFixed(2)} |v| ${Math.hypot(q.vx, q.vy, q.vz).toFixed(3)} |w| ${Math.hypot(q.wx, q.wy, q.wz).toFixed(3)} contacts ${u.nContacts ?? 0} timer ${q.sleepTimer.toFixed(2)} noSleep ${q.noSleep.toFixed(2)}`;
  });
  // continue to find time to all asleep
  let t = 5;
  for (; t < 15 && d.physics.bodies.some((q) => !q.sleeping); t += 1 / 60) d.update(1 / 60);
  allAsleepT.push(t);
  console.log(`seed ${seed}: ${asleep}/${bodies.length} asleep ${ok ? 'PASS' : 'FAIL'} all-asleep ${t.toFixed(1)} s`);
  if (!ok && !process.env.QUIET) for (const a of awake) console.log('   ' + a);
}
console.log(`${pass}/${N} pass; all-asleep median ${allAsleepT.sort((a, b) => a - b)[Math.floor(N / 2)].toFixed(1)} s, max ${Math.max(...allAsleepT).toFixed(1)} s`);
