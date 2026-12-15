// Voxics web runtime: destruction loop.
//
// Owns explosions, structural release (analyzeStructure -> rigid bodies),
// impact damage to the static world, body fracture, brittle glass, chips and
// dust. Game code listens to the events for sound, camera shake and scoring.

import { VoxelWorld, VS, INV_VS, TAG_RUBBLE } from './world';
import { isAnchor, isBrittle, breakImpulseOf, MATERIALS, massOf, paletteRGBJ } from './materials';
import { analyzeStructure, collectPane, FallPiece } from './structure';
import { Body, Physics, bodyFromVoxels, ImpactEvent } from './rigid';
import { Chips, Dust } from './particles';
import { hash3, mulberry32 } from './noise';

export interface DestructionEvents {
  explosion?(x: number, y: number, z: number, r: number): void;
  release?(piece: FallPiece, body: Body | null): void;
  impact?(e: ImpactEvent, broke: number): void;
  shatter?(x: number, y: number, z: number, count: number): void;
  splash?(x: number, y: number, z: number, speed: number): void;
  fracture?(body: Body, pieces: number): void;
  /** a sleeping body is about to be written back as rubble */
  bake?(body: Body): void;
}

export interface BlastOptions {
  /** directional kick for nearby released bodies (unit vector) */
  push?: [number, number, number];
  pushImpulse?: number;
  /** how strongly terrain is cratered relative to structures */
  terrainFactor?: number;
}

function fractureSpeedOf(mat: number): number {
  const m = MATERIALS[mat];
  if (!m) return 8;
  if (m.brittle) return 2;
  if (m.sound === 'metal') return 16;
  if (m.sound === 'wood') return 10;
  if (m.sound === 'leaf') return 6;
  return m.tension > 10e3 ? 9 : 6.5;
}

export class Destruction {
  readonly physics: Physics;
  readonly chips = new Chips(6000);
  readonly dust = new Dust(1600);
  events: DestructionEvents = {};
  private seeds: number[] = [];
  private analysisCooldown = 0;
  private pushes: { x: number; y: number; z: number; r: number; dx: number; dy: number; dz: number; j: number; t: number }[] = [];
  analysisMs = 0;
  maxBodies = 420;
  /** structural strength multiplier (difficulty knob, 1 = default) */
  strength = 1;
  /** global cap on static voxels broken by impacts per frame */
  impactBudget = 10;
  fractureBudget = 3;
  time = 0;
  stats = { released: 0, fractures: 0, impactsBroke: 0, analyses: 0 };
  /** seeded randomness: the same edits replay to the same collapse */
  rng: () => number = mulberry32(0x5eed);

  constructor(public world: VoxelWorld, seaLevel: number) {
    this.physics = new Physics(world);
    this.physics.seaLevel = seaLevel;
    this.chips.seaLevel = seaLevel;
    this.physics.splash = (x, y, z, speed, body) => this.splash(x, y, z, speed, body.mass);
  }

  splash(x: number, y: number, z: number, speed: number, mass: number): void {
    const n = Math.min(60, 6 + Math.floor(Math.sqrt(mass) * speed * 0.15));
    for (let i = 0; i < n; i++) {
      const a = this.rng() * Math.PI * 2, r = this.rng() * 0.6 + 0.2;
      this.chips.spawn(x + Math.cos(a) * r, y + 0.05, z + Math.sin(a) * r,
        Math.cos(a) * (1 + this.rng() * 2), 2 + this.rng() * speed * 0.6, Math.sin(a) * (1 + this.rng() * 2),
        0 /* white set below */, 0.07 + this.rng() * 0.06, 0.6 + this.rng() * 0.5);
      const j = (this.chips.n - 1) * 3;
      this.chips.col[j] = 236; this.chips.col[j + 1] = 246; this.chips.col[j + 2] = 248;
    }
    for (let i = 0; i < Math.min(8, n / 6); i++)
      this.dust.spawn(x + (this.rng() - 0.5), y + 0.2, z + (this.rng() - 0.5), 0, 0.6, 0, 0.5, 1.2, 0.92, 0.96, 0.98, 0.5);
    this.events.splash?.(x, y, z, speed);
  }

