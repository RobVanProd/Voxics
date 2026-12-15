// Voxics web runtime: rigid voxel bodies (debris, vehicles' chassis, props).
//
// A body is a small voxel grid with full mass properties about its centre of
// mass. Collision uses exterior voxel corners as sample points against the
// world grid and against other bodies' grids; contacts are solved with
// sequential impulses (accumulated, clamped normal impulse and Coulomb
// friction) followed by a split positional correction. Game values: a little
// damping, and sleeping after a quiet half second; these are tuning for play,
// not the measured physics of the Voxics gate work.

import { VoxelWorld, VS, INV_VS } from './world';
import { massOf, floatsOf } from './materials';

export const GRAVITY = 9.81;
const WATER_DENSITY = 1000;

export interface Contact {
  a: Body;
  b: Body | null;
  // world point and normal (from b/world toward a)
  px: number; py: number; pz: number;
  nx: number; ny: number; nz: number;
  depth: number;
  // cached
  rax: number; ray: number; raz: number;
  rbx: number; rby: number; rbz: number;
  massN: number;
  tx: number; ty: number; tz: number; massT: number;
  bx: number; by: number; bz: number; massB: number;
  jn: number; jt: number; jb: number;
  bias: number;
  vn0: number;
  /** world voxel hit (static contacts) */
  wx: number; wy: number; wz: number; wmat: number;
  /** warm-start key: (sample owner, other body or world) pair and sample index; sg = -1 when a is not the owner */
  kp: number; ks: number; sg: number;
}

let nextBodyId = 1;

export class Body {
  readonly id = nextBodyId++;
  sx: number; sy: number; sz: number;
  grid: Uint8Array;
  tags: Uint8Array | null = null;
  /** centre of mass in grid units */
  cx = 0; cy = 0; cz = 0;
  mass = 0; invMass = 0;
  I = new Float64Array(9);
  invI = new Float64Array(9);
  /** world-space inverse inertia, updated each step */
  invIw = new Float64Array(9);
  R = new Float64Array([1, 0, 0, 0, 1, 0, 0, 0, 1]);
  px = 0; py = 0; pz = 0;
  qx = 0; qy = 0; qz = 0; qw = 1;
  vx = 0; vy = 0; vz = 0;
  wx = 0; wy = 0; wz = 0;
  samples: Float32Array = new Float32Array(0);
  radius = 0;
  voxelCount = 0;
  volume = 0;
  sleeping = false;
  sleepTimer = 0;
  /** seconds during which the body may not fall asleep (slow overturns) */
  noSleep = 0;
  /** seconds continuously slow (|v| < 0.5, |w| < 0.5, no grace window): a settling body */
  calmT = 0;
  age = 0;
  kinematic = false;
  /** structure id of origin (scoring) */
  tag = 0;
  /** user payload (render mesh etc.) */
  user: Record<string, unknown> = {};
  submerged = 0;
  floats = false;
  friction = 0.7;
  restitution = 0.08;
  linearDamping = 0.02;
  angularDamping = 0.08;
  /** impulse magnitude received this step from impacts above threshold */
  impact = 0;
  impactX = 0; impactY = 0; impactZ = 0;
  noFracture = false;
  removed = false;
  /** collision with other bodies */
  collideBodies = true;
  /** optional extra force hook (vehicles) */
  onForces?: (dt: number) => void;
  version = 0;
  // aabb in world metres
  minX = 0; minY = 0; minZ = 0; maxX = 0; maxY = 0; maxZ = 0;

  constructor(sx: number, sy: number, sz: number, grid: Uint8Array) {
    this.sx = sx; this.sy = sy; this.sz = sz;
    this.grid = grid;
    this.recompute();
  }

  at(i: number, j: number, k: number): number {
    if (i < 0 || j < 0 || k < 0 || i >= this.sx || j >= this.sy || k >= this.sz) return 0;
    return this.grid[i + this.sx * (k + this.sz * j)];
  }

  /** recompute mass properties and samples from the grid; keeps world CoM pose */
  recompute(): void {
    const { sx, sy, sz, grid } = this;
    let m = 0, mx = 0, my = 0, mz = 0, count = 0;
    let floatMass = 0;
    for (let j = 0; j < sy; j++) for (let k = 0; k < sz; k++) for (let i = 0; i < sx; i++) {
      const mat = grid[i + sx * (k + sz * j)];
      if (mat === 0) continue;
      const mm = massOf[mat];
      m += mm; mx += mm * (i + 0.5); my += mm * (j + 0.5); mz += mm * (k + 0.5);
      count++;
      if (floatsOf[mat]) floatMass += mm;
    }
    this.voxelCount = count;
    this.volume = count * VS * VS * VS;
    this.floats = floatMass > m * 0.5;
    if (m <= 0) { this.mass = 0; this.invMass = 0; return; }
    const ncx = mx / m, ncy = my / m, ncz = mz / m;
    // keep world position of the grid when the CoM shifts
    const dcx = (ncx - this.cx) * VS, dcy = (ncy - this.cy) * VS, dcz = (ncz - this.cz) * VS;
    if (this.mass > 0) {
      const R = this.R;
      this.px += R[0] * dcx + R[1] * dcy + R[2] * dcz;
      this.py += R[3] * dcx + R[4] * dcy + R[5] * dcz;
      this.pz += R[6] * dcx + R[7] * dcy + R[8] * dcz;
    }
    this.cx = ncx; this.cy = ncy; this.cz = ncz;
    this.mass = m; this.invMass = 1 / m;
    // inertia about CoM, cube voxels: I_cube = m a^2 / 6 on the diagonal
    const I = this.I; I.fill(0);
    const a2 = (VS * VS) / 6;
    for (let j = 0; j < sy; j++) for (let k = 0; k < sz; k++) for (let i = 0; i < sx; i++) {
      const mat = grid[i + sx * (k + sz * j)];
      if (mat === 0) continue;
      const mm = massOf[mat];
      const x = (i + 0.5 - ncx) * VS, y = (j + 0.5 - ncy) * VS, z = (k + 0.5 - ncz) * VS;
      I[0] += mm * (y * y + z * z + a2); I[4] += mm * (x * x + z * z + a2); I[8] += mm * (x * x + y * y + a2);
      I[1] -= mm * x * y; I[2] -= mm * x * z; I[5] -= mm * y * z;
    }
    I[3] = I[1]; I[6] = I[2]; I[7] = I[5];
    invert3(I, this.invI);
    this.buildSamples();
    this.version++;
  }

