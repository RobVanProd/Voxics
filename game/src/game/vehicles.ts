// Vehicles: the club buggy, the works truck and the harbour skiff.
//
// Arcade controllers, not rigid bodies: wheels sample the voxel columns under
// them, the chassis box is swept against voxels, and a fast hit on untagged
// scenery carves it with a small blast (structures then fail through the
// normal structural analysis). Course targets and protected buildings are
// never carved by a vehicle while the course is being played.

import * as THREE from 'three';
import { VoxelWorld, VS, INV_VS, TAG_ID_MASK } from '../engine/world';
import { M, isAnchor } from '../engine/materials';
import { Destruction } from '../engine/destruction';
import { buildVoxelObject } from '../render/dynamic';
import { SEA } from './island/plan';
import { Terrain } from './island/terrain';

export type VehicleKind = 'buggy' | 'truck' | 'skiff';

interface Spec {
  name: string;
  len: number; wid: number; hgt: number;
  maxSpeed: number; reverse: number; accel: number; brake: number;
  steerRate: number; grip: number;
  mass: number;
  ramSpeed: number; ramRadius: number; ramPower: number;
  cam: { dist: number; height: number };
}

export const SPECS: Record<VehicleKind, Spec> = {
  buggy: { name: 'Club buggy', len: 2.5, wid: 1.5, hgt: 2.0, maxSpeed: 15, reverse: 5, accel: 7, brake: 14, steerRate: 1.9, grip: 7, mass: 450, ramSpeed: 8, ramRadius: 0.65, ramPower: 2500, cam: { dist: 6.5, height: 2.6 } },
  truck: { name: 'Works truck', len: 4.75, wid: 2.25, hgt: 2.75, maxSpeed: 13, reverse: 4, accel: 4.5, brake: 10, steerRate: 1.25, grip: 6, mass: 4200, ramSpeed: 5, ramRadius: 1.05, ramPower: 7000, cam: { dist: 9.5, height: 3.6 } },
  skiff: { name: 'Harbour skiff', len: 4.0, wid: 1.75, hgt: 1.4, maxSpeed: 11, reverse: 3, accel: 4, brake: 4, steerRate: 1.1, grip: 1.6, mass: 350, ramSpeed: 99, ramRadius: 0, ramPower: 0, cam: { dist: 8, height: 3.2 } },
};

/** The blast a vehicle makes when it rams at `speed` heading (fx, fz). The
 *  caddie harness (tools/holes-check.ts) uses the same function, so a ram
 *  line verified headless is the blast the game makes for that speed. */
export function ramBlast(kind: VehicleKind, speed: number, fx: number, fz: number): { radius: number; power: number; opts: { terrainFactor: number; push: [number, number, number]; pushImpulse: number } } {
  const s = SPECS[kind];
  return { radius: s.ramRadius * Math.min(1.5, speed / s.ramSpeed), power: s.ramPower, opts: { terrainFactor: 0, push: [fx, 0.1, fz], pushImpulse: s.ramPower * 0.6 } };
}

