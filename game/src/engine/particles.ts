// Voxel chips (small cubes with gravity) and dust puffs (soft, rising sprites).

import { VoxelWorld, INV_VS } from './world';
import { paletteRGBJ } from './materials';

export class Chips {
  readonly cap: number;
  n = 0;
  pos: Float32Array; vel: Float32Array; rot: Float32Array; spin: Float32Array;
  life: Float32Array; size: Float32Array; col: Uint8Array; resting: Uint8Array;
  seaLevel = -1e9;

  constructor(cap = 5000) {
    this.cap = cap;
    this.pos = new Float32Array(cap * 3); this.vel = new Float32Array(cap * 3);
    this.rot = new Float32Array(cap * 3); this.spin = new Float32Array(cap * 3);
    this.life = new Float32Array(cap); this.size = new Float32Array(cap);
    this.col = new Uint8Array(cap * 3); this.resting = new Uint8Array(cap);
  }

  spawn(x: number, y: number, z: number, vx: number, vy: number, vz: number, mat: number, size: number, life: number): void {
    let i: number;
    if (this.n < this.cap) i = this.n++;
    else i = Math.floor(Math.random() * this.cap);
    this.pos[i * 3] = x; this.pos[i * 3 + 1] = y; this.pos[i * 3 + 2] = z;
    this.vel[i * 3] = vx; this.vel[i * 3 + 1] = vy; this.vel[i * 3 + 2] = vz;
    this.rot[i * 3] = Math.random() * 6; this.rot[i * 3 + 1] = Math.random() * 6; this.rot[i * 3 + 2] = Math.random() * 6;
    this.spin[i * 3] = (Math.random() - 0.5) * 14; this.spin[i * 3 + 1] = (Math.random() - 0.5) * 14; this.spin[i * 3 + 2] = (Math.random() - 0.5) * 14;
    this.life[i] = life; this.size[i] = size;
    const j = (0.85 + Math.random() * 0.3);
    this.col[i * 3] = Math.min(255, paletteRGBJ[mat * 4] * j);
    this.col[i * 3 + 1] = Math.min(255, paletteRGBJ[mat * 4 + 1] * j);
    this.col[i * 3 + 2] = Math.min(255, paletteRGBJ[mat * 4 + 2] * j);
    this.resting[i] = 0;
  }

  update(dt: number, world: VoxelWorld): void {
    const p = this.pos, v = this.vel;
    for (let i = 0; i < this.n; i++) {
      this.life[i] -= dt;
      if (this.life[i] <= 0) {
        // swap-remove
        const last = --this.n;
        if (i !== last) this.copy(last, i);
        i--;
        continue;
      }
      if (this.resting[i]) continue;
      const o = i * 3;
      const under = p[o + 1] < this.seaLevel;
      v[o + 1] -= (under ? 2.0 : 18) * dt;
      const drag = under ? Math.exp(-4 * dt) : Math.exp(-0.3 * dt);
      v[o] *= drag; v[o + 1] *= drag; v[o + 2] *= drag;
      const nx = p[o] + v[o] * dt, ny = p[o + 1] + v[o + 1] * dt, nz = p[o + 2] + v[o + 2] * dt;
      if (world.solid(Math.floor(nx * INV_VS), Math.floor(ny * INV_VS), Math.floor(nz * INV_VS))) {
        // bounce on the axis that entered the solid
        if (world.solid(Math.floor(p[o] * INV_VS), Math.floor(ny * INV_VS), Math.floor(p[o + 2] * INV_VS))) {
          v[o + 1] *= -0.25; v[o] *= 0.55; v[o + 2] *= 0.55;
        } else { v[o] *= -0.3; v[o + 2] *= -0.3; }
        if (Math.abs(v[o + 1]) < 0.6 && Math.hypot(v[o], v[o + 2]) < 0.5) { this.resting[i] = 1; v[o] = v[o + 1] = v[o + 2] = 0; }
      } else {
        p[o] = nx; p[o + 1] = ny; p[o + 2] = nz;
        this.rot[o] += this.spin[o] * dt; this.rot[o + 1] += this.spin[o + 1] * dt; this.rot[o + 2] += this.spin[o + 2] * dt;
      }
    }
  }

