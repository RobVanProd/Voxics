// Demolition golf: the course state machine.
//
// travel -> intro (flyover) -> plan <-> firing -> settle -> (plan | result)
// Every charge detonated is a stroke. A hole is finished when the target's
// standing fraction drops to its downAt; then the green and the protected
// neighbours are judged with the same pure functions the headless
// solvability harness uses (score.ts), so harness results transfer.

import * as THREE from 'three';
import { Game, Charge, GameHooks } from './game';
import { Island } from './island';
import { HoleSpec } from './island/holes';
import { SEA } from './island/plan';
import { collectTagged, countStanding, fallenOf, evaluate, bakeEntries, bodyTagCount, BakedEntry, HoleResult } from './score';
import { BoxSnapshot, VS, INV_VS, TAG_ID_MASK, TAG_RUBBLE } from '../engine/world';
import { caddieLines } from './caddie';
import { CLUBS } from './clubs';
import { ramBlast, VehicleKind } from './vehicles';

export type Phase = 'title' | 'travel' | 'intro' | 'plan' | 'firing' | 'settle' | 'result' | 'finished' | 'free';

export interface HoleRecord {
  n: number;
  par: number;
  total: number | null;
  label: string;
  strokes: number;
  penalties: number;
  pickedUp: boolean;
  /** wall-clock seconds spent on this hole (travel to it included, pauses excluded) */
  time: number;
}

export interface CourseUI {
  toast(text: string, kind?: 'info' | 'good' | 'bad'): void;
  intro(h: HoleSpec, best: number | null): void;
  result(h: HoleSpec, r: HoleResult, pickedUp: boolean): void;
  finished(): void;
  hideCards(): void;
}

export interface CourseSound {
  score?(diff: number): void;
  ui?(kind: 'place' | 'deny' | 'arm' | 'start'): void;
}

interface Protected { tag: number; name: string; coords: Int32Array; initial: number; out: boolean }

// v2: eighteen holes (v1 bests were for the nine-hole course and do not carry over)
const STORE = 'keystone-isle-v2';
export const PICK_UP_OVER = 4;

interface Saved { bestTotal: number | null; holeBest: (number | null)[]; rounds: number }

function loadSaved(n: number): Saved {
  try {
    const s = JSON.parse(localStorage.getItem(STORE) || 'null');
    if (s && Array.isArray(s.holeBest)) return { bestTotal: s.bestTotal ?? null, holeBest: s.holeBest.slice(0, n).concat(Array(Math.max(0, n - s.holeBest.length)).fill(null)), rounds: s.rounds ?? 0 };
  } catch { /* storage unavailable */ }
  return { bestTotal: null, holeBest: Array(n).fill(null), rounds: 0 };
}

export class Course implements GameHooks {
  phase: Phase = 'title';
  holeIdx = 0;
  strokes = 0;
  records: HoleRecord[];
  saved: Saved;
  /** live state of the hole in play */
  target = new Int32Array(0);
  initial = 0;
  standingFrac = 1;
  prot: Protected[] = [];
  baked: BakedEntry[] = [];
  lastResult: HoleResult | null = null;
  phaseT = 0;
  private calm = 0;
  private settleTick = 0;
  private snap: BoxSnapshot | null = null;
  /** every hole's structure as built: voxel coordinates and materials, for the tee-off repair */
  private pristine: { coords: Int32Array; mats: Uint8Array }[] = [];
  private orbit = 0;
  private introY = 0;
  sound: CourseSound = {};
  /** world objects */
  readonly group = new THREE.Group();
  private beacon: THREE.Mesh;
  private beaconRing: THREE.Mesh;
  private targetMarker: THREE.Mesh;
  private greenLine: THREE.Line | null = null;
  private protBoxes: THREE.Box3Helper[] = [];
  private ghosts: THREE.Object3D[] = [];
  /** seconds until another ram can count as a stroke (one contact, one stroke) */
  private ramCool = 0;
  caddieShown = false;
  /** total strokes in free play, just for the HUD */
  freeShots = 0;

