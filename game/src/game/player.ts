// First-person walker colliding with the voxel grid: axis-separated sweeps,
// one-voxel step-up, swimming below sea level, and Space to climb out of the
// water onto a ledge up to 3.75 m above it.

import { VoxelWorld, INV_VS, VS } from '../engine/world';
import { SEA } from './island/plan';

export const PLAYER_HW = 0.28;
export const PLAYER_H = 1.75;
export const EYE = 1.6;

export interface Pushable {
  /** returns true if the box overlaps a dynamic solid */
  overlapsBox(x0: number, y0: number, z0: number, x1: number, y1: number, z1: number): boolean;
}

export class Player {
  x = 0; y = 0; z = 0;
  vx = 0; vy = 0; vz = 0;
  yaw = 0; pitch = 0;
  onGround = false;
  swimming = false;
  eyeOffset = 0; // smooths step-ups
  bob = 0;
  noclip = false;
  /** swimming with a ledge ahead that Space would climb onto */
  climbable = false;
  extra: Pushable | null = null;

  constructor(private world: VoxelWorld) {}

  collides(x: number, y: number, z: number): boolean {
    const w = this.world;
    const x0 = Math.floor((x - PLAYER_HW) * INV_VS), x1 = Math.floor((x + PLAYER_HW) * INV_VS - 1e-6);
    const y0 = Math.floor(y * INV_VS), y1 = Math.floor((y + PLAYER_H) * INV_VS - 1e-6);
    const z0 = Math.floor((z - PLAYER_HW) * INV_VS), z1 = Math.floor((z + PLAYER_HW) * INV_VS - 1e-6);
    for (let yy = y0; yy <= y1; yy++)
      for (let zz = z0; zz <= z1; zz++)
        for (let xx = x0; xx <= x1; xx++)
          if (w.solid(xx, yy, zz)) return true;
    if (x < 0.5 || z < 0.5 || x > w.nx * VS - 0.5 || z > w.nz * VS - 0.5) return true;
    if (this.extra && this.extra.overlapsBox(x - PLAYER_HW, y, z - PLAYER_HW, x + PLAYER_HW, y + PLAYER_H, z + PLAYER_HW)) return true;
    return false;
  }

  /** wish: local move input (-1..1), jump pressed, sprint held */
  update(dt: number, fwd: number, strafe: number, jump: boolean, sprint: boolean): void {
    const sy = Math.sin(this.yaw), cy = Math.cos(this.yaw);
    // forward is -z in camera space
    let wx = -sy * fwd + cy * strafe;
    let wz = -cy * fwd - sy * strafe;
    const wl = Math.hypot(wx, wz);
    if (wl > 1) { wx /= wl; wz /= wl; }
    this.swimming = this.y + 0.9 < SEA;
    const speed = this.swimming ? 3.2 : sprint ? 7.8 : 4.6;
    if (this.noclip) {
      const sp = sprint ? 30 : 12;
      this.x += (wx * sp) * dt; this.z += (wz * sp) * dt;
      this.y += Math.sin(this.pitch) * fwd * sp * dt + (jump ? sp * dt : 0);
      return;
    }
    const accel = this.onGround ? 14 : this.swimming ? 4 : 2.5;
    this.vx += (wx * speed - this.vx) * Math.min(1, accel * dt);
    this.vz += (wz * speed - this.vz) * Math.min(1, accel * dt);
    if (this.swimming && !this.noclip) {
      const fx = wl > 0.2 ? wx / wl : -sy, fz = wl > 0.2 ? wz / wl : -cy;
      const spot = this.climbSpot(fx, fz);
      this.climbable = spot !== null;
      if (spot && jump) { // pull yourself out onto the quay, jetty or rock
        this.eyeOffset -= spot[1] - this.y;
        this.x = spot[0]; this.y = spot[1]; this.z = spot[2];
        this.vx = this.vy = this.vz = 0; this.swimming = false; this.onGround = true; this.climbable = false;
        return;
      }
    } else this.climbable = false;
    if (this.swimming) {
      this.vy += (-1.2 - this.vy) * Math.min(1, 3 * dt);
      const surfaceY = SEA - 1.15;
      if (this.y < surfaceY) this.vy += (surfaceY - this.y) * 9 * dt;
      if (jump) this.vy = Math.max(this.vy, 2.5);
    } else {
      this.vy -= 22 * dt;
      if (jump && this.onGround) { this.vy = 7.2; this.onGround = false; }
    }
    if (this.vy < -40) this.vy = -40;

    const steps = Math.max(1, Math.ceil(Math.max(Math.abs(this.vx), Math.abs(this.vy), Math.abs(this.vz)) * dt / 0.1));
    const h = dt / steps;
    const wasGround = this.onGround;
    this.onGround = false;
    for (let s = 0; s < steps; s++) {
      // horizontal axes with step-up
      for (const axis of [0, 2]) {
        const d = (axis === 0 ? this.vx : this.vz) * h;
        if (d === 0) continue;
        const nx = axis === 0 ? this.x + d : this.x;
        const nz = axis === 2 ? this.z + d : this.z;
        if (!this.collides(nx, this.y, nz)) { this.x = nx; this.z = nz; continue; }
        let stepped = false;
        if (wasGround || this.swimming) {
          for (let up = VS; up <= VS * 2 + 1e-6; up += VS) {
            const ny = Math.floor(this.y * INV_VS + 1e-4) * VS + up;
            if (!this.collides(nx, ny, nz) && !this.collides(this.x, ny, this.z)) {
              this.eyeOffset -= ny - this.y;
              this.y = ny; this.x = nx; this.z = nz; stepped = true; break;
            }
          }
        }
        if (!stepped) { if (axis === 0) this.vx = 0; else this.vz = 0; }
      }
      const dy = this.vy * h;
      if (dy !== 0) {
        if (!this.collides(this.x, this.y + dy, this.z)) this.y += dy;
        else {
          if (dy < 0) {
            this.onGround = true;
            this.y = Math.floor(this.y * INV_VS + 1e-4) * VS;
            if (this.collides(this.x, this.y, this.z)) this.y += VS;
          }
          this.vy = 0;
        }
      }
    }
    if (!this.onGround && this.vy <= 0 && this.collides(this.x, this.y - 0.02, this.z)) this.onGround = true;
    // unstick if buried by an edit
    let guard = 0;
    while (this.collides(this.x, this.y, this.z) && guard++ < 16) this.y += VS;
    this.eyeOffset *= Math.exp(-dt * 14);
    const hs = Math.hypot(this.vx, this.vz);
    if (this.onGround && hs > 0.5) this.bob += dt * hs * 1.9; else this.bob *= 0.9;
  }

  /** a supported standing spot up to 3.75 m above the water just ahead in (dx, dz), or null */
  climbSpot(dx: number, dz: number): [number, number, number] | null {
    const base = Math.floor(this.y * INV_VS + 1e-4);
    for (const reach of [0.45, 0.8]) {
      const ax = this.x + dx * reach, az = this.z + dz * reach;
      for (let up = 2; up <= 15; up++) {
        const ny = (base + up) * VS;
        if (ny + 0.9 < SEA) continue; // still in the water
        if (!this.collides(ax, ny, az) && this.collides(ax, ny - 0.05, az)) return [ax, ny, az];
      }
    }
    return null;
  }

  eyeY(): number {
    return this.y + EYE + this.eyeOffset + Math.sin(this.bob) * 0.035;
  }
}