/** voxel model, local forward is -z, origin at the bottom centre */
function model(kind: VehicleKind): { grid: Uint8Array; sx: number; sy: number; sz: number } {
  const dims = { buggy: [6, 8, 10], truck: [9, 11, 19], skiff: [7, 6, 16] }[kind];
  const [sx, sy, sz] = dims;
  const grid = new Uint8Array(sx * sy * sz);
  const put = (x: number, y: number, z: number, m: number) => {
    if (x >= 0 && y >= 0 && z >= 0 && x < sx && y < sy && z < sz) grid[x + sx * (z + sz * y)] = m;
  };
  const box = (x0: number, y0: number, z0: number, x1: number, y1: number, z1: number, m: number) => {
    for (let y = y0; y <= y1; y++) for (let z = z0; z <= z1; z++) for (let x = x0; x <= x1; x++) put(x, y, z, m);
  };
  if (kind === 'buggy') {
    for (const [x, z] of [[0, 1], [5, 1], [0, 7], [5, 7]]) box(x, 0, z, x, 1, z + 1, M.BLACK);
    box(0, 1, 0, 5, 2, 9, M.PAINT_W); // tub
    box(1, 3, 6, 4, 3, 8, M.WOOD_DARK); // bench
    box(1, 4, 8, 4, 5, 8, M.WOOD_DARK); // backrest
    box(1, 3, 0, 4, 3, 1, M.PAINT_W); // bonnet
    put(1, 3, 0, M.LAMP); put(4, 3, 0, M.LAMP);
    for (const [x, z] of [[0, 2], [5, 2], [0, 9], [5, 9]]) box(x, 3, z, x, 6, z, M.STEEL);
    box(0, 7, 2, 5, 7, 9, M.SHEET_GREEN); // canopy
    box(1, 3, 2, 4, 4, 2, M.GLASS); // windscreen
    box(1, 3, 9, 2, 4, 9, M.STEEL_W); // bag rack
  } else if (kind === 'truck') {
    for (const [x, z] of [[0, 2], [8, 2], [0, 13], [8, 13], [0, 15], [8, 15]]) box(x, 0, z, x, 2, z + 1, M.BLACK);
    box(0, 2, 0, 8, 3, 18, M.STEEL); // chassis
    box(0, 4, 0, 8, 9, 5, M.STEEL_YELLOW); // cab
    box(1, 6, 0, 7, 8, 0, M.GLASS); // windscreen
    box(0, 6, 1, 0, 8, 4, M.GLASS); box(8, 6, 1, 8, 8, 4, M.GLASS);
    box(1, 10, 1, 7, 10, 4, M.STEEL_YELLOW); // roof
    put(2, 10, 2, M.LAMP); put(6, 10, 2, M.LAMP); // beacons
    put(1, 4, 0, M.LAMP); put(7, 4, 0, M.LAMP);
    box(0, 4, 7, 8, 4, 18, M.STEEL); // bed
    box(0, 5, 7, 0, 6, 18, M.RUST); box(8, 5, 7, 8, 6, 18, M.RUST); box(0, 5, 18, 8, 6, 18, M.RUST);
    box(2, 5, 9, 6, 6, 13, M.GRAVEL); // a load of gravel
  } else {
    // hull: tapered bow at z=0
    for (let z = 0; z < sz; z++) {
      const half = z < 4 ? 1 + Math.floor(z * 0.75) : 3;
      const x0 = 3 - half, x1 = 3 + half;
      box(x0, 0, z, x1, 0, z, z < 3 ? M.HULL_W : M.HULL_B);
      box(x0, 1, z, x0, 2, z, M.HULL_W); box(x1, 1, z, x1, 2, z, M.HULL_W);
      put(x0, 1, z, M.HULL_R); put(x1, 1, z, M.HULL_R);
      if (z === 0 || z === sz - 1) box(x0, 1, z, x1, 2, z, M.HULL_W);
    }
    box(1, 1, 5, 5, 1, 5, M.WOOD_PALE); box(1, 1, 10, 5, 1, 10, M.WOOD_PALE); // thwarts
    box(1, 1, 1, 5, 1, 13, M.WOOD); // floorboards
    box(3, 1, 15, 3, 4, 15, M.BLACK); box(3, 4, 14, 3, 4, 15, M.BLACK); // outboard
    put(3, 3, 0, M.LAMP);
  }
  return { grid, sx, sy, sz };
}

export class Vehicle {
  x = 0; y = 0; z = 0;
  yaw = 0; pitch = 0; roll = 0;
  speed = 0; // along the heading, m/s
  slip = 0; // lateral, m/s
  vy = 0;
  steer = 0;
  throttle = 0;
  readonly spec: Spec;
  readonly root = new THREE.Group();
  occupied = false;
  airborne = false;
  bump = 0;
  /** seconds before this vehicle can ram again: one run, one hit */
  ramCool = 0;

  constructor(readonly kind: VehicleKind, opaque: THREE.Material, glass: THREE.Material) {
    this.spec = SPECS[kind];
    const m = model(kind);
    const obj = buildVoxelObject(m.grid, m.sx, m.sy, m.sz, opaque, glass);
    obj.position.set(-m.sx * VS / 2, 0, -m.sz * VS / 2);
    this.root.add(obj);
    this.root.rotation.order = 'YXZ';
  }

  get fwdX(): number { return -Math.sin(this.yaw); }
  get fwdZ(): number { return -Math.cos(this.yaw); }

