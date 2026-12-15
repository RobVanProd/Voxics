import * as THREE from 'three';
import { VoxelWorld, VS, INV_VS } from './engine/world';
import { generateIsland } from './game/island';
import { Game } from './game/game';
import { CLUBS } from './game/clubs';

const canvas = document.getElementById('view') as HTMLCanvasElement;
const island = generateIsland();
const { world, terrain } = island;
const tGen = island.ms.total;

const game = new Game(canvas, world, terrain);
const t1 = performance.now();
game.renderer.updateChunks(0, true);
const tMesh = performance.now() - t1;
game.player.x = 118; game.player.z = 140; game.player.y = terrain.heightAt(118, 140) + 0.1;
game.player.yaw = 0; game.player.pitch = 0;

let last = performance.now();
let acc = 0;
const DT = 1 / 60;
function frame(now: number): void {
  const dt = Math.min(0.1, (now - last) / 1000);
  last = now;
  acc += dt;
  let steps = 0;
  while (acc >= DT && steps < 4) {
    game.walkInput(DT);
    game.updateAim();
    if (game.input.clicked(0)) game.placeCharge();
    if (game.input.pressed('KeyF')) game.fire();
    if (game.input.pressed('KeyZ')) game.removeLastCharge();
    for (let i = 0; i < CLUBS.length; i++) if (game.input.pressed('Digit' + (i + 1))) game.clubIndex = i;
    game.step(DT);
    game.input.endFrame();
    acc -= DT;
    steps++;
  }
  game.updateCamera(dt);
  game.render(dt);
  requestAnimationFrame(frame);
}
canvas.addEventListener('click', () => game.input.lock());

(window as any).__vx = {
  game, THREE, island, tGen, tMesh, CLUBS,
  tp(x: number, y: number, z: number, yaw = 0, pitch = 0) { const p = game.player; p.x = x; p.y = y; p.z = z; p.yaw = yaw; p.pitch = pitch; },
  lookAt(x: number, y: number, z: number) {
    const p = game.player; const e = game.eye();
    const dx = x - e.x, dy = y - e.y, dz = z - e.z;
    p.yaw = Math.atan2(-dx, -dz); p.pitch = Math.atan2(dy, Math.hypot(dx, dz));
  },
  run(n: number) { let maxStep = 0, tot = 0; for (let i = 0; i < n; i++) { game.walkInput(DT); game.updateAim(); const t = performance.now(); game.step(DT); const e = performance.now() - t; tot += e; maxStep = Math.max(maxStep, e); } game.updateCamera(DT); game.render(DT); return { bodies: game.destruction.physics.bodies.length, active: game.destruction.physics.activeCount, chips: game.destruction.chips.n, stats: game.destruction.stats, analysisMs: +game.destruction.analysisMs.toFixed(1), maxStepMs: +maxStep.toFixed(1), avgStepMs: +(tot / n).toFixed(2) }; },
  sim(n: number) { for (let i = 0; i < n; i++) { game.walkInput(DT); game.updateAim(); game.step(DT); } },
  place(club: number) { game.clubIndex = club; game.updateAim(); return !!game.placeCharge(); },
  fire() { return game.fire().length; },
  cam(px: number, py: number, pz: number, tx: number, ty: number, tz: number) { game.cine = { pos: new THREE.Vector3(px, py, pz), look: new THREE.Vector3(tx, ty, tz), t: 0, dur: 1 }; game.renderer.camera.position.set(px, py, pz); game.renderer.camera.lookAt(tx, ty, tz); },
};
console.log('gen', tGen.toFixed(0), 'mesh', tMesh.toFixed(0), 'chunks', game.renderer.views.size);
requestAnimationFrame(frame);
