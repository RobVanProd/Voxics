import * as THREE from 'three';
import { generateIsland } from '/home/user/Voxics/game/src/game/island';
import { Destruction } from '/home/user/Voxics/game/src/engine/destruction';
import { Vehicles } from '/home/user/Voxics/game/src/game/vehicles';
import { SEA } from '/home/user/Voxics/game/src/game/island/plan';
const isl = generateIsland();
const d = new Destruction(isl.world, SEA);
const m = new THREE.MeshBasicMaterial();
const sp = isl.districts.spawns;
const V = new Vehicles(isl.world, isl.terrain, d, m, m,
  { buggy: sp.buggy.map((s, i) => [s[0], s[1], s[2], i === 0 ? -Math.PI / 2 : 0]), truck: sp.truck.map((s) => [s[0], s[1], s[2], +(process.env.YAW ?? 0)]), skiff: [] },
  { canRam: () => true, toast: (s) => console.log('toast', s), thud: (s) => console.log('thud', s.toFixed(1)) });
for (const v of V.list) console.log(v.kind, 'spawn', v.x, v.y.toFixed(2), v.z, 'terrain', isl.terrain.heightAt(v.x, v.z).toFixed(2));
const which = process.argv[2] || 'buggy';
const v = V.list.find((q) => q.kind === which)!;
V.enter(v);
const sweep = (V as any).sweep.bind(V);
for (let i = 0; i < 240; i++) {
  V.drive(1 / 60, 1, 0, false, 0);
  if (i % 20 === 0) {
    const hit = sweep(v, v.x + v.fwdX * 0.3, v.z + v.fwdZ * 0.3, 1);
    console.log(i, [v.x, v.y, v.z, v.speed, v.pitch].map((n) => n.toFixed(2)).join(' '), 'hit', hit ? `${hit} mat ${isl.world.get(hit[0], hit[1], hit[2])} y=${(hit[1] * 0.25).toFixed(2)}` : '-');
  }
}