  private buildSamples(): void {
    const { sx, sy, sz } = this;
    // exterior corners: corner shared by 1..7 solid voxels of the body
    const seen = new Set<number>();
    const pts: number[] = [];
    let r2 = 0;
    const solid = (i: number, j: number, k: number) => this.at(i, j, k) !== 0;
    for (let j = 0; j <= sy; j++) for (let k = 0; k <= sz; k++) for (let i = 0; i <= sx; i++) {
      let c = 0;
      for (let d = 0; d < 8; d++) if (solid(i - (d & 1), j - ((d >> 1) & 1), k - ((d >> 2) & 1))) c++;
      if (c === 0 || c === 8) continue;
      // skip flat interior corners of faces (4 solid in a plane) for large bodies to thin samples
      const key = i + (sx + 1) * (k + (sz + 1) * j);
      if (seen.has(key)) continue;
      seen.add(key);
      const x = (i - this.cx) * VS, y = (j - this.cy) * VS, z = (k - this.cz) * VS;
      pts.push(x, y, z, c);
      r2 = Math.max(r2, x * x + y * y + z * z);
    }
    this.radius = Math.sqrt(r2) + 0.01;
    const n = pts.length / 4;
    const LIMIT = 320;
    let keep: number[];
    if (n <= LIMIT) {
      keep = [];
      for (let p = 0; p < n; p++) keep.push(pts[p * 4], pts[p * 4 + 1], pts[p * 4 + 2]);
    } else {
      // prefer convex corners (few solid neighbours), then stratify
      const idx = [...Array(n).keys()].sort((a, b) => pts[a * 4 + 3] - pts[b * 4 + 3]);
      const sharp = idx.filter((p) => pts[p * 4 + 3] <= 2);
      const chosen = new Set<number>();
      const step1 = Math.max(1, sharp.length / (LIMIT * 0.7));
      for (let s = 0; s < sharp.length && chosen.size < LIMIT * 0.7; s += step1) chosen.add(sharp[Math.floor(s)]);
      const step2 = Math.max(1, n / (LIMIT - chosen.size));
      for (let s = 0; s < n && chosen.size < LIMIT; s += step2) chosen.add(Math.floor(s));
      keep = [];
      for (const p of chosen) keep.push(pts[p * 4], pts[p * 4 + 1], pts[p * 4 + 2]);
    }
    this.samples = new Float32Array(keep);
  }

  updateDerived(): void {
    const { qx, qy, qz, qw } = this;
    const R = this.R;
    const xx = qx * qx, yy = qy * qy, zz = qz * qz, xy = qx * qy, xz = qx * qz, yz = qy * qz, wx = qw * qx, wy = qw * qy, wz = qw * qz;
    R[0] = 1 - 2 * (yy + zz); R[1] = 2 * (xy - wz); R[2] = 2 * (xz + wy);
    R[3] = 2 * (xy + wz); R[4] = 1 - 2 * (xx + zz); R[5] = 2 * (yz - wx);
    R[6] = 2 * (xz - wy); R[7] = 2 * (yz + wx); R[8] = 1 - 2 * (xx + yy);
    // invIw = R invI R^T
    const A = this.invI, B = this.invIw;
    const t = tmp9;
    for (let r = 0; r < 3; r++) for (let c = 0; c < 3; c++)
      t[r * 3 + c] = R[r * 3] * A[c] + R[r * 3 + 1] * A[3 + c] + R[r * 3 + 2] * A[6 + c];
    for (let r = 0; r < 3; r++) for (let c = 0; c < 3; c++)
      B[r * 3 + c] = t[r * 3] * R[c * 3] + t[r * 3 + 1] * R[c * 3 + 1] + t[r * 3 + 2] * R[c * 3 + 2];
    const rad = this.radius;
    this.minX = this.px - rad; this.maxX = this.px + rad;
    this.minY = this.py - rad; this.maxY = this.py + rad;
    this.minZ = this.pz - rad; this.maxZ = this.pz + rad;
  }

