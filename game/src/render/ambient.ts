// Ambient life: gulls over the coast and smoke from the island's chimneys.
//
// Render-only. It has its own RNG and never touches the voxel world, the
// destruction loop or the score, so replays and the headless checks are
// unaffected. Nothing here casts shadows (the shadow map is only re-rendered
// when the world changes). A chimney smokes while its cap is standing and
// open to the sky: knock it down, or bury it, and the smoke stops.

import * as THREE from 'three';
import { VoxelWorld, VS } from '../engine/world';
import { mulberry32 } from '../engine/noise';
import { SEA } from '../game/island/plan';

type Box = [number, number, number, number, number, number, number]; // centre xyz, size xyz, colour

/** one non-indexed geometry from coloured boxes (a few voxels' worth of model) */
function boxes(list: Box[]): THREE.BufferGeometry {
  const pos: number[] = [], nor: number[] = [], col: number[] = [];
  const c = new THREE.Color();
  for (const [x, y, z, sx, sy, sz, hex] of list) {
    const g = new THREE.BoxGeometry(sx, sy, sz).toNonIndexed();
    g.translate(x, y, z);
    const p = g.getAttribute('position'), n = g.getAttribute('normal');
    c.setHex(hex);
    for (let i = 0; i < p.count; i++) {
      pos.push(p.getX(i), p.getY(i), p.getZ(i));
      nor.push(n.getX(i), n.getY(i), n.getZ(i));
      col.push(c.r, c.g, c.b);
    }
    g.dispose();
  }
  const out = new THREE.BufferGeometry();
  out.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
  out.setAttribute('normal', new THREE.Float32BufferAttribute(nor, 3));
  out.setAttribute('color', new THREE.Float32BufferAttribute(col, 3));
  return out;
}

const WHITE = 0xf4f2ec, GREY = 0xc9ccd0, DARK = 0x3a3d42, BEAK = 0xe8b23a;

interface Gull {
  cx: number; cz: number; r0: number; y0: number;
  w: number; theta: number; phase: number;
  flapT: number; flapping: boolean;
}

interface Puff { x: number; y: number; z: number; vx: number; vy: number; vz: number; age: number; life: number; s: number; spin: number }

/** coastal places the gulls work: centre (m), radius (m), how many */
const FLOCKS: { c: [number, number]; r: number; n: number }[] = [
  { c: [158, 176], r: 16, n: 6 }, // Saltmouth harbour
  { c: [222, 100], r: 12, n: 4 }, // the pier head off Coral Strand
  { c: [40, 36], r: 18, n: 4 },   // Gull Point
  { c: [22, 198], r: 10, n: 3 },  // the Stack
  { c: [26, 132], r: 14, n: 3 },  // Gannet Ledge
];

export class Ambient {
  readonly group = new THREE.Group();
  private readonly rng = mulberry32(0x5ea611);
  private readonly gulls: Gull[] = [];
  private readonly body: THREE.InstancedMesh;
  private readonly wingL: THREE.InstancedMesh;
  private readonly wingR: THREE.InstancedMesh;
  private readonly smoke: THREE.InstancedMesh;
  private readonly puffs: Puff[] = [];
  private readonly chimneys: { x: number; y: number; z: number; cx: number; cy: number; cz: number; t: number; live: boolean }[] = [];
  private checkT = 0;
  /** gull calls: own RNG so the flight paths are unchanged; listener hook set by the app */
  private readonly callRng = mulberry32(0xca11);
  private callT = 3;
  private gullPos = new Float32Array(0);
  onCall: ((x: number, y: number, z: number, n: number) => void) | null = null;
  calls = 0;
  private readonly m = new THREE.Matrix4();
  private readonly m2 = new THREE.Matrix4();
  private readonly q = new THREE.Quaternion();
  private readonly e = new THREE.Euler(0, 0, 0, 'YXZ');
  private readonly v = new THREE.Vector3();
  private readonly s = new THREE.Vector3(1, 1, 1);
  private static readonly MAX_PUFFS = 600;
  private static readonly WIND: [number, number] = [0.55, 0.25];