  /** remove one static voxel with optional chip; queues structural seeds */
  removeVoxel(x: number, y: number, z: number, chip: boolean, vx = 0, vy = 0, vz = 0): number {
    const m = this.world.get(x, y, z);
    if (m === 0 || (m === 1 /* bedrock */)) return 0;
    if (isBrittle[m]) { this.shatterPane(x, y, z); return m; }
    this.world.set(x, y, z, 0, 0);
    if (chip) {
      this.chips.spawn((x + 0.5) * VS, (y + 0.5) * VS, (z + 0.5) * VS,
        vx + (this.rng() - 0.5) * 3, vy + this.rng() * 3, vz + (this.rng() - 0.5) * 3, m, VS * (0.45 + this.rng() * 0.35), 3 + this.rng() * 3);
    }
    this.seeds.push(x + 1, y, z, x - 1, y, z, x, y + 1, z, x, y - 1, z, x, y, z + 1, x, y, z - 1);
    return m;
  }

  shatterPane(x: number, y: number, z: number): void {
    const pane = collectPane(this.world, x, y, z);
    if (pane.length === 0) return;
    for (let i = 0; i < pane.length; i += 3) {
      const px = pane[i], py = pane[i + 1], pz = pane[i + 2];
      const m = this.world.get(px, py, pz);
      this.world.set(px, py, pz, 0, 0);
      if (this.rng() < 0.7) {
        this.chips.spawn((px + 0.5) * VS, (py + 0.5) * VS, (pz + 0.5) * VS,
          (this.rng() - 0.5) * 2.5, this.rng() * 1.5, (this.rng() - 0.5) * 2.5, m, VS * (0.18 + this.rng() * 0.22), 2.5 + this.rng() * 2);
      }
      this.seeds.push(px + 1, py, pz, px - 1, py, pz, px, py + 1, pz, px, py - 1, pz, px, py, pz + 1, px, py, pz - 1);
    }
    this.events.shatter?.((x + 0.5) * VS, (y + 0.5) * VS, (z + 0.5) * VS, pane.length / 3);
  }

  /** spherical blast at world metres */
  blast(cx: number, cy: number, cz: number, radius: number, power: number, opt: BlastOptions = {}): number {
    const w = this.world;
    const r = radius * INV_VS;
    const gx = cx * INV_VS, gy = cy * INV_VS, gz = cz * INV_VS;
    const ri = Math.ceil(r + 1);
    let removed = 0;
    const tf = opt.terrainFactor ?? 0.55;
    const panes: number[] = [];
    for (let y = Math.floor(gy - ri); y <= Math.ceil(gy + ri); y++)
      for (let z = Math.floor(gz - ri); z <= Math.ceil(gz + ri); z++)
        for (let x = Math.floor(gx - ri); x <= Math.ceil(gx + ri); x++) {
          const m = w.get(x, y, z);
          if (m === 0) continue;
          const dx = x + 0.5 - gx, dy = y + 0.5 - gy, dz = z + 0.5 - gz;
          const d = Math.sqrt(dx * dx + dy * dy + dz * dz);
          const jag = 0.82 + hash3(x, y, z, 5) * 0.36;
          const lim = r * jag * (isAnchor[m] ? tf : 1);
          if (d > lim) {
            if (isBrittle[m] && d < r * 2.6) panes.push(x, y, z);
            continue;
          }
          const k = 1 / Math.max(0.5, d);
          const sp = 4 + power / 2500;
          if (this.removeVoxel(x, y, z, this.rng() < 0.55, dx * k * sp, Math.abs(dy) * k * sp * 0.6 + 2, dz * k * sp) !== 0) removed++;
        }
    for (let i = 0; i < panes.length; i += 3) if (isBrittle[w.get(panes[i], panes[i + 1], panes[i + 2])]) this.shatterPane(panes[i], panes[i + 1], panes[i + 2]);
    // dust and fire flash
    for (let i = 0; i < 14; i++) {
      const a = this.rng() * Math.PI * 2, e = this.rng() * 0.8;
      const s = 1.5 + this.rng() * 2.5;
      this.dust.spawn(cx, cy, cz, Math.cos(a) * s, e * s + 0.5, Math.sin(a) * s, radius * 0.9, 2.2 + this.rng() * 1.5, 0.62, 0.6, 0.56, 0.55);
    }
    // impulses to nearby bodies
    const reach = radius * 3.5;
    for (const b of this.physics.bodies) {
      const dx = b.px - cx, dy = b.py - cy, dz = b.pz - cz;
      const d = Math.hypot(dx, dy, dz);
      if (d > reach + b.radius) continue;
      const f = power * Math.max(0, 1 - Math.max(0, d - b.radius) / reach);
      const k = f / Math.max(0.3, d);
      b.wake();
      b.applyImpulse(dx * k, dy * k + f * 0.3, dz * k, (this.rng() - 0.5) * 0.2, (this.rng() - 0.5) * 0.2, (this.rng() - 0.5) * 0.2);
    }
    if (opt.push) {
      this.pushes.push({ x: cx, y: cy, z: cz, r: reach * 1.4, dx: opt.push[0], dy: opt.push[1], dz: opt.push[2], j: opt.pushImpulse ?? power, t: 0.35 });
    }
    this.events.explosion?.(cx, cy, cz, radius);
    this.analysisCooldown = 0;
    return removed;
  }