  /** world point of a local point (metres relative to CoM) */
  toWorld(lx: number, ly: number, lz: number, out: Float64Array | number[]): void {
    const R = this.R;
    out[0] = this.px + R[0] * lx + R[1] * ly + R[2] * lz;
    out[1] = this.py + R[3] * lx + R[4] * ly + R[5] * lz;
    out[2] = this.pz + R[6] * lx + R[7] * ly + R[8] * lz;
  }

  /** grid coordinates (voxel units, continuous) of a world point */
  toGrid(x: number, y: number, z: number, out: Float64Array | number[]): void {
    const R = this.R;
    const dx = x - this.px, dy = y - this.py, dz = z - this.pz;
    out[0] = (R[0] * dx + R[3] * dy + R[6] * dz) * INV_VS + this.cx;
    out[1] = (R[1] * dx + R[4] * dy + R[7] * dz) * INV_VS + this.cy;
    out[2] = (R[2] * dx + R[5] * dy + R[8] * dz) * INV_VS + this.cz;
  }

  applyImpulse(jx: number, jy: number, jz: number, rx: number, ry: number, rz: number): void {
    this.vx += jx * this.invMass; this.vy += jy * this.invMass; this.vz += jz * this.invMass;
    const tx = ry * jz - rz * jy, ty = rz * jx - rx * jz, tz = rx * jy - ry * jx;
    const B = this.invIw;
    this.wx += B[0] * tx + B[1] * ty + B[2] * tz;
    this.wy += B[3] * tx + B[4] * ty + B[5] * tz;
    this.wz += B[6] * tx + B[7] * ty + B[8] * tz;
  }

  wake(): void { this.sleeping = false; this.sleepTimer = 0; }

  kineticEnergy(): number {
    const v2 = this.vx * this.vx + this.vy * this.vy + this.vz * this.vz;
    return 0.5 * this.mass * v2;
  }
}

const tmp9 = new Float64Array(9);

export function invert3(m: Float64Array, out: Float64Array): void {
  const a = m[0], b = m[1], c = m[2], d = m[3], e = m[4], f = m[5], g = m[6], h = m[7], i = m[8];
  const A = e * i - f * h, B = -(d * i - f * g), C = d * h - e * g;
  let det = a * A + b * B + c * C;
  if (Math.abs(det) < 1e-12) det = 1e-12;
  const id = 1 / det;
  out[0] = A * id; out[1] = -(b * i - c * h) * id; out[2] = (b * f - c * e) * id;
  out[3] = B * id; out[4] = (a * i - c * g) * id; out[5] = -(a * f - c * d) * id;
  out[6] = C * id; out[7] = -(a * h - b * g) * id; out[8] = (a * e - b * d) * id;
}

export interface ImpactEvent {
  body: Body;
  other: Body | null;
  x: number; y: number; z: number;
  /** world voxel of a static hit */
  wx: number; wy: number; wz: number; wmat: number;
  speed: number;
  impulse: number;
}

export class Physics {
  bodies: Body[] = [];
  contacts: Contact[] = [];
  private pool: Contact[] = [];
  iterations = 10;
  substeps = 2;
  /** fraction of last substep's contact impulse pre-applied to settling bodies (attempt 3,
   *  docs/keystone-physics-ledger.md); 0 disables warm starting */
  warmStart = 0.9;
  private warm = new Map<number, Map<number, [number, number, number]>>();
  seaLevel = -1e9;
  sleepLinear = 0.12;
  sleepAngular = 0.18;
  sleepTime = 0.6;
  impacts: ImpactEvent[] = [];
  impactSpeed = 3.0;
  splash: ((x: number, y: number, z: number, speed: number, body: Body) => void) | null = null;
  stepMs = 0;
  activeCount = 0;
  private gp = new Float64Array(3);
  private wp = new Float64Array(3);

  constructor(public world: VoxelWorld) {}

  add(b: Body): Body {
    b.updateDerived();
    this.bodies.push(b);
    return b;
  }

  remove(b: Body): void {
    b.removed = true;
    const i = this.bodies.indexOf(b);
    if (i >= 0) this.bodies.splice(i, 1);
  }

  private newContact(): Contact {
    const c = this.pool.pop();
    if (c) return c;
    return {
      a: null as unknown as Body, b: null, px: 0, py: 0, pz: 0, nx: 0, ny: 0, nz: 0, depth: 0,
      rax: 0, ray: 0, raz: 0, rbx: 0, rby: 0, rbz: 0, massN: 0, tx: 0, ty: 0, tz: 0, massT: 0,
      bx: 0, by: 0, bz: 0, massB: 0, jn: 0, jt: 0, jb: 0, bias: 0, vn0: 0, wx: 0, wy: 0, wz: 0, wmat: 0, kp: 0, ks: 0, sg: 1,
    };
  }