  sync(): void {
    const bob = this.kind === 'skiff' ? Math.sin(performance.now() * 0.0021 + this.x) * 0.05 : 0;
    this.root.position.set(this.x, this.y + bob, this.z);
    this.root.rotation.set(this.pitch, this.yaw, this.roll, 'YXZ');
  }

  /** local (right, forward) offset to world xz */
  local(r: number, f: number): [number, number] {
    const cx = Math.cos(this.yaw), sx = Math.sin(this.yaw);
    return [this.x + cx * r - sx * f, this.z - sx * r - cx * f];
  }
}

export interface VehicleHooks {
  /** may this vehicle carve a voxel with this tag? (course rules) */
  canRam(tag: number, kind: VehicleKind): boolean;
  toast(msg: string, kind?: 'info' | 'good' | 'bad'): void;
  thud?(speed: number): void;
  ram?(x: number, y: number, z: number, speed: number, kind: VehicleKind, tag: number): void;
}

export class Vehicles {
  readonly list: Vehicle[] = [];
  readonly group = new THREE.Group();
  active: Vehicle | null = null;
  camYawOff = 0;
  private camIdle = 0;
  private toastCool = 0;

  constructor(private world: VoxelWorld, private terrain: Terrain, private destruction: Destruction,
    opaque: THREE.Material, glass: THREE.Material, spawns: { buggy: number[][]; truck: number[][]; skiff: number[][] }, private hooks: VehicleHooks) {
    for (const kind of ['buggy', 'truck', 'skiff'] as VehicleKind[]) {
      for (const s of spawns[kind]) {
        const v = new Vehicle(kind, opaque, glass);
        v.x = s[0]; v.z = s[2]; v.yaw = s[3] ?? 0;
        v.y = kind === 'skiff' ? SEA - 0.2 : this.groundUnder(v.x, v.z, terrain.heightAt(v.x, v.z) + 2) ?? terrain.heightAt(v.x, v.z);
        v.sync();
        this.list.push(v);
        this.group.add(v.root);
      }
    }
  }

  /** highest walkable surface at or below yRef (metres), scanning 4 m down */
  groundUnder(x: number, z: number, yRef: number): number | null {
    const w = this.world;
    const vx = Math.floor(x * INV_VS), vz = Math.floor(z * INV_VS);
    const top = Math.floor(yRef * INV_VS);
    for (let y = top; y >= Math.max(0, top - 16); y--) if (w.solid(vx, y, vz)) return (y + 1) * VS;
    return null;
  }

  /**
   * Bring an idle vehicle of this kind to (x, z) facing `yaw`, unless one of
   * that kind is already within `within` metres (within 0 always moves one).
   * Ram holes use it so a truck lost in a pit never makes a hole unplayable.
   */
  park(kind: VehicleKind, x: number, z: number, yaw: number, within = 40): Vehicle | null {
    const own = this.list.filter((v) => v.kind === kind);
    if (own.some((v) => Math.hypot(v.x - x, v.z - z) < within)) return null;
    const v = own.find((o) => !o.occupied);
    if (!v) return null;
    v.x = x; v.z = z; v.yaw = yaw; v.pitch = 0; v.roll = 0;
    v.speed = 0; v.slip = 0; v.vy = 0; v.steer = 0; v.throttle = 0; v.airborne = false; v.bump = 0;
    v.y = this.groundUnder(x, z, this.terrain.heightAt(x, z) + 3) ?? this.terrain.heightAt(x, z);
    v.sync();
    return v;
  }

  nearest(px: number, py: number, pz: number, within = 3.4): Vehicle | null {
    let best: Vehicle | null = null, bd = within;
    for (const v of this.list) {
      const d = Math.hypot(v.x - px, v.z - pz);
      if (d < bd + v.spec.len * 0.35 && Math.abs(v.y - py) < 3) { best = v; bd = d; }
    }
    return best;
  }

  enter(v: Vehicle): void {
    this.active = v;
    v.occupied = true;
    this.camYawOff = 0;
  }