  constructor(readonly game: Game, readonly island: Island, readonly ui: CourseUI) {
    this.records = island.holes.map((h) => ({ n: h.n, par: h.par, total: null, label: '', strokes: 0, penalties: 0, pickedUp: false, time: 0 }));
    this.saved = loadSaved(island.holes.length);
    game.hooks.push(this);
    game.destruction.events.bake = (b) => { for (const e of bakeEntries(b)) this.baked.push(e); };
    for (const h of island.holes) {
      const coords = collectTagged(game.world, island.tagBox.get(h.targetTag)!, h.targetTag);
      const mats = new Uint8Array(coords.length / 3);
      for (let i = 0; i < mats.length; i++) mats[i] = game.world.get(coords[i * 3], coords[i * 3 + 1], coords[i * 3 + 2]);
      this.pristine.push({ coords, mats });
    }
    // tee beacon: a soft column of light the player can see from across the island
    const beamMat = new THREE.MeshBasicMaterial({ color: 0xffc23a, transparent: true, opacity: 0.2, depthWrite: false, blending: THREE.AdditiveBlending, side: THREE.DoubleSide, fog: false });
    this.beacon = new THREE.Mesh(new THREE.CylinderGeometry(0.55, 0.9, 70, 16, 1, true), beamMat);
    this.beacon.renderOrder = 20;
    this.beaconRing = new THREE.Mesh(new THREE.RingGeometry(2.6, 3.2, 40), new THREE.MeshBasicMaterial({ color: 0xffe27a, transparent: true, opacity: 0.7, depthWrite: false, side: THREE.DoubleSide }));
    this.beaconRing.rotation.x = -Math.PI / 2;
    this.targetMarker = new THREE.Mesh(new THREE.OctahedronGeometry(1.1, 0), new THREE.MeshBasicMaterial({ color: 0xff5a3c, transparent: true, opacity: 0.85, depthTest: false, fog: false }));
    this.targetMarker.scale.set(0.8, 1.4, 0.8);
    this.targetMarker.renderOrder = 40;
    this.group.add(this.beacon, this.beaconRing, this.targetMarker);
    game.renderer.scene.add(this.group);
    this.showMarkers();
  }

  get hole(): HoleSpec { return this.island.holes[this.holeIdx]; }
  get coursePar(): number { return this.island.holes.reduce((a, h) => a + h.par, 0); }
  /** round clock: real seconds, called by the app only while the round runs and is not paused */
  clock(dt: number): void {
    if (this.phase === 'title' || this.phase === 'finished' || this.phase === 'free') return;
    this.records[this.holeIdx].time += dt;
  }
  get roundTime(): number { return this.records.reduce((a, r) => a + r.time, 0); }

  get playing(): boolean { return this.phase === 'plan' || this.phase === 'firing' || this.phase === 'settle'; }

  /** running score relative to par over finished holes */
  toPar(): { total: number; par: number; played: number } {
    let total = 0, par = 0, played = 0;
    for (const r of this.records) if (r.total !== null) { total += r.total; par += r.par; played++; }
    return { total, par, played };
  }

  teePos(h = this.hole): THREE.Vector3 {
    const [x, z] = h.tee;
    return new THREE.Vector3(x, this.surfaceAt(x, z), z);
  }

  /** walkable surface: first solid voxel scanning down from a few metres above the terrain */
  surfaceAt(x: number, z: number, above = 6): number {
    const w = this.game.world;
    const vx = Math.floor(x * INV_VS), vz = Math.floor(z * INV_VS);
    const top = Math.min(w.ny - 1, Math.floor((this.island.terrain.heightAt(x, z) + above) * INV_VS));
    for (let y = top; y >= 0; y--) if (w.solid(vx, y, vz)) return (y + 1) * VS;
    return this.island.terrain.heightAt(x, z);
  }

  /** highest solid voxel in a column (camera clearance) */
  columnTop(x: number, z: number): number {
    const w = this.game.world;
    const vx = Math.floor(x * INV_VS), vz = Math.floor(z * INV_VS);
    for (let y = w.ny - 1; y >= 0; y--) if (w.get(vx, y, vz) !== 0) return (y + 1) * VS;
    return 0;
  }

  /** centre of the target's bounding box, metres */
  targetCentre(h = this.hole): THREE.Vector3 {
    const b = this.island.tagBox.get(h.targetTag);
    if (!b) return new THREE.Vector3(...h.marker);
    return new THREE.Vector3((b[0] + b[3] + 1) * VS / 2, (b[1] + b[4] + 1) * VS / 2, (b[2] + b[5] + 1) * VS / 2);
  }