  /** exit direction out of a solid world voxel: returns depth in metres or -1 */
  private worldExit(x: number, y: number, z: number, out: Float64Array): number {
    const gx = x * INV_VS, gy = y * INV_VS, gz = z * INV_VS;
    const ix = Math.floor(gx), iy = Math.floor(gy), iz = Math.floor(gz);
    const w = this.world;
    if (!w.solid(ix, iy, iz)) return -1;
    const fx = gx - ix, fy = gy - iy, fz = gz - iz;
    let best = 1e9, nx = 0, ny = 1, nz = 0;
    // prefer exits into empty neighbours
    if (!w.solid(ix, iy + 1, iz) && 1 - fy < best) { best = 1 - fy; nx = 0; ny = 1; nz = 0; }
    if (!w.solid(ix + 1, iy, iz) && 1 - fx < best) { best = 1 - fx; nx = 1; ny = 0; nz = 0; }
    if (!w.solid(ix - 1, iy, iz) && fx < best) { best = fx; nx = -1; ny = 0; nz = 0; }
    if (!w.solid(ix, iy, iz + 1) && 1 - fz < best) { best = 1 - fz; nx = 0; ny = 0; nz = 1; }
    if (!w.solid(ix, iy, iz - 1) && fz < best) { best = fz; nx = 0; ny = 0; nz = -1; }
    if (!w.solid(ix, iy - 1, iz) && fy < best) { best = fy; nx = 0; ny = -1; nz = 0; }
    if (best > 1e8) {
      // buried: push up to the first free cell above
      let k = 1;
      while (k < 6 && w.solid(ix, iy + k, iz)) k++;
      best = k - fy; nx = 0; ny = 1; nz = 0;
    }
    out[0] = nx; out[1] = ny; out[2] = nz;
    return best * VS;
  }

  /** exit direction out of a body's solid voxel, in world space */
  private bodyExit(b: Body, x: number, y: number, z: number, out: Float64Array): number {
    const g = this.gp;
    b.toGrid(x, y, z, g);
    const ix = Math.floor(g[0]), iy = Math.floor(g[1]), iz = Math.floor(g[2]);
    if (b.at(ix, iy, iz) === 0) return -1;
    const fx = g[0] - ix, fy = g[1] - iy, fz = g[2] - iz;
    let best = 1e9, lx = 0, ly = 1, lz = 0;
    if (!b.at(ix + 1, iy, iz) && 1 - fx < best) { best = 1 - fx; lx = 1; ly = 0; lz = 0; }
    if (!b.at(ix - 1, iy, iz) && fx < best) { best = fx; lx = -1; ly = 0; lz = 0; }
    if (!b.at(ix, iy + 1, iz) && 1 - fy < best) { best = 1 - fy; lx = 0; ly = 1; lz = 0; }
    if (!b.at(ix, iy - 1, iz) && fy < best) { best = fy; lx = 0; ly = -1; lz = 0; }
    if (!b.at(ix, iy, iz + 1) && 1 - fz < best) { best = 1 - fz; lx = 0; ly = 0; lz = 1; }
    if (!b.at(ix, iy, iz - 1) && fz < best) { best = fz; lx = 0; ly = 0; lz = -1; }
    if (best > 1e8) return -1;
    const R = b.R;
    out[0] = R[0] * lx + R[1] * ly + R[2] * lz;
    out[1] = R[3] * lx + R[4] * ly + R[5] * lz;
    out[2] = R[6] * lx + R[7] * ly + R[8] * lz;
    return best * VS;
  }

  step(dt: number): void {
    const t0 = performance.now();
    this.impacts.length = 0;
    const h = dt / this.substeps;
    for (let s = 0; s < this.substeps; s++) this.substep(h);
    this.stepMs = performance.now() - t0;
  }