  /** returns where the driver should stand */
  exit(): { x: number; y: number; z: number } | null {
    const v = this.active;
    if (!v) return null;
    this.active = null;
    v.occupied = false;
    v.throttle = 0;
    // try the left side, then right, then behind, then a ring
    const tries: [number, number][] = [[-1.6, 0], [1.6, 0], [0, -v.spec.len * 0.75], [0, v.spec.len * 0.75]];
    for (let a = 0; a < 16; a++) tries.push([Math.cos(a / 16 * Math.PI * 2) * 3.5, Math.sin(a / 16 * Math.PI * 2) * 3.5]);
    for (const [r, f] of tries) {
      const [x, z] = v.local(r * (v.spec.wid / 1.5), f);
      const g = this.groundUnder(x, z, v.y + 2.5);
      if (g === null) continue;
      if (v.kind === 'skiff' && g < SEA - 0.2) continue;
      if (this.boxBlocked(x, g + 0.05, z)) continue;
      return { x, y: g + 0.05, z };
    }
    const [x, z] = v.local(-2, 0);
    return { x, y: Math.max(v.y + 0.5, SEA - 1), z };
  }

  private boxBlocked(x: number, y: number, z: number): boolean {
    const w = this.world;
    for (let yy = y + 0.1; yy < y + 1.7; yy += 0.25)
      for (const [dx, dz] of [[-0.25, -0.25], [0.25, -0.25], [-0.25, 0.25], [0.25, 0.25]])
        if (w.solid(Math.floor((x + dx) * INV_VS), Math.floor(yy * INV_VS), Math.floor((z + dz) * INV_VS))) return true;
    return false;
  }

  /** a vehicle footprint overlapping this box (player collision) */
  overlapsBox(x0: number, y0: number, z0: number, x1: number, y1: number, z1: number): boolean {
    for (const v of this.list) {
      if (v.occupied) continue;
      const r = Math.max(v.spec.len, v.spec.wid) * 0.5;
      if (x1 < v.x - r || x0 > v.x + r || z1 < v.z - r || z0 > v.z + r || y1 < v.y || y0 > v.y + v.spec.hgt) continue;
      // precise: centre of the box in vehicle space
      const cx = (x0 + x1) / 2 - v.x, cz = (z0 + z1) / 2 - v.z;
      const f = cx * v.fwdX + cz * v.fwdZ;
      const s = cx * Math.cos(v.yaw) - cz * Math.sin(v.yaw);
      if (Math.abs(f) < v.spec.len / 2 + 0.25 && Math.abs(s) < v.spec.wid / 2 + 0.25) return true;
    }
    return false;
  }

  /** drive the active vehicle. fwd/steer in -1..1 */
  drive(dt: number, fwd: number, steer: number, brake: boolean, mouseDX: number): void {
    this.toastCool -= dt;
    const v = this.active;
    for (const o of this.list) if (o !== v) this.idle(o, dt);
    if (!v) return;
    if (Math.abs(mouseDX) > 0) { this.camYawOff -= mouseDX * 0.003; this.camIdle = 0; }
    else { this.camIdle += dt; if (this.camIdle > 1.2) this.camYawOff *= Math.exp(-dt * 2.5); }
    const s = v.spec;
    v.throttle = fwd;
    v.steer += (steer - v.steer) * Math.min(1, 5 * dt);
    // longitudinal
    if (brake) v.speed *= Math.exp(-dt * 3.5);
    if (fwd > 0) v.speed += (v.speed < 0 ? s.brake : s.accel * (1 - Math.max(0, v.speed) / s.maxSpeed * 0.6)) * dt;
    else if (fwd < 0) v.speed -= (v.speed > 0 ? s.brake : s.accel * 0.6) * dt;
    else v.speed *= Math.exp(-dt * (v.kind === 'skiff' ? 0.35 : 0.7));
    v.speed = Math.max(-s.reverse, Math.min(s.maxSpeed, v.speed));
    if (Math.abs(v.speed) < 0.05 && fwd === 0) v.speed = 0;
    // steering: rate grows with speed, then tightens less at the top end
    const sf = v.kind === 'skiff' ? 0.35 + Math.min(1, Math.abs(v.speed) / 4) * 0.65 : Math.min(1, Math.abs(v.speed) / 3.5);
    const dir = v.kind === 'skiff' ? 1 : Math.sign(v.speed || 1);
    const yawRate = v.steer * s.steerRate * sf * dir / (1 + Math.abs(v.speed) * 0.03);
    if (!v.airborne) {
      v.yaw += yawRate * dt;
      v.slip += -v.speed * yawRate * 0.12 * dt;
      v.slip *= Math.exp(-dt * s.grip);
    }
    this.move(v, dt);
  }