  // ------------------------------------------------------------------ flow

  startCourse(): void {
    for (const r of this.records) { r.total = null; r.label = ''; r.strokes = 0; r.penalties = 0; r.pickedUp = false; r.time = 0; }
    this.holeIdx = 0;
    this.enterTravel();
    this.sound.ui?.('start');
  }

  startFree(): void {
    this.phase = 'free';
    this.freeShots = 0;
    this.clearHoleVisuals();
    this.showMarkers();
    this.game.cine = null;
    this.ui.hideCards();
  }

  private enterTravel(): void {
    this.phase = 'travel';
    this.phaseT = 0;
    this.game.cine = null;
    this.clearHoleVisuals();
    this.showMarkers();
    this.ui.hideCards();
  }

  /** player reached the tee */
  beginHole(): void {
    const h = this.hole;
    const w = this.game.world;
    const swept = this.sweepGreen(h);
    const repaired = this.repairTarget(h);
    this.snap = w.snapshot(...h.region);
    const tb = this.island.tagBox.get(h.targetTag)!;
    this.target = collectTagged(w, tb, h.targetTag);
    this.initial = this.target.length / 3;
    this.standingFrac = 1;
    this.prot = h.protect.map((p) => {
      const coords = collectTagged(w, this.island.tagBox.get(p.tag)!, p.tag);
      return { tag: p.tag, name: p.name, coords, initial: coords.length / 3, out: false };
    });
    this.baked = this.baked.filter((e) => e.tag !== h.targetTag);
    this.strokes = 0;
    this.lastResult = null;
    this.phase = 'intro';
    this.phaseT = 0;
    const tee = this.teePos();
    this.orbit = Math.atan2(tee.x - h.marker[0], tee.z - h.marker[2]);
    this.introY = 0;
    this.game.clearCharges();
    this.showHoleVisuals();
    this.ui.intro(h, this.saved.holeBest[this.holeIdx]);
    if (repaired > 0) this.ui.toast(`The ground crew has made good earlier damage to ${h.name.replace(/^The /, 'the ')} (${repaired} voxels)${swept > 200 ? ' and cleared the green' : ''}.`, 'info');
    else if (swept > 200) this.ui.toast(`The ground crew has cleared the green of earlier wreckage (${swept} voxels).`, 'info');
  }

  /**
   * Every hole starts with its structure as built. Debris from an earlier
   * hole can chip a later target: hole 7's conveyor used to land on hole 15's
   * hopper, and the 10 rim voxels it took cut hole 15's par rate on a fresh
   * island from 16/16 to 4/16 seeds. At tee-off any voxel of the target that
   * is missing, or buried under settled rubble, is put back, and loose
   * wreckage of the target or sitting in it is removed. Returns the voxels
   * put back; nothing is touched when the target is intact.
   */
  private repairTarget(h: HoleSpec): number {
    const p = this.pristine[this.holeIdx], w = this.game.world, d = this.game.destruction;
    const tag = h.targetTag;
    let n = 0;
    for (let i = 0; i < p.mats.length; i++) {
      const x = p.coords[i * 3], y = p.coords[i * 3 + 1], z = p.coords[i * 3 + 2];
      if (w.get(x, y, z) === p.mats[i] && w.getTag(x, y, z) === tag) continue;
      if (w.get(x, y, z) !== 0 && !(w.getTag(x, y, z) & TAG_RUBBLE)) continue; // never overwrite standing work
      w.set(x, y, z, p.mats[i], tag);
      n++;
    }
    if (n === 0) return 0;
    // its old wreckage, and anything loose inside its box, goes
    const b = this.island.tagBox.get(tag)!;
    const inBox = (x: number, y: number, z: number) => x >= b[0] * VS - 2 && x <= (b[3] + 1) * VS + 2 && y >= b[1] * VS - 2 && y <= (b[4] + 1) * VS + 2 && z >= b[2] * VS - 2 && z <= (b[5] + 1) * VS + 2;
    for (const body of [...d.physics.bodies]) {
      if (body.user.keep || body.kinematic) continue;
      if (bodyTagCount(body, tag) > 0 || inBox(body.px, body.py, body.pz)) d.physics.remove(body);
    }
    const [x0, y0, z0, x1, y1, z1] = h.region;
    for (let y = y0; y <= y1; y++) for (let z = z0; z <= z1; z++) for (let x = x0; x <= x1; x++)
      if (w.getTag(x, y, z) === (TAG_RUBBLE | tag) && w.get(x, y, z)) w.set(x, y, z, 0, 0);
    return n;
  }