  /** run structural analysis on queued seeds and release failing pieces */
  private runAnalysis(): void {
    if (this.seeds.length === 0) return;
    const seeds = this.seeds;
    this.seeds = [];
    const res = analyzeStructure(this.world, seeds, { strength: this.strength });
    this.analysisMs = res.ms;
    this.stats.analyses++;
    // crushed supports turn to chips
    for (let i = 0; i < res.crushed.length; i += 3) this.removeVoxel(res.crushed[i], res.crushed[i + 1], res.crushed[i + 2], this.rng() < 0.5);
    for (const piece of res.pieces) this.release(piece);
  }

  release(piece: FallPiece): Body | null {
    const c = piece.coords;
    const n = c.length / 3;
    const w = this.world;
    // brittle voxels shatter as whole panes instead of riding along
    const keep: number[] = [];
    for (let i = 0; i < n; i++) {
      const x = c[i * 3], y = c[i * 3 + 1], z = c[i * 3 + 2];
      const m = w.get(x, y, z);
      if (m === 0) continue;
      if (isBrittle[m]) { this.shatterPane(x, y, z); continue; }
      keep.push(x, y, z);
    }
    if (keep.length === 0) return null;
    if (piece.reason === 'tip' && piece.dir && keep.length / 3 > 24) this.crushHinge(keep, piece.dir);
    let body: Body | null = null;
    if (keep.length / 3 <= 2) {
      for (let i = 0; i < keep.length; i += 3) this.removeVoxel(keep[i], keep[i + 1], keep[i + 2], true);
    } else {
      body = bodyFromVoxels(w, keep);
      if (body) {
        for (let i = 0; i < keep.length; i += 3) {
          w.set(keep[i], keep[i + 1], keep[i + 2], 0, 0);
          const x = keep[i], y = keep[i + 1], z = keep[i + 2];
          this.seeds.push(x + 1, y, z, x - 1, y, z, x, y + 1, z, x, y - 1, z, x, y, z + 1, x, y, z - 1);
        }
        // a structural release may start from rest (an overturn grows like
        // cosh(t / tau)); keep it awake long enough to show its motion
        body.noSleep = piece.reason === 'tip' ? 5 : 2;
        if (piece.reason === 'tip' && piece.dir) {
          // start the overturn the analysis predicted: rotation about the
          // horizontal axis perpendicular to the overhang direction
          const [ux, uz] = piece.dir;
          const h = Math.max(1, body.radius);
          const w0 = Math.min(0.35, 0.9 / h);
          body.wx += uz * w0; body.wz += -ux * w0;
          body.vx += ux * 0.1; body.vz += uz * 0.1;
        }
        for (const p of this.pushes) {
          const d = Math.hypot(body.px - p.x, body.py - p.y, body.pz - p.z);
          if (d < p.r + body.radius) {
            const f = p.j * (1 - Math.min(1, Math.max(0, d - body.radius) / p.r));
            body.applyImpulse(p.dx * f, p.dy * f, p.dz * f, 0, 0, 0);
          }
        }
        this.physics.add(body);
        this.stats.released++;
        this.enforceCap();
      }
    }
    this.events.release?.(piece, body);
    return body;
  }