  /** unoccupied vehicles settle with gravity and coast to a stop */
  private idle(v: Vehicle, dt: number): void {
    if (Math.abs(v.speed) < 0.01 && !v.airborne && v.kind !== 'skiff') { v.sync(); return; }
    v.speed *= Math.exp(-dt * 2);
    v.steer = 0;
    this.move(v, dt);
  }

  private move(v: Vehicle, dt: number): void {
    const s = v.spec;
    v.ramCool = Math.max(0, v.ramCool - dt);
    const fx = v.fwdX, fz = v.fwdZ;
    const rx = Math.cos(v.yaw), rz = -Math.sin(v.yaw);
    const dx = (fx * v.speed + rx * v.slip) * dt, dz = (fz * v.speed + rz * v.slip) * dt;
    const nx = v.x + dx, nz = v.z + dz;
    const lead = Math.sign(v.speed) || 1;
    const hit = this.sweep(v, nx, nz, lead);
    if (hit) {
      const sp = Math.abs(v.speed);
      const tag = this.world.getTag(hit[0], hit[1], hit[2]) & TAG_ID_MASK;
      const mat = this.world.get(hit[0], hit[1], hit[2]);
      const rammable = !isAnchor[mat] && sp >= s.ramSpeed && v.occupied && v.ramCool <= 0 && this.ramAllowed(hit, s.ramRadius, v.kind);
      if (rammable) {
        const hx = (hit[0] + 0.5) * VS, hy = (hit[1] + 0.5) * VS, hz = (hit[2] + 0.5) * VS;
        const rb = ramBlast(v.kind, sp, fx * lead, fz * lead);
        this.destruction.blast(hx, Math.max(hy, v.y + 0.7), hz, rb.radius, rb.power, rb.opts);
        this.destruction.flush();
        this.hooks.ram?.(hx, hy, hz, sp, v.kind, tag);
        // the hit takes most of the way out of it: below ramming speed, and no
        // second blast for a moment, so carrying on into the wreck is a shove,
        // not another ram (a 9 m/s hit used to keep 5 m/s and ram again)
        v.speed = Math.min(v.speed * 0.55, s.ramSpeed * 0.6);
        v.ramCool = 0.8;
      } else {
        if (sp > 3) this.hooks.thud?.(sp);
        if (v.occupied && sp >= s.ramSpeed && v.ramCool <= 0 && !isAnchor[mat] && tag && this.toastCool <= 0) {
          this.hooks.toast('Course property: that one takes charges, not bumpers.', 'bad');
          this.toastCool = 3;
        }
        v.speed = -v.speed * 0.2;
        v.slip *= 0.5;
        v.bump = Math.min(1, sp / 10);
      }
    } else if (v.kind !== 'skiff' && this.tooSteep(v, nx, nz, lead)) {
      const sp = Math.abs(v.speed);
      if (sp > 4) this.hooks.thud?.(sp);
      v.speed = -v.speed * 0.15;
      v.slip *= 0.5;
    } else if (v.kind === 'skiff' ? this.shallow(v, nx, nz) : this.tooDeep(v, nx, nz)) {
      if (v.occupied && this.toastCool <= 0 && Math.abs(v.speed) > 1) {
        this.hooks.toast(v.kind === 'skiff' ? 'Aground. Back off into deeper water.' : `Too deep for the ${s.name.toLowerCase()}.`, 'info');
        this.toastCool = 3;
      }
      v.speed = -v.speed * 0.15;
    } else {
      v.x = nx; v.z = nz;
    }
    this.pushBodies(v, dt);
    if (v.kind === 'skiff') this.float(v, dt); else this.suspend(v, dt);
    v.sync();
  }

  private ramAllowed(hit: [number, number, number], radius: number, kind: VehicleKind): boolean {
    const w = this.world;
    const r = Math.ceil(radius * INV_VS * 1.5) + 1;
    for (let y = hit[1] - r; y <= hit[1] + r; y++)
      for (let z = hit[2] - r; z <= hit[2] + r; z++)
        for (let x = hit[0] - r; x <= hit[0] + r; x++) {
          if (w.get(x, y, z) === 0) continue;
          const t = w.getTag(x, y, z) & TAG_ID_MASK;
          if (t && !this.hooks.canRam(t, kind)) return false;
        }
    return true;
  }