  private substep(dt: number): void {
    const bodies = this.bodies;
    let active = 0;
    // forces
    for (const b of bodies) {
      if (b.sleeping || b.kinematic || b.invMass === 0) continue;
      active++;
      b.age += dt;
      b.vy -= GRAVITY * dt;
      if (b.onForces) b.onForces(dt);
      this.water(b, dt);
      const ld = Math.exp(-b.linearDamping * dt), ad = Math.exp(-b.angularDamping * dt);
      b.vx *= ld; b.vy *= ld; b.vz *= ld;
      b.wx *= ad; b.wy *= ad; b.wz *= ad;
      b.updateDerived();
    }
    this.activeCount = active;
    // contacts
    for (const c of this.contacts) this.pool.push(c);
    this.contacts.length = 0;
    for (const b of bodies) {
      if (b.sleeping || b.kinematic || b.invMass === 0) continue;
      this.collideWorld(b, dt);
    }
    this.collideBodies(dt);
    // solve
    for (const c of this.contacts) this.prepare(c, dt);
    if (this.warmStart > 0) for (const c of this.contacts) {
      // only bodies that are already settling; collapse and tip-release dynamics stay cold-started
      const b = c.b;
      if (c.a.calmT < 0.25) continue;
      if (b && !b.sleeping && !b.kinematic && b.invMass > 0 && b.calmT < 0.25) continue;
      this.warmStartContact(c);
    }
    for (let it = 0; it < this.iterations; it++) for (const c of this.contacts) this.solve(c);
    // remember each contact's impulse (world space, sample owner's frame) for the next substep
    if (this.warmStart > 0) {
      const next = new Map<number, Map<number, [number, number, number]>>();
      for (const c of this.contacts) {
        if (c.jn <= 0) continue;
        const k = c.sg;
        const jx = (c.jn * c.nx + c.jt * c.tx + c.jb * c.bx) * k;
        const jy = (c.jn * c.ny + c.jt * c.ty + c.jb * c.by) * k;
        const jz = (c.jn * c.nz + c.jt * c.tz + c.jb * c.bz) * k;
        let m = next.get(c.kp);
        if (!m) { m = new Map(); next.set(c.kp, m); }
        m.set(c.ks, [jx, jy, jz]);
      }
      this.warm = next;
    }
    // impacts
    for (const c of this.contacts) {
      if (-c.vn0 > this.impactSpeed && c.jn > 0) {
        this.impacts.push({ body: c.a, other: c.b, x: c.px, y: c.py, z: c.pz, wx: c.wx, wy: c.wy, wz: c.wz, wmat: c.wmat, speed: -c.vn0, impulse: c.jn });
      }
    }
    // integrate
    for (const b of bodies) {
      if (b.sleeping || b.kinematic || b.invMass === 0) continue;
      b.px += b.vx * dt; b.py += b.vy * dt; b.pz += b.vz * dt;
      const { wx, wy, wz } = b;
      let { qx, qy, qz, qw } = b;
      const hx = 0.5 * dt;
      const nqx = qx + hx * (wx * qw + wy * qz - wz * qy);
      const nqy = qy + hx * (wy * qw + wz * qx - wx * qz);
      const nqz = qz + hx * (wz * qw + wx * qy - wy * qx);
      const nqw = qw + hx * (-wx * qx - wy * qy - wz * qz);
      const ql = 1 / Math.hypot(nqx, nqy, nqz, nqw);
      b.qx = nqx * ql; b.qy = nqy * ql; b.qz = nqz * ql; b.qw = nqw * ql;
      b.updateDerived();
    }
    // positional correction against the world
    for (const c of this.contacts) {
      const corr = Math.max(0, c.depth - 0.01) * 0.5;
      if (corr <= 0) continue;
      const a = c.a, b = c.b;
      const wa = a.invMass, wb = b && !b.sleeping && !b.kinematic ? b.invMass : 0;
      const tot = wa + wb;
      if (tot <= 0) continue;
      const ka = corr * wa / tot / Math.max(1, (a.user.nContacts as number) || 1) * 2;
      a.px += c.nx * ka; a.py += c.ny * ka; a.pz += c.nz * ka;
      if (b && wb > 0) {
        const kb = corr * wb / tot / Math.max(1, (b.user.nContacts as number) || 1) * 2;
        b.px -= c.nx * kb; b.py -= c.ny * kb; b.pz -= c.nz * kb;
      }
    }
    // sleep
    for (const b of bodies) {
      if (b.sleeping || b.kinematic || b.invMass === 0) continue;
      const v2 = b.vx * b.vx + b.vy * b.vy + b.vz * b.vz;
      const w2 = b.wx * b.wx + b.wy * b.wy + b.wz * b.wz;
      b.calmT = b.noSleep <= 0 && v2 < 0.25 && w2 < 0.25 ? b.calmT + dt : 0;
      if (b.noSleep > 0) { b.noSleep -= dt; b.sleepTimer = 0; }
      else if (v2 < this.sleepLinear * this.sleepLinear && w2 < this.sleepAngular * this.sleepAngular && b.user.nContacts) {
        b.sleepTimer += dt;
        if (b.sleepTimer > this.sleepTime) { b.sleeping = true; b.vx = b.vy = b.vz = 0; b.wx = b.wy = b.wz = 0; }
      } else b.sleepTimer = 0;
      if (b.py < -20) b.removed = true;
    }
    if (bodies.some((b) => b.removed)) this.bodies = bodies.filter((b) => !b.removed);
  }

  private water(b: Body, dt: number): void {
    const sea = this.seaLevel;
    if (b.minY > sea) { b.submerged = 0; return; }
    const s = b.samples, n = s.length / 3;
    if (n === 0) return;
    let sub = 0;
    const p = this.wp;
    for (let i = 0; i < n; i++) {
      b.toWorld(s[i * 3], s[i * 3 + 1], s[i * 3 + 2], p);
      if (p[1] < sea) sub++;
    }
    const frac = sub / n;
    if (frac > 0 && b.submerged === 0) {
      const sp = -b.vy;
      if (sp > 1.5 && this.splash) this.splash(b.px, sea, b.pz, sp, b);
    }
    b.submerged = frac;
    if (frac <= 0) return;
    // buoyancy through the centre of mass plus righting via sample points
    const vol = b.volume * frac;
    const density = b.mass / Math.max(1e-6, b.volume);
    const lift = WATER_DENSITY * GRAVITY * vol * (b.floats ? 1.0 : 0.85);
    b.vy += lift * b.invMass * dt;
    // drag
    const drag = Math.exp(-(1.6 + (density < WATER_DENSITY ? 1.4 : 0)) * frac * dt);
    b.vx *= drag; b.vy *= drag; b.vz *= drag;
    const adrag = Math.exp(-2.5 * frac * dt);
    b.wx *= adrag; b.wy *= adrag; b.wz *= adrag;
  }