  private enforceCap(): void {
    const bodies = this.physics.bodies;
    if (bodies.length <= this.maxBodies) return;
    // bake the oldest sleeping debris into the world as rubble
    const sleeping = bodies.filter((b) => b.sleeping && !b.kinematic && !b.user.keep).sort((a, b) => b.age - a.age);
    let excess = bodies.length - this.maxBodies;
    for (const b of sleeping) {
      if (excess-- <= 0) break;
      this.bake(b);
    }
  }

  /**
   * A piece judged to overturn crushes at its hinge: the bottom of its own
   * footprint on the overhang side of its centre of mass turns to debris, so
   * the rigid support edge ends behind the centre of mass and the overturn
   * the analysis predicted actually happens. Edits keep[] in place.
   */
  private crushHinge(keep: number[], dir: [number, number]): void {
    const w = this.world;
    let m = 0, mx = 0, mz = 0, ymin = Infinity;
    for (let i = 0; i < keep.length; i += 3) {
      const mm = massOf[w.get(keep[i], keep[i + 1], keep[i + 2])];
      m += mm; mx += mm * (keep[i] + 0.5); mz += mm * (keep[i + 2] + 0.5);
      if (keep[i + 1] < ymin) ymin = keep[i + 1];
    }
    if (m <= 0) return;
    const cx = mx / m, cz = mz / m;
    const [ux, uz] = dir;
    let j = 0;
    for (let i = 0; i < keep.length; i += 3) {
      const x = keep[i], y = keep[i + 1], z = keep[i + 2];
      const p = (x + 0.5 - cx) * ux + (z + 0.5 - cz) * uz;
      if (y < ymin + 3 && p > -0.5) { this.removeVoxel(x, y, z, this.rng() < 0.6); continue; }
      keep[j++] = x; keep[j++] = y; keep[j++] = z;
    }
    keep.length = j;
  }

  /** write a body's voxels back into the world as settled rubble */
  bake(b: Body): void {
    this.events.bake?.(b);
    const w = this.world;
    const p = new Float64Array(3);
    for (let j = 0; j < b.sy; j++) for (let k = 0; k < b.sz; k++) for (let i = 0; i < b.sx; i++) {
      const m = b.grid[i + b.sx * (k + b.sz * j)];
      if (m === 0) continue;
      b.toWorld((i + 0.5 - b.cx) * VS, (j + 0.5 - b.cy) * VS, (k + 0.5 - b.cz) * VS, p);
      const x = Math.floor(p[0] * INV_VS), y = Math.floor(p[1] * INV_VS), z = Math.floor(p[2] * INV_VS);
      if (w.get(x, y, z) === 0) {
        const t = b.tags ? b.tags[i + b.sx * (k + b.sz * j)] & 0x7f : b.tag;
        w.set(x, y, z, m, TAG_RUBBLE | t);
      }
    }
    this.physics.remove(b);
  }