  /** sweep the leading face of the chassis; returns the first solid voxel */
  private sweep(v: Vehicle, nx: number, nz: number, lead: number): [number, number, number] | null {
    const s = v.spec;
    const w = this.world;
    const f = lead * s.len / 2;
    const ox = v.x, oz = v.z;
    v.x = nx; v.z = nz;
    const y0 = v.y + (v.kind === 'skiff' ? 0.35 : 0.5), y1 = v.y + s.hgt;
    let res: [number, number, number] | null = null;
    outer:
    for (let r = -s.wid / 2 + 0.1; r <= s.wid / 2 - 0.1 + 1e-6; r += 0.25) {
      for (const ff of [f, f - lead * 0.3]) {
        const [x, z] = v.local(r, ff);
        const ix = Math.floor(x * INV_VS), iz = Math.floor(z * INV_VS);
        for (let y = y0; y <= y1; y += 0.25) {
          const iy = Math.floor(y * INV_VS);
          const m = w.get(ix, iy, iz);
          // terrain is the slope test's business; structures and rubble block here
          if (m !== 0 && (!isAnchor[m] || v.kind === 'skiff')) { res = [ix, iy, iz]; break outer; }
        }
      }
    }
    v.x = ox; v.z = oz;
    return res;
  }

  /** terrain ahead of the leading axle rises faster than the vehicle can climb */
  private tooSteep(v: Vehicle, nx: number, nz: number, lead: number): boolean {
    const s = v.spec;
    const ox = v.x, oz = v.z;
    v.x = nx; v.z = nz;
    let steep = false;
    for (const r of [-s.wid * 0.42, s.wid * 0.42]) {
      const [wx, wz] = v.local(r, lead * s.len * 0.38);
      const g = this.groundUnder(wx, wz, v.y + 0.9);
      if (g === null) continue;
      const ax = wx + v.fwdX * lead * 0.5, az = wz + v.fwdZ * lead * 0.5;
      const ga = this.groundUnder(ax, az, g + 1.0);
      if (ga !== null && (ga - g) / 0.5 > 0.85) { steep = true; break; }
      if (g > v.y + 0.55) { steep = true; break; }
    }
    v.x = ox; v.z = oz;
    return steep;
  }

  private tooDeep(v: Vehicle, x: number, z: number): boolean {
    const g = this.groundUnder(x, z, v.y + 0.6);
    return g === null ? this.terrain.heightAt(x, z) < SEA - 0.8 : g < SEA - 0.8;
  }

  private shallow(v: Vehicle, x: number, z: number): boolean {
    const [fx, fz] = [x + v.fwdX * v.spec.len * 0.5 * Math.sign(v.speed || 1), z + v.fwdZ * v.spec.len * 0.5 * Math.sign(v.speed || 1)];
    for (const [px, pz] of [[x, z], [fx, fz]]) {
      const g = this.groundUnder(px, pz, SEA + 0.3);
      if (g !== null && g > SEA - 0.45) return true;
    }
    return false;
  }

  private suspend(v: Vehicle, dt: number): void {
    const s = v.spec;
    const hl = s.len * 0.38, hw = s.wid * 0.42;
    const ref = v.y + 0.6;
    const g = [[-hw, hl], [hw, hl], [-hw, -hl], [hw, -hl]].map(([r, f]) => {
      const [x, z] = v.local(r, f);
      return this.groundUnder(x, z, ref) ?? -1e3;
    });
    const front = (g[0] + g[1]) / 2, rear = (g[2] + g[3]) / 2;
    const left = (g[0] + g[2]) / 2, right = (g[1] + g[3]) / 2;
    const want = Math.max((front + rear) / 2, Math.max(...g) - 0.35);
    if (v.y > want + 0.04) {
      v.airborne = true;
      v.vy -= 9.81 * dt;
      v.y += v.vy * dt;
      if (v.y <= want) { if (v.vy < -4) this.hooks.thud?.(-v.vy); v.y = want; v.vy = 0; v.airborne = false; }
    } else {
      v.airborne = false;
      v.y = want;
      v.vy = 0;
    }
    if (v.y < -10) { v.y = this.terrain.heightAt(v.x, v.z) + 1; }
    const tp = Math.atan2(front - rear, hl * 2), tr = Math.atan2(right - left, hw * 2);
    const k = Math.min(1, dt * 10);
    if (!v.airborne) { v.pitch += (Math.max(-0.6, Math.min(0.6, tp)) - v.pitch) * k; v.roll += (Math.max(-0.5, Math.min(0.5, tr)) - v.roll) * k; }
    v.pitch += v.bump * Math.sin(performance.now() * 0.05) * 0.03;
    v.bump *= Math.exp(-dt * 6);
  }