  /**
   * Wreckage from earlier holes that lies on this hole's green is cleared at
   * tee-off: loose bodies of course structures whose centre is over the green
   * and their settled rubble (TAG_RUBBLE) inside its box. Without it, holes that share a drop zone
   * (7 and 15 share the quarry pit) are scored on top of each other's
   * debris. Standing structures, terrain and this hole's target are never
   * touched; the physics is not involved. Returns the voxels cleared.
   */
  private sweepGreen(h: HoleSpec): number {
    const g = h.green, w = this.game.world, d = this.game.destruction;
    const [, ry0, , , ry1] = h.region;
    let n = 0;
    // only wreckage of course structures (tags 1-49): untagged loose scenery,
    // such as the boats moored in the harbour, stays where it is
    const course = (b: { tag: number; tags: Uint8Array | null }) => {
      const t0 = b.tag & TAG_ID_MASK;
      if (t0 >= 1 && t0 < 50) return true;
      if (b.tags) for (let i = 0; i < b.tags.length; i++) { const t = b.tags[i] & TAG_ID_MASK; if (t >= 1 && t < 50) return true; }
      return false;
    };
    for (const b of [...d.physics.bodies]) {
      if (b.user.keep || b.kinematic || !course(b)) continue;
      if (b.px >= g.x0 && b.px <= g.x1 && b.pz >= g.z0 && b.pz <= g.z1) { n += b.voxelCount; d.physics.remove(b); }
    }
    const x0 = Math.floor(g.x0 * INV_VS), x1 = Math.floor(g.x1 * INV_VS), z0 = Math.floor(g.z0 * INV_VS), z1 = Math.floor(g.z1 * INV_VS);
    for (let z = z0; z <= z1; z++) for (let x = x0; x <= x1; x++) for (let y = ry0; y <= ry1; y++) {
      const t = w.getTag(x, y, z);
      const id = t & TAG_ID_MASK;
      if ((t & TAG_RUBBLE) && id >= 1 && id < 50 && id !== h.targetTag && w.get(x, y, z)) { w.set(x, y, z, 0, 0); n++; }
    }
    d.chips.clearBox(g.x0, ry0 * VS, g.z0, g.x1, ry1 * VS, g.z1);
    this.baked = this.baked.filter((e) => e.tag === h.targetTag || e.x < g.x0 || e.x > g.x1 || e.z < g.z0 || e.z > g.z1);
    return n;
  }

  /** leave the intro card and play */
  play(): void {
    if (this.phase !== 'intro') return;
    const h = this.hole;
    const p = this.game.player;
    const tee = this.teePos();
    // step up to the tee: the same framing every time
    this.game.leaveVehicle?.();
    p.x = tee.x; p.z = tee.z; p.y = tee.y + 0.05; p.vx = p.vy = p.vz = 0;
    if (h.ram && h.truckAt) this.game.parkVehicle?.(h.ram, h.truckAt[0], h.truckAt[1], h.truckAt[2]);
    const tc = this.targetCentre(h);
    const dx = tc.x - p.x, dz = tc.z - p.z;
    p.yaw = Math.atan2(-dx, -dz);
    p.pitch = Math.max(-0.6, Math.min(0.5, Math.atan2(tc.y - (p.y + 1.6), Math.hypot(dx, dz))));
    this.game.cine = null;
    this.phase = 'plan';
    this.phaseT = 0;
    this.ui.hideCards();
  }

  /** replay the hole from its pristine state */
  retry(): void {
    if (!this.snap) return;
    const h = this.hole;
    const d = this.game.destruction;
    const [x0, y0, z0, x1, y1, z1] = h.region;
    d.clearBox(x0 * VS - 30, y0 * VS - 30, z0 * VS - 30, x1 * VS + 30, y1 * VS + 30, z1 * VS + 30);
    this.game.world.restore(this.snap);
    this.game.clearCharges();
    this.game.firing.length = 0;
    this.baked = this.baked.filter((e) => e.tag !== h.targetTag);
    const r = this.records[this.holeIdx];
    r.total = null; r.label = ''; r.strokes = 0; r.penalties = 0; r.pickedUp = false;
    this.phase = 'intro';
    this.play();
    this.strokes = 0;
    this.standingFrac = 1;
    for (const p of this.prot) p.out = false;
    this.showHoleVisuals();
    this.ui.toast(`Hole ${h.n} reset. Strokes back to 0.`, 'info');
  }