  private copy(from: number, to: number): void {
    for (let k = 0; k < 3; k++) {
      this.pos[to * 3 + k] = this.pos[from * 3 + k]; this.vel[to * 3 + k] = this.vel[from * 3 + k];
      this.rot[to * 3 + k] = this.rot[from * 3 + k]; this.spin[to * 3 + k] = this.spin[from * 3 + k];
      this.col[to * 3 + k] = this.col[from * 3 + k];
    }
    this.life[to] = this.life[from]; this.size[to] = this.size[from]; this.resting[to] = this.resting[from];
  }

  clearBox(x0: number, y0: number, z0: number, x1: number, y1: number, z1: number): void {
    for (let i = 0; i < this.n; i++) {
      const o = i * 3;
      if (this.pos[o] >= x0 && this.pos[o] <= x1 && this.pos[o + 1] >= y0 && this.pos[o + 1] <= y1 && this.pos[o + 2] >= z0 && this.pos[o + 2] <= z1)
        this.life[i] = 0;
    }
  }
}

export class Dust {
  readonly cap: number;
  n = 0;
  pos: Float32Array; vel: Float32Array; life: Float32Array; maxLife: Float32Array; size: Float32Array; col: Float32Array;

  constructor(cap = 1500) {
    this.cap = cap;
    this.pos = new Float32Array(cap * 3); this.vel = new Float32Array(cap * 3);
    this.life = new Float32Array(cap); this.maxLife = new Float32Array(cap);
    this.size = new Float32Array(cap); this.col = new Float32Array(cap * 4);
  }

  spawn(x: number, y: number, z: number, vx: number, vy: number, vz: number, size: number, life: number, r: number, g: number, b: number, a = 0.6): void {
    let i: number;
    if (this.n < this.cap) i = this.n++;
    else { // replace the oldest-ish
      i = 0; let lo = Infinity;
      for (let k = 0; k < 16; k++) { const c = Math.floor(Math.random() * this.cap); if (this.life[c] < lo) { lo = this.life[c]; i = c; } }
    }
    this.pos[i * 3] = x; this.pos[i * 3 + 1] = y; this.pos[i * 3 + 2] = z;
    this.vel[i * 3] = vx; this.vel[i * 3 + 1] = vy; this.vel[i * 3 + 2] = vz;
    this.life[i] = life; this.maxLife[i] = life; this.size[i] = size;
    this.col[i * 4] = r; this.col[i * 4 + 1] = g; this.col[i * 4 + 2] = b; this.col[i * 4 + 3] = a;
  }

  update(dt: number): void {
    for (let i = 0; i < this.n; i++) {
      this.life[i] -= dt;
      if (this.life[i] <= 0) {
        const last = --this.n;
        if (i !== last) {
          for (let k = 0; k < 3; k++) { this.pos[i * 3 + k] = this.pos[last * 3 + k]; this.vel[i * 3 + k] = this.vel[last * 3 + k]; }
          for (let k = 0; k < 4; k++) this.col[i * 4 + k] = this.col[last * 4 + k];
          this.life[i] = this.life[last]; this.maxLife[i] = this.maxLife[last]; this.size[i] = this.size[last];
        }
        i--;
        continue;
      }
      const o = i * 3;
      const d = Math.exp(-1.2 * dt);
      this.vel[o] *= d; this.vel[o + 1] = this.vel[o + 1] * d + 0.25 * dt; this.vel[o + 2] *= d;
      this.pos[o] += this.vel[o] * dt; this.pos[o + 1] += this.vel[o + 1] * dt; this.pos[o + 2] += this.vel[o + 2] * dt;
      this.size[i] += dt * 0.6;
    }
  }
}