  /** split a body into Voronoi-ish fragments around an impact point */
  fracture(b: Body, hx: number, hy: number, hz: number, severity: number): void {
    const n = b.voxelCount;
    if (n < 8 || b.noFracture) return;
    // near threshold a body splits into a few large pieces; the count grows
    // with the impact energy beyond threshold (sev^2 - 1), and above sev = phi
    // this is the original n/180*sev rule (candidate F2)
    const cells = Math.max(2, Math.min(12, Math.round((n / 180) * Math.min(severity, severity * severity - 1)) + 2));
    const g = new Float64Array(3);
    b.toGrid(hx, hy, hz, g);
    // seeds: impact point plus random solid voxels, biased toward the impact
    const solid: number[] = [];
    for (let j = 0; j < b.sy; j++) for (let k = 0; k < b.sz; k++) for (let i = 0; i < b.sx; i++)
      if (b.grid[i + b.sx * (k + b.sz * j)] !== 0) solid.push(i, j, k);
    const seeds: number[] = [g[0], g[1], g[2]];
    for (let s = 1; s < cells; s++) {
      let best = -1, bestScore = -Infinity;
      for (let t = 0; t < 6; t++) {
        const q = Math.floor(this.rng() * (solid.length / 3)) * 3;
        const d = Math.hypot(solid[q] - g[0], solid[q + 1] - g[1], solid[q + 2] - g[2]);
        const score = -d + this.rng() * 6;
        if (score > bestScore) { bestScore = score; best = q; }
      }
      seeds.push(solid[best] + 0.5, solid[best + 1] + 0.5, solid[best + 2] + 0.5);
    }
    const owner = new Int16Array(b.sx * b.sy * b.sz).fill(-1);
    for (let q = 0; q < solid.length; q += 3) {
      const i = solid[q], j = solid[q + 1], k = solid[q + 2];
      let bi = 0, bd = Infinity;
      const jitter = (hash3(i, j, k, b.id) - 0.5) * 1.5;
      for (let s = 0; s < seeds.length; s += 3) {
        const d = Math.hypot(i + 0.5 - seeds[s], j + 0.5 - seeds[s + 1], k + 0.5 - seeds[s + 2]) + jitter;
        if (d < bd) { bd = d; bi = s / 3; }
      }
      owner[i + b.sx * (k + b.sz * j)] = bi;
    }
    // connected components per cell
    const comp = new Int32Array(b.sx * b.sy * b.sz).fill(-1);
    const groups: number[][] = [];
    for (let q = 0; q < solid.length; q += 3) {
      const i0 = solid[q], j0 = solid[q + 1], k0 = solid[q + 2];
      const idx0 = i0 + b.sx * (k0 + b.sz * j0);
      if (comp[idx0] >= 0) continue;
      const o = owner[idx0];
      const gid = groups.length;
      const list: number[] = [];
      const stack = [i0, j0, k0];
      comp[idx0] = gid;
      while (stack.length) {
        const k = stack.pop()!, j = stack.pop()!, i = stack.pop()!;
        list.push(i, j, k);
        const nb = [[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]];
        for (const [di, dj, dk] of nb) {
          const ni = i + di, nj = j + dj, nk = k + dk;
          if (ni < 0 || nj < 0 || nk < 0 || ni >= b.sx || nj >= b.sy || nk >= b.sz) continue;
          const id = ni + b.sx * (nk + b.sz * nj);
          if (comp[id] >= 0 || owner[id] !== o) continue;
          comp[id] = gid;
          stack.push(ni, nj, nk);
        }
      }
      groups.push(list);
    }
    if (groups.length < 2) return;
    const wp = new Float64Array(3);
    const created: Body[] = [];
    for (const list of groups) {
      const cnt = list.length / 3;
      if (cnt <= 2) {
        for (let q = 0; q < list.length; q += 3) {
          const m = b.at(list[q], list[q + 1], list[q + 2]);
          b.toWorld((list[q] + 0.5 - b.cx) * VS, (list[q + 1] + 0.5 - b.cy) * VS, (list[q + 2] + 0.5 - b.cz) * VS, wp);
          const rx = wp[0] - b.px, ry = wp[1] - b.py, rz = wp[2] - b.pz;
          this.chips.spawn(wp[0], wp[1], wp[2], b.vx + b.wy * rz - b.wz * ry, b.vy + b.wz * rx - b.wx * rz + 1, b.vz + b.wx * ry - b.wy * rx, m, VS * 0.8, 4 + this.rng() * 3);
        }
        continue;
      }
      let i0 = Infinity, j0 = Infinity, k0 = Infinity, i1 = -Infinity, j1 = -Infinity, k1 = -Infinity;
      for (let q = 0; q < list.length; q += 3) {
        i0 = Math.min(i0, list[q]); i1 = Math.max(i1, list[q]);
        j0 = Math.min(j0, list[q + 1]); j1 = Math.max(j1, list[q + 1]);
        k0 = Math.min(k0, list[q + 2]); k1 = Math.max(k1, list[q + 2]);
      }
      const sx = i1 - i0 + 1, sy = j1 - j0 + 1, sz = k1 - k0 + 1;
      const grid = new Uint8Array(sx * sy * sz);
      const tags = b.tags ? new Uint8Array(sx * sy * sz) : null;
      for (let q = 0; q < list.length; q += 3) {
        const src = list[q] + b.sx * (list[q + 2] + b.sz * list[q + 1]);
        const dst = (list[q] - i0) + sx * ((list[q + 2] - k0) + sz * (list[q + 1] - j0));
        grid[dst] = b.grid[src];
        if (tags && b.tags) tags[dst] = b.tags[src];
      }
      const nb = new Body(sx, sy, sz, grid);
      nb.tags = tags; nb.tag = b.tag;
      nb.qx = b.qx; nb.qy = b.qy; nb.qz = b.qz; nb.qw = b.qw;
      nb.R.set(b.R);
      // world CoM: child CoM in parent grid units
      b.toWorld((i0 + nb.cx - b.cx) * VS, (j0 + nb.cy - b.cy) * VS, (k0 + nb.cz - b.cz) * VS, wp);
      nb.px = wp[0]; nb.py = wp[1]; nb.pz = wp[2];
      const rx = nb.px - b.px, ry = nb.py - b.py, rz = nb.pz - b.pz;
      nb.vx = b.vx + b.wy * rz - b.wz * ry;
      nb.vy = b.vy + b.wz * rx - b.wx * rz;
      nb.vz = b.vz + b.wx * ry - b.wy * rx;
      nb.wx = b.wx; nb.wy = b.wy; nb.wz = b.wz;
      // fragments spread a little
      const sp = 0.6 * severity;
      nb.vx += (this.rng() - 0.5) * sp; nb.vy += this.rng() * sp * 0.5; nb.vz += (this.rng() - 0.5) * sp;
      nb.age = 0;
      nb.updateDerived();
      created.push(nb);
    }
    this.physics.remove(b);
    for (const nb of created) this.physics.add(nb);
    // dust at the break
    const dc = Math.min(10, 2 + groups.length);
    for (let i = 0; i < dc; i++) this.dust.spawn(hx + (this.rng() - 0.5), hy, hz + (this.rng() - 0.5), (this.rng() - 0.5) * 1.5, 0.8, (this.rng() - 0.5) * 1.5, 0.9, 2.5, 0.68, 0.64, 0.58, 0.5);
    this.stats.fractures++;
    this.events.fracture?.(b, created.length);
    this.enforceCap();
  }