  /** give up on the hole (also how a hole is skipped): scored as par + 4 */
  pickUp(): void {
    if (this.phase !== 'plan') return;
    this.judge(true);
  }

  next(): void {
    if (this.phase !== 'result') return;
    if (this.holeIdx + 1 >= this.island.holes.length) {
      this.phase = 'finished';
      this.clearHoleVisuals();
      this.game.cine = null;
      const tp = this.toPar();
      if (tp.played === this.island.holes.length) {
        this.saved.rounds++;
        if (this.saved.bestTotal === null || tp.total < this.saved.bestTotal) this.saved.bestTotal = tp.total;
        this.save();
      }
      this.ui.finished();
      return;
    }
    this.holeIdx++;
    this.enterTravel();
  }

  /** skip to a given hole's tee (menu / fast travel) */
  travelTo(idx: number, teleport: boolean): void {
    if (this.playing) return;
    this.holeIdx = Math.max(0, Math.min(this.island.holes.length - 1, idx));
    this.enterTravel();
    if (teleport) {
      const tee = this.teePos();
      this.game.leaveVehicle?.();
      const p = this.game.player;
      const h = this.hole;
      // a few metres short of the tee, facing the target
      const dx = h.marker[0] - tee.x, dz = h.marker[2] - tee.z, l = Math.hypot(dx, dz) || 1;
      p.x = tee.x - (dx / l) * 4; p.z = tee.z - (dz / l) * 4;
      p.y = this.island.terrain.heightAt(p.x, p.z) + 0.5;
      p.yaw = Math.atan2(-dx, -dz); p.pitch = 0;
    }
  }

  // ------------------------------------------------------------- game hooks

  canPlace(x: number, y: number, z: number): boolean {
    if (this.phase === 'free') return true;
    if (this.phase === 'plan') {
      const [x0, y0, z0, x1, y1, z1] = this.hole.region;
      const vx = x * INV_VS, vy = y * INV_VS, vz = z * INV_VS;
      if (vx < x0 || vx > x1 || vy < y0 || vy > y1 || vz < z0 || vz > z1) {
        this.ui.toast('Outside this hole. Charges go on the condemned structure.', 'bad');
        this.sound.ui?.('deny');
        return false;
      }
      this.sound.ui?.('place');
      return true;
    }
    if (this.phase === 'travel') this.ui.toast(`Charges are for the course. Head to the tee of hole ${this.hole.n}.`, 'bad');
    this.sound.ui?.('deny');
    return false;
  }

  onFire(charges: Charge[]): void {
    if (this.phase === 'free') { this.freeShots += charges.length; return; }
    if (this.phase !== 'plan') return;
    this.strokes += charges.length;
    this.phase = 'firing';
    this.phaseT = 0;
    this.removeGhosts();
    const c = this.hole.cam;
    this.game.cine = { pos: new THREE.Vector3(...c.pos), look: new THREE.Vector3(...c.look), t: 0, dur: 1 };
    this.sound.ui?.('arm');
  }

  /**
   * May this vehicle ram a voxel carrying this tag? Free play: anything.
   * On the course the condemned structure of a ram hole takes the matching
   * vehicle while the hole is in play; every other hole's structure and every
   * protected building (tags >= 21, the boats included) bounce the vehicle.
   * Untagged scenery stays rammable.
   */
  canRam(tag: number, kind: VehicleKind): boolean {
    if (this.phase === 'free') return true;
    if (tag >= 21) return false;
    if (tag >= 1 && tag <= 18) {
      const h = this.hole;
      return tag === h.n && h.ram === kind && (this.phase === 'plan' || this.phase === 'settle');
    }
    return true;
  }