  private collideWorld(b: Body, dt: number): void {
    const s = b.samples, n = s.length / 3;
    const p = this.wp;
    const nrm = new Float64Array(3);
    let count = 0;
    const local: Contact[] = [];
    for (let i = 0; i < n; i++) {
      // pull samples slightly toward the CoM so resting faces sit on top of voxels
      const lx = s[i * 3], ly = s[i * 3 + 1], lz = s[i * 3 + 2];
      b.toWorld(lx * 0.999, ly * 0.999, lz * 0.999, p);
      const d = this.worldExit(p[0], p[1], p[2], nrm);
      if (d < 0) continue;
      const c = this.newContact();
      c.a = b; c.b = null;
      c.px = p[0]; c.py = p[1]; c.pz = p[2];
      c.nx = nrm[0]; c.ny = nrm[1]; c.nz = nrm[2];
      c.depth = d;
      c.wx = Math.floor(p[0] * INV_VS); c.wy = Math.floor(p[1] * INV_VS); c.wz = Math.floor(p[2] * INV_VS);
      c.wmat = this.world.get(c.wx, c.wy, c.wz);
      c.kp = b.id * 1048576; c.ks = i; c.sg = 1;
      local.push(c);
      count++;
    }
    const kept = reduceContacts(local, 12);
    for (const c of local) if (!kept.includes(c)) this.pool.push(c);
    for (const c of kept) this.contacts.push(c);
    b.user.nContacts = kept.length;
  }

  private collideBodies(dt: number): void {
    const bodies = this.bodies;
    const n = bodies.length;
    // sort-and-sweep on x
    const order = bodies.filter((b) => b.collideBodies && b.invMass > 0 || b.kinematic);
    order.sort((a, b) => a.minX - b.minX);
    const nrm = new Float64Array(3);
    const p = this.wp;
    for (let i = 0; i < order.length; i++) {
      const A = order[i];
      for (let j = i + 1; j < order.length; j++) {
        const B = order[j];
        if (B.minX > A.maxX) break;
        if (A.maxY < B.minY || B.maxY < A.minY || A.maxZ < B.minZ || B.maxZ < A.minZ) continue;
        const aActive = !A.sleeping && !A.kinematic, bActive = !B.sleeping && !B.kinematic;
        if (!aActive && !bActive) continue;
        // A's samples into B and B's samples into A
        for (let pass = 0; pass < 2; pass++) {
          const P = pass === 0 ? A : B, Q = pass === 0 ? B : A;
          if (P.sleeping && !(Q.sleeping)) { /* still test: Q may hit sleeping P */ }
          const s = P.samples, m = s.length / 3;
          const local: Contact[] = [];
          for (let k = 0; k < m; k++) {
            P.toWorld(s[k * 3] * 0.999, s[k * 3 + 1] * 0.999, s[k * 3 + 2] * 0.999, p);
            if (p[0] < Q.minX || p[0] > Q.maxX || p[1] < Q.minY || p[1] > Q.maxY || p[2] < Q.minZ || p[2] > Q.maxZ) continue;
            const d = this.bodyExit(Q, p[0], p[1], p[2], nrm);
            if (d < 0) continue;
            const c = this.newContact();
            // the dynamic body is always `a`; a sleeping or kinematic owner of the
            // sample point becomes `b` with the normal reversed
            const swap = P.sleeping || P.kinematic;
            c.a = swap ? Q : P; c.b = swap ? P : Q;
            const sg = swap ? -1 : 1;
            c.px = p[0]; c.py = p[1]; c.pz = p[2];
            c.nx = nrm[0] * sg; c.ny = nrm[1] * sg; c.nz = nrm[2] * sg;
            c.depth = Math.min(d, 0.2);
            c.wx = c.wy = c.wz = 0; c.wmat = 0;
            c.kp = P.id * 1048576 + Q.id; c.ks = k; c.sg = sg;
            local.push(c);
          }
          if (local.length === 0) continue;
          const kept = reduceContacts(local, 8);
          for (const c of local) if (!kept.includes(c)) this.pool.push(c);
          for (const c of kept) this.contacts.push(c);
          // wake sleeping partner on significant relative motion
          const vrel = Math.hypot(A.vx - B.vx, A.vy - B.vy, A.vz - B.vz);
          if (vrel > 0.6) { if (A.sleeping) A.wake(); if (B.sleeping) B.wake(); }
          const owner = P.sleeping || P.kinematic ? Q : P;
          owner.user.nContacts = ((owner.user.nContacts as number) || 0) + 1;
        }
      }
    }
    void n; void dt;
  }

  private prepare(c: Contact, dt: number): void {
    const a = c.a, b = c.b;
    c.rax = c.px - a.px; c.ray = c.py - a.py; c.raz = c.pz - a.pz;
    const bDyn = b && !b.sleeping && !b.kinematic && b.invMass > 0;
    if (b) { c.rbx = c.px - b.px; c.rby = c.py - b.py; c.rbz = c.pz - b.pz; }
    // tangent basis
    const { nx, ny, nz } = c;
    if (Math.abs(nx) > 0.57) { c.tx = ny; c.ty = -nx; c.tz = 0; }
    else { c.tx = 0; c.ty = nz; c.tz = -ny; }
    let tl = Math.hypot(c.tx, c.ty, c.tz); c.tx /= tl; c.ty /= tl; c.tz /= tl;
    c.bx = ny * c.tz - nz * c.ty; c.by = nz * c.tx - nx * c.tz; c.bz = nx * c.ty - ny * c.tx;
    c.massN = 1 / this.effMass(c, nx, ny, nz, bDyn as boolean);
    c.massT = 1 / this.effMass(c, c.tx, c.ty, c.tz, bDyn as boolean);
    c.massB = 1 / this.effMass(c, c.bx, c.by, c.bz, bDyn as boolean);
    c.jn = 0; c.jt = 0; c.jb = 0;
    const vn = this.relVel(c, nx, ny, nz);
    c.vn0 = vn;
    const e = vn < -2.0 ? a.restitution : 0;
    c.bias = -e * vn;
    void dt; tl = 0;
  }