  /** chimneys: (x, y, z, x2, z2) voxel coordinates of each cap's two corners */
  constructor(private readonly world: VoxelWorld, chimneys: number[]) {
    // a little emissive so undersides seen from the ground stay pale
    const mat = new THREE.MeshLambertMaterial({ vertexColors: true, emissive: 0x3c3c3c });
    // a gull, about 0.7 m long: body along +z, head forward, dark tail tip
    const bodyG = boxes([
      [0, 0, 0, 0.2, 0.18, 0.5, WHITE],
      [0, 0.06, 0.3, 0.14, 0.14, 0.14, WHITE],
      [0, 0.04, 0.41, 0.05, 0.04, 0.09, BEAK],
      [0, 0.02, -0.3, 0.16, 0.06, 0.14, GREY],
    ]);
    // wings hinge at the shoulder (x = 0): grey with a dark tip
    const wing = (side: number) => boxes([
      [side * 0.3, 0, 0.02, 0.6, 0.035, 0.22, GREY],
      [side * 0.68, 0, -0.01, 0.16, 0.035, 0.17, DARK],
    ]);
    let n = 0;
    for (const f of FLOCKS) n += f.n;
    this.body = new THREE.InstancedMesh(bodyG, mat, n);
    this.wingL = new THREE.InstancedMesh(wing(-1), mat, n);
    this.wingR = new THREE.InstancedMesh(wing(1), mat, n);
    for (const im of [this.body, this.wingL, this.wingR]) { im.frustumCulled = false; im.castShadow = false; im.receiveShadow = false; }
    this.group.add(this.body, this.wingL, this.wingR);

    for (const f of FLOCKS) {
      // fly clear of whatever stands under the circle
      let top = SEA;
      for (let k = 0; k < 24; k++) {
        const a = (k / 24) * Math.PI * 2;
        for (const rr of [0, f.r * 0.5, f.r, f.r + 4]) top = Math.max(top, this.columnTop(f.c[0] + Math.cos(a) * rr, f.c[1] + Math.sin(a) * rr));
      }
      for (let i = 0; i < f.n; i++) {
        const dir = this.rng() < 0.7 ? 1 : -1;
        this.gulls.push({
          cx: f.c[0] + (this.rng() - 0.5) * 6, cz: f.c[1] + (this.rng() - 0.5) * 6,
          r0: f.r * (0.55 + this.rng() * 0.6), y0: top + 5 + this.rng() * 7,
          w: dir * (0.28 + this.rng() * 0.22), theta: this.rng() * Math.PI * 2, phase: this.rng() * 10,
          flapT: this.rng() * 2, flapping: this.rng() < 0.5,
        });
      }
    }

    for (let i = 0; i + 4 < chimneys.length; i += 5) {
      const [x, y, z, x2, z2] = chimneys.slice(i, i + 5);
      this.chimneys.push({ x, y, z, cx: ((x + x2) / 2 + 0.5) * VS, cy: (y + 1) * VS + 0.1, cz: ((z + z2) / 2 + 0.5) * VS, t: this.rng(), live: true });
    }
    // mostly emissive: soft, low-contrast faces read as smoke, not floating blocks
    const smokeMat = new THREE.MeshLambertMaterial({ color: 0x84817c, emissive: 0x67645f, transparent: true, opacity: 0.45, depthWrite: false });
    this.smoke = new THREE.InstancedMesh(new THREE.BoxGeometry(1, 1, 1), smokeMat, Ambient.MAX_PUFFS);
    this.smoke.count = 0;
    this.smoke.frustumCulled = false;
    this.smoke.castShadow = false;
    this.group.add(this.smoke);
  }

  get chimneyCount(): number { return this.chimneys.length; }
  get smokingCount(): number { return this.chimneys.filter((c) => c.live).length; }
  get puffCount(): number { return this.puffs.length; }

  private columnTop(xm: number, zm: number): number {
    const x = Math.floor(xm / VS), z = Math.floor(zm / VS);
    if (x < 0 || z < 0 || x >= this.world.nx || z >= this.world.nz) return SEA;
    for (let y = this.world.ny - 1; y >= 0; y--) if (this.world.get(x, y, z)) return (y + 1) * VS;
    return SEA;
  }