  /**
   * A ram landed. On a ram hole a ram whose blast reaches the target is a
   * stroke, like a charge: the hole goes to settle and is judged as usual.
   */
  onRam(x: number, y: number, z: number, speed: number, kind: VehicleKind): void {
    if (this.phase !== 'plan' && this.phase !== 'settle') return;
    const h = this.hole;
    if (h.ram !== kind || this.ramCool > 0) return;
    const r = ramBlast(kind, speed, 0, 0).radius;
    const w = this.game.world, n = Math.ceil(r * INV_VS);
    const cx = Math.floor(x * INV_VS), cy = Math.floor(y * INV_VS), cz = Math.floor(z * INV_VS);
    let hit = false;
    for (let dy = -n; dy <= n && !hit; dy++) for (let dz = -n; dz <= n && !hit; dz++) for (let dx = -n; dx <= n; dx++) {
      if ((w.getTag(cx + dx, cy + dy, cz + dz) & TAG_ID_MASK) === h.n) { hit = true; break; }
    }
    // the blast has already removed what it reached: a hit on the last voxel of a leg leaves no tag behind,
    // so a ram whose centre sat inside the structure's box also counts
    if (!hit) {
      const b = this.island.tagBox.get(h.n);
      if (b && cx >= b[0] - n && cx <= b[3] + n && cy >= b[1] - n && cy <= b[4] + n && cz >= b[2] - n && cz <= b[5] + n) hit = true;
    }
    if (!hit) return;
    this.strokes += 1;
    this.ramCool = 1.2;
    this.removeGhosts();
    if (this.phase === 'plan') this.sound.ui?.('arm');
    this.phase = 'settle';
    this.phaseT = 0;
    this.calm = 0;
  }

  update(dt: number): void {
    this.phaseT += dt;
    this.ramCool = Math.max(0, this.ramCool - dt);
    const g = this.game;
    switch (this.phase) {
      case 'travel': {
        const tee = this.teePos();
        const pos = g.vehiclePos?.() ?? new THREE.Vector3(g.player.x, g.player.y, g.player.z);
        if (Math.hypot(pos.x - tee.x, pos.z - tee.z) < 7 && Math.abs(pos.y - tee.y) < 6) this.beginHole();
        break;
      }
      case 'intro': {
        const h = this.hole;
        this.orbit += dt * 0.16;
        const tc = this.targetCentre(h);
        const r = 42;
        const pos = new THREE.Vector3(tc.x + Math.sin(this.orbit) * r, tc.y + 16, tc.z + Math.cos(this.orbit) * r);
        // keep clear of roofs and hills under the orbit and halfway in
        let clear = 0;
        for (const f of [1, 0.75, 0.5]) clear = Math.max(clear, this.columnTop(tc.x + Math.sin(this.orbit) * r * f, tc.z + Math.cos(this.orbit) * r * f) + 9);
        this.introY = Math.max(this.introY - dt * 2, clear, pos.y);
        pos.y = this.introY;
        if (!g.cine) g.cine = { pos, look: tc.clone(), t: 0, dur: 1 };
        else { g.cine.pos.copy(pos); g.cine.look.copy(tc); }
        break;
      }
      case 'firing':
        if (g.firing.length === 0) { this.phase = 'settle'; this.phaseT = 0; this.calm = 0; }
        break;
      case 'settle': {
        if (++this.settleTick % 4) break;
        const f = fallenOf(g.destruction.physics.bodies, this.baked, this.hole.targetTag, this.hole.green);
        this.calm = f.moving === 0 ? this.calm + dt * 4 : 0;
        if ((this.calm > 1.5 && this.phaseT > 2.5) || this.phaseT > 16) this.judge(false);
        break;
      }
    }
    // marker animation
    const t = g.time;
    this.targetMarker.visible = this.phase === 'travel' || this.phase === 'plan';
    this.targetMarker.position.y = (this.targetMarker.userData.baseY ?? 0) + Math.sin(t * 2) * 0.4;
    this.targetMarker.rotation.y = t * 1.2;
    // the beacon fades out as you reach it so it never blinds the view
    const cam = g.renderer.camera.position;
    const bd = Math.hypot(cam.x - this.beacon.position.x, cam.z - this.beacon.position.z);
    const fade = Math.max(0, Math.min(1, (bd - 10) / 45));
    (this.beacon.material as THREE.MeshBasicMaterial).opacity = (0.2 + Math.sin(t * 3) * 0.05) * fade;
    this.beacon.visible = this.phase === 'travel' && fade > 0.01;
    this.beaconRing.visible = this.phase === 'travel';
  }