  /** pre-apply the previous substep's impulse at this sample (after every contact's vn0 was taken) */
  private warmStartContact(c: Contact): void {
    const a = c.a;
    const { nx, ny, nz } = c;
    {
      const J = this.warm.get(c.kp)?.get(c.ks);
      if (J) {
        const k = c.sg * this.warmStart;
        const jx = J[0] * k, jy = J[1] * k, jz = J[2] * k;
        const jn = Math.max(0, jx * nx + jy * ny + jz * nz);
        if (jn > 0) {
          const lim = a.friction * jn;
          const jt = Math.max(-lim, Math.min(lim, jx * c.tx + jy * c.ty + jz * c.tz));
          const jb = Math.max(-lim, Math.min(lim, jx * c.bx + jy * c.by + jz * c.bz));
          c.jn = jn; c.jt = jt; c.jb = jb;
          this.apply(c, jn, nx, ny, nz);
          if (jt) this.apply(c, jt, c.tx, c.ty, c.tz);
          if (jb) this.apply(c, jb, c.bx, c.by, c.bz);
        }
      }
    }
  }

  private effMass(c: Contact, dx: number, dy: number, dz: number, bDyn: boolean): number {
    const a = c.a;
    let k = a.invMass;
    // (I^-1 (r x d)) x r . d
    let rx = c.rax, ry = c.ray, rz = c.raz;
    let cx = ry * dz - rz * dy, cy = rz * dx - rx * dz, cz = rx * dy - ry * dx;
    let B = a.invIw;
    let ix = B[0] * cx + B[1] * cy + B[2] * cz, iy = B[3] * cx + B[4] * cy + B[5] * cz, iz = B[6] * cx + B[7] * cy + B[8] * cz;
    k += (iy * rz - iz * ry) * dx + (iz * rx - ix * rz) * dy + (ix * ry - iy * rx) * dz;
    if (bDyn && c.b) {
      const b = c.b;
      k += b.invMass;
      rx = c.rbx; ry = c.rby; rz = c.rbz;
      cx = ry * dz - rz * dy; cy = rz * dx - rx * dz; cz = rx * dy - ry * dx;
      B = b.invIw;
      ix = B[0] * cx + B[1] * cy + B[2] * cz; iy = B[3] * cx + B[4] * cy + B[5] * cz; iz = B[6] * cx + B[7] * cy + B[8] * cz;
      k += (iy * rz - iz * ry) * dx + (iz * rx - ix * rz) * dy + (ix * ry - iy * rx) * dz;
    }
    return k;
  }

  private relVel(c: Contact, dx: number, dy: number, dz: number): number {
    const a = c.a;
    let vx = a.vx + a.wy * c.raz - a.wz * c.ray;
    let vy = a.vy + a.wz * c.rax - a.wx * c.raz;
    let vz = a.vz + a.wx * c.ray - a.wy * c.rax;
    const b = c.b;
    if (b && !b.sleeping) {
      vx -= b.vx + b.wy * c.rbz - b.wz * c.rby;
      vy -= b.vy + b.wz * c.rbx - b.wx * c.rbz;
      vz -= b.vz + b.wx * c.rby - b.wy * c.rbx;
    }
    return vx * dx + vy * dy + vz * dz;
  }

  private apply(c: Contact, j: number, dx: number, dy: number, dz: number): void {
    c.a.applyImpulse(j * dx, j * dy, j * dz, c.rax, c.ray, c.raz);
    const b = c.b;
    if (b && !b.sleeping && !b.kinematic && b.invMass > 0) b.applyImpulse(-j * dx, -j * dy, -j * dz, c.rbx, c.rby, c.rbz);
  }

  private solve(c: Contact): void {
    // normal
    const vn = this.relVel(c, c.nx, c.ny, c.nz);
    let dj = c.massN * (c.bias - vn);
    const old = c.jn;
    c.jn = Math.max(0, old + dj);
    dj = c.jn - old;
    if (dj !== 0) this.apply(c, dj, c.nx, c.ny, c.nz);
    // friction
    const mu = c.a.friction;
    const lim = mu * c.jn;
    let vt = this.relVel(c, c.tx, c.ty, c.tz);
    let jt = -c.massT * vt;
    let o = c.jt;
    c.jt = Math.max(-lim, Math.min(lim, o + jt));
    jt = c.jt - o;
    if (jt !== 0) this.apply(c, jt, c.tx, c.ty, c.tz);
    vt = this.relVel(c, c.bx, c.by, c.bz);
    jt = -c.massB * vt;
    o = c.jb;
    c.jb = Math.max(-lim, Math.min(lim, o + jt));
    jt = c.jb - o;
    if (jt !== 0) this.apply(c, jt, c.bx, c.by, c.bz);
  }