  update(dt: number, time: number, cam: THREE.Vector3): void {
    dt = Math.min(dt, 0.1);
    if (this.gullPos.length !== this.gulls.length * 3) this.gullPos = new Float32Array(this.gulls.length * 3);
    // ------------------------------------------------------------- gulls
    for (let i = 0; i < this.gulls.length; i++) {
      const g = this.gulls[i];
      g.theta += g.w * dt;
      g.flapT -= dt;
      if (g.flapT <= 0) { g.flapping = !g.flapping; g.flapT = g.flapping ? 0.8 + this.rng() * 1.2 : 1.5 + this.rng() * 2.5; }
      const r = g.r0 + 2 * Math.sin(time * 0.11 + g.phase);
      const x = g.cx + Math.cos(g.theta) * r, z = g.cz + Math.sin(g.theta) * r;
      const y = g.y0 + 1.2 * Math.sin(time * 0.23 + g.phase);
      const sgn = Math.sign(g.w);
      const dx = -Math.sin(g.theta) * sgn, dz = Math.cos(g.theta) * sgn;
      this.e.set(Math.sin(time * 0.5 + g.phase) * 0.06, Math.atan2(dx, dz), sgn * 0.32); // bank into the turn
      this.q.setFromEuler(this.e);
      this.v.set(x, y, z);
      this.gullPos[i * 3] = x; this.gullPos[i * 3 + 1] = y; this.gullPos[i * 3 + 2] = z;
      this.m.compose(this.v, this.q, this.s);
      this.body.setMatrixAt(i, this.m);
      const flap = g.flapping ? 0.15 + 0.55 * Math.sin(time * 15 + g.phase * 3) : 0.14;
      this.m2.makeRotationZ(-flap).setPosition(-0.09, 0.04, 0.02); // positive flap raises the wing
      this.wingL.setMatrixAt(i, this.m2.premultiply(this.m));
      this.m2.makeRotationZ(flap).setPosition(0.09, 0.04, 0.02);
      this.wingR.setMatrixAt(i, this.m2.premultiply(this.m));
    }
    this.body.instanceMatrix.needsUpdate = true;
    this.wingL.instanceMatrix.needsUpdate = true;
    this.wingR.instanceMatrix.needsUpdate = true;
    // a gull within earshot calls now and then (sound only)
    this.callT -= dt;
    if (this.callT <= 0) {
      this.callT = 2.5 + this.callRng() * 6;
      let near = 0, pick = -1;
      for (let i = 0; i < this.gulls.length; i++) {
        if (Math.hypot(this.gullPos[i * 3] - cam.x, this.gullPos[i * 3 + 1] - cam.y, this.gullPos[i * 3 + 2] - cam.z) >= 80) continue;
        near++;
        if (this.callRng() * near < 1) pick = i; // reservoir: uniform among those in earshot
      }
      if (pick >= 0 && this.onCall) {
        this.calls++;
        this.onCall(this.gullPos[pick * 3], this.gullPos[pick * 3 + 1], this.gullPos[pick * 3 + 2], 1 + Math.floor(this.callRng() * 4));
      }
    }

    // ------------------------------------------------------------- smoke
    this.checkT -= dt;
    if (this.checkT <= 0) {
      this.checkT = 1;
      for (const c of this.chimneys) c.live = this.world.get(c.x, c.y, c.z) !== 0 && this.world.get(c.x, c.y + 1, c.z) === 0;
    }
    for (const c of this.chimneys) {
      if (!c.live) continue;
      const ddx = c.cx - cam.x, ddz = c.cz - cam.z;
      if (ddx * ddx + ddz * ddz > 130 * 130) continue;
      c.t -= dt;
      if (c.t > 0 || this.puffs.length >= Ambient.MAX_PUFFS) continue;
      c.t = 0.26 + this.rng() * 0.2;
      this.puffs.push({
        x: c.cx + (this.rng() - 0.5) * 0.2, y: c.cy, z: c.cz + (this.rng() - 0.5) * 0.2,
        vx: (this.rng() - 0.5) * 0.15, vy: 0.75 + this.rng() * 0.3, vz: (this.rng() - 0.5) * 0.15,
        age: 0, life: 4 + this.rng() * 2, s: 0.18 + this.rng() * 0.08, spin: (this.rng() - 0.5) * 1.2,
      });
    }
    const [wx, wz] = Ambient.WIND;
    let n = 0;
    for (let i = 0; i < this.puffs.length; i++) {
      const p = this.puffs[i];
      p.age += dt;
      if (p.age >= p.life) continue;
      const k = p.age / p.life;
      p.vy *= 1 - 0.25 * dt;
      p.x += (p.vx + wx * k) * dt; p.y += p.vy * dt; p.z += (p.vz + wz * k) * dt;
      const size = p.s * (1 + 1.8 * k) * (k > 0.6 ? (1 - k) / 0.4 : 1);
      this.e.set(0, p.spin * p.age, 0);
      this.q.setFromEuler(this.e);
      this.v.set(p.x, p.y, p.z);
      this.s.setScalar(size);
      this.m.compose(this.v, this.q, this.s);
      this.smoke.setMatrixAt(n, this.m);
      this.puffs[n++] = p;
    }
    this.s.setScalar(1);
    this.puffs.length = n;
    this.smoke.count = n;
    this.smoke.instanceMatrix.needsUpdate = true;
  }
}