  private handleImpacts(): void {
    let budget = this.impactBudget;
    let fbudget = this.fractureBudget;
    const fractured = new Set<Body>();
    const imps = this.physics.impacts.sort((a, b) => b.impulse * b.speed - a.impulse * a.speed);
    for (const e of imps) {
      let broke = 0;
      // static damage
      if (!e.other && e.wmat !== 0 && budget > 0) {
        const bi = breakImpulseOf[e.wmat];
        const eff = e.impulse * Math.min(3, e.speed / 4);
        if (eff > bi && !isAnchor[e.wmat]) {
          const rad = Math.min(2.2, 0.6 + Math.sqrt(eff / bi) * 0.5);
          const ri = Math.ceil(rad);
          for (let dy = -ri; dy <= ri; dy++) for (let dz = -ri; dz <= ri; dz++) for (let dx = -ri; dx <= ri; dx++) {
            if (dx * dx + dy * dy + dz * dz > rad * rad) continue;
            const x = e.wx + dx, y = e.wy + dy, z = e.wz + dz;
            const m = this.world.get(x, y, z);
            if (m === 0 || isAnchor[m]) continue;
            if (breakImpulseOf[m] > eff * 1.5) continue;
            if (this.removeVoxel(x, y, z, this.rng() < 0.6, e.body.vx * 0.3, 1, e.body.vz * 0.3)) broke++;
          }
          if (broke) budget--;
          this.stats.impactsBroke += broke;
        }
      }
      // fracture of the moving body
      const b = e.body;
      if (fbudget > 0 && !fractured.has(b) && !b.removed && b.voxelCount >= 8 && !b.noFracture) {
        // small pieces are tougher than big ones (shorter lever arms); past
        // 1000 voxels self-weight stress keeps growing with size (square-cube)
        const n = b.voxelCount;
        const fs = weakestLinkSpeed(b) * Math.min(1.5, Math.max(0.65, Math.pow(64 / n, 0.15))) * (n > 1000 ? Math.cbrt(1000 / n) : 1);
        const sev = e.speed / fs;
        if (sev > 1) {
          fractured.add(b);
          fbudget--;
          this.fracture(b, e.x, e.y, e.z, Math.min(3, sev));
        }
      }
      this.events.impact?.(e, broke);
    }
  }