  /** measure the target, the green and the neighbours */
  measure(): HoleResult {
    const h = this.hole;
    const w = this.game.world;
    const standing = countStanding(w, this.target, h.targetTag);
    const fallen = fallenOf(this.game.destruction.physics.bodies, this.baked, h.targetTag, h.green);
    return evaluate(h, this.strokes, standing, this.initial, fallen,
      this.prot.map((p) => ({ name: p.name, initial: p.initial, standing: countStanding(w, p.coords, p.tag) })));
  }

  private judge(pickUp: boolean): void {
    const h = this.hole;
    const res = this.measure();
    this.standingFrac = res.standingFrac;
    // newly out-of-bounds neighbours are announced as they happen
    for (const p of res.penalties) {
      if (!p.reason.startsWith('Out of bounds')) continue;
      const pr = this.prot.find((q) => p.reason.includes(q.name));
      if (pr && !pr.out) { pr.out = true; this.ui.toast(`${p.reason} (+2)`, 'bad'); }
    }
    if (res.down || pickUp || this.strokes >= h.par + PICK_UP_OVER) {
      let pickedUp = false;
      if (!res.down) {
        pickedUp = true;
        res.total = h.par + PICK_UP_OVER;
        res.diff = PICK_UP_OVER;
        res.label = 'Picked up';
      }
      this.finishHole(res, pickedUp);
      return;
    }
    this.phase = 'plan';
    this.phaseT = 0;
    this.game.cine = null;
    const pct = Math.round(res.standingFrac * 100), need = Math.round(h.downAt * 100);
    this.ui.toast(`Still standing: ${pct}% (down at ${need}%). Line up the next shot.`, 'info');
  }

  private finishHole(res: HoleResult, pickedUp: boolean): void {
    const r = this.records[this.holeIdx];
    r.total = res.total; r.label = res.label; r.strokes = res.strokes; r.pickedUp = pickedUp;
    r.penalties = res.penalties.reduce((a, p) => a + p.strokes, 0);
    this.lastResult = res;
    if (!pickedUp) {
      const b = this.saved.holeBest[this.holeIdx];
      if (b === null || res.total < b) this.saved.holeBest[this.holeIdx] = res.total;
      this.save();
    }
    this.phase = 'result';
    this.phaseT = 0;
    this.removeGhosts();
    this.sound.score?.(pickedUp ? 9 : res.diff);
    this.ui.result(this.hole, res, pickedUp);
  }

  private save(): void {
    try { localStorage.setItem(STORE, JSON.stringify(this.saved)); } catch { /* ignore */ }
  }

  // ---------------------------------------------------------------- visuals

  private showMarkers(): void {
    const travel = this.phase === 'travel';
    const tee = this.teePos();
    this.beacon.visible = travel;
    this.beaconRing.visible = travel;
    this.beacon.position.set(tee.x, tee.y + 35, tee.z);
    this.beaconRing.position.set(tee.x, tee.y + 0.15, tee.z);
    const h = this.hole;
    this.targetMarker.visible = travel || this.playing || this.phase === 'intro';
    this.targetMarker.position.set(h.marker[0], h.marker[1] + 6, h.marker[2]);
    this.targetMarker.userData.baseY = h.marker[1] + 6;
  }

  private showHoleVisuals(): void {
    this.clearHoleVisuals();
    this.showMarkers();
    const h = this.hole;
    const t = this.island.terrain;
    const gr = h.green;
    const pts: THREE.Vector3[] = [];
    const yAt = (x: number, z: number) => Math.max(t.heightAt(x, z), SEA) + 0.35;
    const edge = (ax: number, az: number, bx: number, bz: number) => {
      const n = Math.max(2, Math.ceil(Math.hypot(bx - ax, bz - az)));
      for (let i = 0; i < n; i++) { const f = i / n; const x = ax + (bx - ax) * f, z = az + (bz - az) * f; pts.push(new THREE.Vector3(x, yAt(x, z), z)); }
    };
    edge(gr.x0, gr.z0, gr.x1, gr.z0); edge(gr.x1, gr.z0, gr.x1, gr.z1); edge(gr.x1, gr.z1, gr.x0, gr.z1); edge(gr.x0, gr.z1, gr.x0, gr.z0);
    pts.push(pts[0].clone());
    this.greenLine = new THREE.Line(new THREE.BufferGeometry().setFromPoints(pts), new THREE.LineBasicMaterial({ color: 0x8dff8a, transparent: true, opacity: 0.9 }));
    this.greenLine.renderOrder = 25;
    this.group.add(this.greenLine);
    for (const p of h.protect) {
      const b = this.island.tagBox.get(p.tag);
      if (!b) continue;
      const box = new THREE.Box3(new THREE.Vector3(b[0] * VS, b[1] * VS, b[2] * VS), new THREE.Vector3((b[3] + 1) * VS, (b[4] + 1) * VS, (b[5] + 1) * VS));
      const helper = new THREE.Box3Helper(box, new THREE.Color(0xff6a5a));
      (helper.material as THREE.LineBasicMaterial).transparent = true;
      (helper.material as THREE.LineBasicMaterial).opacity = 0.4;
      this.protBoxes.push(helper);
      this.group.add(helper);
    }
  }