  /** bodies overlapping an axis-aligned box (for the player) */
  overlapsBox(x0: number, y0: number, z0: number, x1: number, y1: number, z1: number, ignore?: Body): boolean {
    const g = this.gp;
    for (const b of this.bodies) {
      if (b === ignore || b.voxelCount < 6) continue;
      if (b.maxX < x0 || b.minX > x1 || b.maxY < y0 || b.minY > y1 || b.maxZ < z0 || b.minZ > z1) continue;
      // test a coarse lattice of points in the box
      for (let yy = y0; yy <= y1 + 1e-6; yy += Math.max(0.2, (y1 - y0) / 6)) {
        for (let xx = x0; xx <= x1 + 1e-6; xx += (x1 - x0) / 2) {
          for (let zz = z0; zz <= z1 + 1e-6; zz += (z1 - z0) / 2) {
            b.toGrid(xx, yy, zz, g);
            if (b.at(Math.floor(g[0]), Math.floor(g[1]), Math.floor(g[2])) !== 0) return true;
          }
        }
      }
    }
    return false;
  }

  /** ray against bodies: returns nearest hit distance */
  raycastBodies(ox: number, oy: number, oz: number, dx: number, dy: number, dz: number, maxT: number): { body: Body; t: number } | null {
    let best: { body: Body; t: number } | null = null;
    const g = this.gp;
    for (const b of this.bodies) {
      // sphere test
      const lx = b.px - ox, ly = b.py - oy, lz = b.pz - oz;
      const tc = lx * dx + ly * dy + lz * dz;
      const d2 = lx * lx + ly * ly + lz * lz - tc * tc;
      if (d2 > b.radius * b.radius) continue;
      const th = Math.sqrt(b.radius * b.radius - d2);
      const ta = Math.max(0, tc - th), tb = Math.min(maxT, tc + th);
      for (let t = ta; t <= tb; t += VS * 0.4) {
        b.toGrid(ox + dx * t, oy + dy * t, oz + dz * t, g);
        if (b.at(Math.floor(g[0]), Math.floor(g[1]), Math.floor(g[2])) !== 0) {
          if (!best || t < best.t) best = { body: b, t };
          break;
        }
      }
    }
    return best;
  }
}

/** keep the deepest contact and a spread of others, at most `max` */
function reduceContacts(cs: Contact[], max: number): Contact[] {
  if (cs.length <= max) return cs;
  cs.sort((a, b) => b.depth - a.depth);
  const out = [cs[0]];
  const minD = new Float64Array(cs.length).fill(Infinity);
  while (out.length < max) {
    const last = out[out.length - 1];
    let bi = -1, bd = -1;
    for (let i = 0; i < cs.length; i++) {
      const c = cs[i];
      const d = (c.px - last.px) ** 2 + (c.py - last.py) ** 2 + (c.pz - last.pz) ** 2;
      if (d < minD[i]) minD[i] = d;
      const score = minD[i] * (1 + c.depth * 20);
      if (minD[i] > 0 && score > bd) { bd = score; bi = i; }
    }
    if (bi < 0 || bd <= 1e-8) break;
    out.push(cs[bi]);
    minD[bi] = 0;
  }
  return out;
}

/** Build a body from world voxel coordinates (flat xyz). Removes nothing. */
export function bodyFromVoxels(world: VoxelWorld, coords: Int32Array | number[]): Body | null {
  const n = coords.length / 3;
  if (n === 0) return null;
  let x0 = Infinity, y0 = Infinity, z0 = Infinity, x1 = -Infinity, y1 = -Infinity, z1 = -Infinity;
  for (let i = 0; i < n; i++) {
    const x = coords[i * 3], y = coords[i * 3 + 1], z = coords[i * 3 + 2];
    if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; if (z < z0) z0 = z; if (z > z1) z1 = z;
  }
  const sx = x1 - x0 + 1, sy = y1 - y0 + 1, sz = z1 - z0 + 1;
  const grid = new Uint8Array(sx * sy * sz);
  let tags: Uint8Array | null = null;
  const tagCount = new Map<number, number>();
  for (let i = 0; i < n; i++) {
    const x = coords[i * 3], y = coords[i * 3 + 1], z = coords[i * 3 + 2];
    const li = (x - x0) + sx * ((z - z0) + sz * (y - y0));
    grid[li] = world.get(x, y, z);
    const t = world.getTag(x, y, z);
    if (t) {
      if (!tags) tags = new Uint8Array(sx * sy * sz);
      tags[li] = t;
      tagCount.set(t & 0x7f, (tagCount.get(t & 0x7f) ?? 0) + 1);
    }
  }
  const b = new Body(sx, sy, sz, grid);
  b.tags = tags;
  let bestTag = 0, bestCount = 0;
  for (const [t, c] of tagCount) if (c > bestCount) { bestTag = t; bestCount = c; }
  b.tag = bestTag;
  b.px = (x0 + b.cx) * VS; b.py = (y0 + b.cy) * VS; b.pz = (z0 + b.cz) * VS;
  b.updateDerived();
  return b;
}