  private float(v: Vehicle, dt: number): void {
    v.y += (SEA - 0.22 - v.y) * Math.min(1, dt * 4);
    const t = performance.now() * 0.001;
    const tp = -v.speed * 0.012 + Math.sin(t * 1.3 + v.x * 0.2) * 0.03;
    const tr = v.steer * Math.min(1, Math.abs(v.speed) / 6) * 0.12 + Math.sin(t * 1.7 + v.z * 0.2) * 0.035;
    v.pitch += (tp - v.pitch) * Math.min(1, dt * 3);
    v.roll += (tr - v.roll) * Math.min(1, dt * 3);
    // wake: foam behind the transom
    if (Math.abs(v.speed) > 2 && Math.random() < Math.min(1, Math.abs(v.speed) * dt * 9)) {
      const [x, z] = v.local((Math.random() - 0.5) * v.spec.wid, v.spec.len * 0.55);
      const ch = this.destruction.chips;
      ch.spawn(x, SEA + 0.05, z, (Math.random() - 0.5) * 1.2, 0.8 + Math.random() * 0.8, (Math.random() - 0.5) * 1.2, 0, 0.06 + Math.random() * 0.05, 0.5 + Math.random() * 0.4);
      const j = (ch.n - 1) * 3;
      ch.col[j] = 236; ch.col[j + 1] = 246; ch.col[j + 2] = 248;
    }
  }

  /** shove loose debris the chassis runs into */
  private pushBodies(v: Vehicle, dt: number): void {
    if (Math.abs(v.speed) < 0.5) return;
    const s = v.spec;
    const reach = Math.max(s.len, s.wid) * 0.5 + 0.4;
    for (const b of this.destruction.physics.bodies) {
      if (b.kinematic) continue;
      const dx = b.px - v.x, dz = b.pz - v.z;
      if (Math.abs(dx) > reach + b.radius || Math.abs(dz) > reach + b.radius) continue;
      if (b.maxY < v.y + 0.2 || b.minY > v.y + s.hgt) continue;
      const f = dx * v.fwdX + dz * v.fwdZ;
      const side = dx * Math.cos(v.yaw) - dz * Math.sin(v.yaw);
      if (Math.abs(side) > s.wid / 2 + b.radius * 0.7 || f * Math.sign(v.speed) < 0 || Math.abs(f) > s.len / 2 + b.radius * 0.8) continue;
      const vx = v.fwdX * v.speed, vz = v.fwdZ * v.speed;
      const rel = (vx - b.vx) * v.fwdX * Math.sign(v.speed) + (vz - b.vz) * v.fwdZ * Math.sign(v.speed);
      if (rel <= 0) continue;
      const share = s.mass / (s.mass + b.mass);
      b.wake();
      const j = b.mass * rel * share * 1.1;
      b.applyImpulse(v.fwdX * Math.sign(v.speed) * j, j * 0.15, v.fwdZ * Math.sign(v.speed) * j, 0, 0, 0);
      v.speed -= Math.sign(v.speed) * rel * (1 - share) * 0.9;
      void dt;
    }
  }

  /** where the camera should follow */
  followTarget(): { pos: THREE.Vector3; yaw: number; dist: number; height: number } | null {
    const v = this.active;
    if (!v) return null;
    return { pos: new THREE.Vector3(v.x, v.y + 0.5, v.z), yaw: v.yaw + this.camYawOff, dist: v.spec.cam.dist + Math.abs(v.speed) * 0.12, height: v.spec.cam.height };
  }
}