  private clearHoleVisuals(): void {
    if (this.greenLine) { this.group.remove(this.greenLine); this.greenLine.geometry.dispose(); this.greenLine = null; }
    for (const b of this.protBoxes) { this.group.remove(b); b.geometry.dispose(); }
    this.protBoxes = [];
    this.removeGhosts();
  }

  /** the caddie's suggestion as ghost charges (free, but it is a spoiler) */
  toggleCaddie(): void {
    if (this.phase !== 'plan') return;
    if (this.ghosts.length) { this.removeGhosts(); return; }
    const lines = caddieLines(this.hole, this.island.terrain);
    if (!lines.length) return;
    const line = lines[0];
    for (const c of line.charges) {
      if (c.club === 'ram') {
        const d = c.dir ?? [0, 0, -1];
        const rb = ramBlast('truck', c.speed ?? 8, d[0], d[2]);
        const m = new THREE.Mesh(new THREE.SphereGeometry(rb.radius, 18, 12), new THREE.MeshBasicMaterial({ color: 0xffb020, transparent: true, opacity: 0.35, depthTest: false, depthWrite: false }));
        m.position.set(c.x, c.y, c.z);
        m.renderOrder = 45;
        // the arrow shows the way the truck must be travelling when it hits
        const a = new THREE.ArrowHelper(new THREE.Vector3(d[0], 0, d[2]).normalize(), new THREE.Vector3(c.x - d[0] * 5, c.y, c.z - d[2] * 5), 4.2, 0xffb020, 1.1, 0.7);
        a.traverse((o) => { const mm = (o as THREE.Mesh).material as THREE.Material | undefined; if (mm) { mm.depthTest = false; mm.transparent = true; mm.opacity = 0.7; } o.renderOrder = 45; });
        this.ghosts.push(m, a);
        this.group.add(m, a);
        continue;
      }
      const club = CLUBS.find((k) => k.id === c.club)!;
      const m = new THREE.Mesh(new THREE.SphereGeometry(club.radius, 18, 12), new THREE.MeshBasicMaterial({ color: club.color, transparent: true, opacity: 0.35, depthTest: false, depthWrite: false }));
      m.position.set(c.x, c.y, c.z);
      m.renderOrder = 45;
      this.ghosts.push(m);
      this.group.add(m);
    }
    this.caddieShown = true;
    // "two truck rams", "three Drivers", "two Irons and a Wedge"
    const counts = new Map<string, number>();
    for (const c of line.charges) {
      const name = c.club === 'ram' ? 'truck ram' : CLUBS.find((k) => k.id === c.club)!.name;
      counts.set(name, (counts.get(name) ?? 0) + 1);
    }
    const words = ['', 'a', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight'];
    const parts = [...counts].map(([name, n]) => `${words[n] ?? n} ${name}${n > 1 ? 's' : ''}`);
    const list = parts.length > 1 ? `${parts.slice(0, -1).join(', ')} and ${parts[parts.length - 1]}` : parts[0];
    this.ui.toast(`Caddie: "${this.hole.tip}" The ghosts show ${list}.`, 'info');
  }

  private removeGhosts(): void {
    for (const g of this.ghosts) {
      this.group.remove(g);
      g.traverse((o) => { const m = o as THREE.Mesh; m.geometry?.dispose(); (m.material as THREE.Material | undefined)?.dispose(); });
    }
    this.ghosts = [];
  }
}
