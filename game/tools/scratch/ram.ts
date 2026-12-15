import * as THREE from 'three';
import { generateIsland } from '../../src/game/island';
import { Destruction } from '../../src/engine/destruction';
import { Vehicles } from '../../src/game/vehicles';
import { SEA } from '../../src/game/island/plan';
const isl = generateIsland();
const d = new Destruction(isl.world, SEA);
const m = new THREE.MeshBasicMaterial();
const V = new Vehicles(isl.world, isl.terrain, d, m, m, { buggy: [[120, 0, 145, 0]], truck: [[140, 0, 145, 0]], skiff: [] },
  { canRam: (t) => !((t >= 1 && t <= 9) || t >= 21), toast: (s) => console.log('toast', s), thud: (s) => console.log('thud', s.toFixed(1)), ram: (x, y, z, s) => console.log('RAM', x.toFixed(1), y.toFixed(1), z.toFixed(1), 'speed', s.toFixed(1)) });
for (const v of V.list) {
  V.enter(v);
  v.speed = v.spec.maxSpeed * 0.9;
  for (let i = 0; i < 120; i++) { V.drive(1 / 60, 1, 0, false, 0); d.update(1 / 60); }
  console.log(v.kind, 'at', v.x.toFixed(1), v.z.toFixed(1), 'speed', v.speed.toFixed(2), 'bodies', d.physics.bodies.length, 'released', d.stats.released);
  V.exit();
}