  update(dt: number): void {
    this.time += dt;
    for (const p of this.pushes) p.t -= dt;
    this.pushes = this.pushes.filter((p) => p.t > 0);
    // first analysis right after edits, then throttled during cascades
    this.analysisCooldown -= dt;
    if (this.seeds.length && this.analysisCooldown <= 0) {
      this.runAnalysis();
      this.analysisCooldown = 0.12;
    }
    this.physics.step(dt);
    this.handleImpacts();
    this.chips.update(dt, this.world);
    this.dust.update(dt);
  }

  /** immediate analysis (tests and detonation frames) */
  flush(): void { this.analysisCooldown = 0; this.runAnalysis(); }

  /** remove bodies, chips and dust inside a box (hole resets) */
  clearBox(x0: number, y0: number, z0: number, x1: number, y1: number, z1: number): void {
    for (const b of [...this.physics.bodies]) {
      if (b.user.keep) continue;
      if (b.px >= x0 && b.px <= x1 && b.py >= y0 && b.py <= y1 && b.pz >= z0 && b.pz <= z1) this.physics.remove(b);
    }
    this.chips.clearBox(x0, y0, z0, x1, y1, z1);
    this.seeds = [];
  }
}

/**
 * Fracture speed of a mixed body: it breaks where its weakest major material
 * does. The lowest fractureSpeedOf among materials that make up at least 15%
 * of its voxels (by count), else that of the most common material. A timber
 * pavilion with a copper roof is not as tough as a steel beam.
 */
export function weakestLinkSpeed(b: Body): number {
  const counts = new Map<number, number>();
  const g = b.grid;
  const step = Math.max(1, Math.floor(g.length / 4000));
  let total = 0;
  for (let i = 0; i < g.length; i += step) if (g[i]) { counts.set(g[i], (counts.get(g[i]) ?? 0) + 1); total++; }
  let best = Infinity, common = 0, cc = -1;
  for (const [m, c] of counts) {
    if (c > cc) { cc = c; common = m; }
    if (c >= total * 0.15) best = Math.min(best, fractureSpeedOf(m));
  }
  return best === Infinity ? fractureSpeedOf(common) : best;
}

export function dominantMaterial(b: Body): number {
  const counts = new Map<number, number>();
  const g = b.grid;
  const step = Math.max(1, Math.floor(g.length / 4000));
  for (let i = 0; i < g.length; i += step) if (g[i]) counts.set(g[i], (counts.get(g[i]) ?? 0) + massOf[g[i]]);
  let best = 0, bc = -1;
  for (const [m, c] of counts) if (c > bc) { bc = c; best = m; }
  return best;
}

export { paletteRGBJ };
