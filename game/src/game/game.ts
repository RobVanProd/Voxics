// Keystone Isle: game shell. Owns the world, the simulation, the player and
// the camera, and hosts the mission layer (course.ts) and vehicles.

import * as THREE from 'three';
import { VoxelWorld, VS, INV_VS, raycastVoxels, RayHit } from '../engine/world';
import { Destruction } from '../engine/destruction';
import { Input } from '../engine/input';
import { WorldRenderer } from '../render/renderer';
import { Water } from '../render/water';
import { Ambient } from '../render/ambient';
import { Body, ImpactEvent } from '../engine/rigid';
import { MATERIALS } from '../engine/materials';
import { mulberry32 } from '../engine/noise';
import { BodyRenderer, ParticleRenderer } from '../render/dynamic';
import { Player } from './player';
import { CLUBS, Club } from './clubs';
import { SEA, WORLD_W, WORLD_D, WORLD_H } from './island/plan';
import { Terrain } from './island/terrain';

export interface Charge {
  x: number; y: number; z: number; // world metres, blast centre
  nx: number; ny: number; nz: number; // surface normal
  dx: number; dy: number; dz: number; // aim direction at placement
  club: Club;
  mesh: THREE.Object3D;
  t: number;
}

export interface GameHooks {
  update?(dt: number): void;
  /** return false to veto placing a charge */
  canPlace?(x: number, y: number, z: number): boolean;
  onFire?(charges: Charge[]): void;
  onPlace?(c: Charge): void;
}

export type CamMode = 'walk' | 'drive' | 'cinematic' | 'free';

export class Game {
  readonly world: VoxelWorld;
  readonly destruction: Destruction;
  readonly renderer: WorldRenderer;
  readonly water: Water;
  /** gulls and chimney smoke (render-only); set by setAmbient */
  ambient: Ambient | null = null;
  /** slow motion, set by the app: sim seconds per real second, and how far behind the last step to draw */
  timeScale = 1;
  renderLag = 0;
  /** in slow motion: each body's pose at the start of the latest step, [px,py,pz,qx,qy,qz,qw,stepNo] (display only) */
  private readonly prevPose = new WeakMap<Body, Float64Array>();
  private stepNo = 0;
  readonly bodies: BodyRenderer;
  readonly particles: ParticleRenderer;
  readonly player: Player;
  readonly input: Input;
  readonly canvas: HTMLCanvasElement;
  terrain!: Terrain;
  hooks: GameHooks[] = [];
  clubIndex = 1;
  charges: Charge[] = [];
  firing: Charge[] = [];
  fireTimer = 0;
  camMode: CamMode = 'walk';
  time = 0;
  paused = false;
  shake = 0;
  fov = 72;
  sensitivity = 0.0022;
  aim: (RayHit & { px: number; py: number; pz: number }) | null = null;
  reach = 7;
  /** the app turns the charge preview on only while a charge can be placed */
  previewEnabled = true;
  private preview: THREE.Mesh;
  private previewRing: THREE.Mesh;
  private chargeGeo = new THREE.BoxGeometry(0.22, 0.22, 0.22);
  private chargeMats = new Map<string, THREE.MeshBasicMaterial>();
  /** cinematic camera target (set by course) */
  cine: { pos: THREE.Vector3; look: THREE.Vector3; t: number; dur: number } | null = null;
  /** when set, camera follows this (vehicles) */
  follow: { pos: THREE.Vector3; yaw: number; dist: number; height: number } | null = null;
  fpsSmoothed = 60;
  listeners: { explosion?: (x: number, y: number, z: number, r: number) => void } = {};
  /** set by the app: step out of any vehicle, and where the driven vehicle is */
  leaveVehicle?: () => void;
  vehiclePos?: () => THREE.Vector3 | null;
  /** bring a vehicle of this kind to a waiting spot (ram holes) */
  parkVehicle?: (kind: 'truck' | 'buggy', x: number, z: number, yaw: number) => void;

  constructor(canvas: HTMLCanvasElement, world: VoxelWorld, terrain: Terrain) {
    this.canvas = canvas;
    this.world = world;
    this.terrain = terrain;
    this.renderer = new WorldRenderer(canvas);
    this.renderer.setWorld(world);
    this.water = new Water(terrain.height, terrain.nx, terrain.nz, 4, this.renderer.sunDir);
    this.renderer.scene.add(this.water.mesh);
    this.destruction = new Destruction(world, SEA);
    this.bodies = new BodyRenderer(this.renderer.opaqueMat, this.renderer.glassMat);
    this.renderer.scene.add(this.bodies.group);
    this.particles = new ParticleRenderer(this.destruction.chips, this.destruction.dust);
    this.renderer.scene.add(this.particles.chipsMesh, this.particles.dustPoints);
    this.player = new Player(world);
    this.player.extra = { overlapsBox: (a, b, c, d, e, f) => this.destruction.physics.overlapsBox(a, b, c, d, e, f) };
    this.input = new Input(canvas);
    this.preview = new THREE.Mesh(
      new THREE.SphereGeometry(1, 20, 12),
      new THREE.MeshBasicMaterial({ color: 0xffffff, transparent: true, opacity: 0.13, depthWrite: false }),
    );
    this.preview.renderOrder = 30;
    this.previewRing = new THREE.Mesh(
      new THREE.RingGeometry(0.92, 1.0, 40),
      new THREE.MeshBasicMaterial({ color: 0xffffff, transparent: true, opacity: 0.8, depthWrite: false, side: THREE.DoubleSide }),
    );
    this.previewRing.renderOrder = 31;
    this.renderer.scene.add(this.preview, this.previewRing);
    this.destruction.events.explosion = (x, y, z, r) => {
      const d = this.renderer.camera.position.distanceTo(new THREE.Vector3(x, y, z));
      this.shake = Math.max(this.shake, Math.min(1.2, (r * 6) / Math.max(4, d)));
      this.listeners.explosion?.(x, y, z, r);
    };
    this.resize();
    window.addEventListener('resize', () => this.resize());
  }

  resize(): void {
    const w = window.innerWidth, h = window.innerHeight;
    this.renderer.resize(w, h);
    this.particles.setViewportHeight(h, this.renderer.camera.fov);
  }

  get club(): Club { return CLUBS[this.clubIndex]; }

  eye(): THREE.Vector3 {
    return new THREE.Vector3(this.player.x, this.player.eyeY(), this.player.z);
  }

  lookDir(): THREE.Vector3 {
    const p = this.player;
    return new THREE.Vector3(-Math.sin(p.yaw) * Math.cos(p.pitch), Math.sin(p.pitch), -Math.cos(p.yaw) * Math.cos(p.pitch));
  }

  /** aim ray from the eye against voxels and bodies */
  updateAim(): void {
    const e = this.eye(), d = this.lookDir();
    const hit = raycastVoxels(this.world, e.x * INV_VS, e.y * INV_VS, e.z * INV_VS, d.x, d.y, d.z, this.reach * INV_VS);
    if (!hit) { this.aim = null; return; }
    const t = hit.t * VS;
    this.aim = { ...hit, px: e.x + d.x * t, py: e.y + d.y * t, pz: e.z + d.z * t };
  }

  chargeMaterial(club: Club): THREE.MeshBasicMaterial {
    let m = this.chargeMats.get(club.id);
    if (!m) { m = new THREE.MeshBasicMaterial({ color: club.color }); this.chargeMats.set(club.id, m); }
    return m;
  }

  /**
   * Place a charge where a screen point looks (touch: where the player
   * tapped). ndcX and ndcY are normalised device coordinates. The ray starts
   * at the eye with the same reach as the crosshair aim.
   */
  placeChargeAtScreen(ndcX: number, ndcY: number, club = this.club): Charge | null | 'far' {
    const cam = this.renderer.camera;
    const d = new THREE.Vector3(ndcX, ndcY, 0.5).unproject(cam).sub(cam.position).normalize();
    const e = this.eye();
    const hit = raycastVoxels(this.world, e.x * INV_VS, e.y * INV_VS, e.z * INV_VS, d.x, d.y, d.z, this.reach * INV_VS);
    if (!hit) return 'far';
    const t = hit.t * VS;
    const saved = this.aim;
    this.aim = { ...hit, px: e.x + d.x * t, py: e.y + d.y * t, pz: e.z + d.z * t };
    const c = this.placeCharge(club, d);
    this.aim = saved;
    return c;
  }

  placeCharge(club = this.club, dir?: THREE.Vector3): Charge | null {
    const a = this.aim;
    if (!a) return null;
    const r = club.radius;
    const embed = Math.min(r * 0.45, 0.35);
    const x = a.px - a.nx * embed, y = a.py - a.ny * embed, z = a.pz - a.nz * embed;
    for (const h of this.hooks) if (h.canPlace && !h.canPlace(x, y, z)) return null;
    const d = dir ?? this.lookDir();
    return this.addCharge(x, y, z, a.nx, a.ny, a.nz, d.x, d.y, d.z, club, a.px, a.py, a.pz);
  }

  addCharge(x: number, y: number, z: number, nx: number, ny: number, nz: number, dx: number, dy: number, dz: number, club: Club, sx = x, sy = y, sz = z): Charge {
    const mesh = new THREE.Mesh(this.chargeGeo, this.chargeMaterial(club));
    mesh.position.set(sx + nx * 0.08, sy + ny * 0.08, sz + nz * 0.08);
    this.renderer.scene.add(mesh);
    const c: Charge = { x, y, z, nx, ny, nz, dx, dy, dz, club, mesh, t: 0 };
    this.charges.push(c);
    for (const h of this.hooks) h.onPlace?.(c);
    return c;
  }

  removeLastCharge(): void {
    const c = this.charges.pop();
    if (c) this.renderer.scene.remove(c.mesh);
  }

  clearCharges(): void {
    for (const c of this.charges) this.renderer.scene.remove(c.mesh);
    this.charges = [];
  }

  fire(): Charge[] {
    if (this.charges.length === 0 || this.firing.length) return [];
    const list = this.charges;
    this.charges = [];
    this.firing = list.slice();
    this.fireTimer = 0.0;
    for (const h of this.hooks) h.onFire?.(list);
    return list;
  }

  private detonate(c: Charge): void {
    this.renderer.scene.remove(c.mesh);
    const push = c.club.push > 0 ? [c.dx, c.dy * 0.3, c.dz] as [number, number, number] : undefined;
    if (push) { const l = Math.hypot(push[0], push[1], push[2]); push[0] /= l; push[1] /= l; push[2] /= l; }
    this.destruction.blast(c.x, c.y, c.z, c.club.radius, c.club.power, { push, pushImpulse: c.club.push });
    this.destruction.flush();
  }

  /** fixed-step simulation */
  step(dt: number): void {
    this.stepNo++;
    if (this.timeScale < 1) {
      for (const b of this.destruction.physics.bodies) {
        if (b.sleeping) continue;
        let pr = this.prevPose.get(b);
        if (!pr) { pr = new Float64Array(8); this.prevPose.set(b, pr); }
        pr[0] = b.px; pr[1] = b.py; pr[2] = b.pz; pr[3] = b.qx; pr[4] = b.qy; pr[5] = b.qz; pr[6] = b.qw; pr[7] = this.stepNo;
      }
    }
    this.time += dt;
    if (this.firing.length) {
      this.fireTimer -= dt;
      if (this.fireTimer <= 0) {
        const c = this.firing.shift()!;
        this.detonate(c);
        this.fireTimer = 0.16;
      }
    }
    for (const c of this.charges) {
      c.t += dt;
      c.mesh.visible = Math.sin(c.t * 10) > -0.3;
    }
    this.destruction.update(dt);
    for (const h of this.hooks) h.update?.(dt);
  }

  walkInput(dt: number): void {
    const inp = this.input;
    const p = this.player;
    if (inp.looking) {
      p.yaw -= inp.mouseDX * this.sensitivity;
      p.pitch -= inp.mouseDY * this.sensitivity;
      p.pitch = Math.max(-1.5, Math.min(1.5, p.pitch));
    }
    let f = (inp.key('KeyW') ? 1 : 0) - (inp.key('KeyS') ? 1 : 0);
    let s = (inp.key('KeyD') ? 1 : 0) - (inp.key('KeyA') ? 1 : 0);
    const st = inp.stick;
    if (st) { f = Math.max(-1, Math.min(1, f + st.y)); s = Math.max(-1, Math.min(1, s + st.x)); }
    // on a stick, pushing to the rim runs
    p.update(dt, f, s, inp.key('Space'), inp.key('ShiftLeft') || inp.key('ShiftRight') || (!!st && Math.hypot(st.x, st.y) > 0.92));
  }

  updateCamera(dt: number): void {
    const cam = this.renderer.camera;
    if (this.cine) {
      const c = this.cine;
      c.t += dt;
      cam.position.lerp(c.pos, 1 - Math.exp(-dt * 3));
      const look = new THREE.Vector3();
      cam.getWorldDirection(look);
      const want = c.look.clone().sub(cam.position).normalize();
      look.lerp(want, 1 - Math.exp(-dt * 5));
      cam.lookAt(cam.position.clone().add(look));
    } else if (this.follow) {
      const f = this.follow;
      const target = f.pos.clone();
      const back = new THREE.Vector3(Math.sin(f.yaw), 0, Math.cos(f.yaw)).multiplyScalar(f.dist);
      const want = target.clone().add(back).add(new THREE.Vector3(0, f.height, 0));
      // keep the camera out of terrain
      const ty = this.terrain.heightAt(want.x, want.z) + 1.2;
      if (want.y < ty) want.y = ty;
      // and in front of walls: pull it in along the ray from the vehicle
      const eye = new THREE.Vector3(target.x, target.y + 1.2, target.z);
      const ray = want.clone().sub(eye);
      const len = ray.length();
      ray.divideScalar(len || 1);
      const hit = raycastVoxels(this.world, eye.x * INV_VS, eye.y * INV_VS, eye.z * INV_VS, ray.x, ray.y, ray.z, len * INV_VS);
      if (hit) {
        want.copy(eye).addScaledVector(ray, Math.max(0.6, hit.t * VS - 0.35));
        cam.position.copy(want);
      } else cam.position.lerp(want, 1 - Math.exp(-dt * 6));
      cam.lookAt(target.x, target.y + 1.2, target.z);
    } else {
      const p = this.player;
      cam.position.set(p.x, p.eyeY(), p.z);
      cam.rotation.set(p.pitch, p.yaw, 0, 'YXZ');
    }
    if (this.shake > 0.001) {
      const s = this.shake * 0.25;
      cam.position.x += (Math.random() - 0.5) * s;
      cam.position.y += (Math.random() - 0.5) * s;
      cam.position.z += (Math.random() - 0.5) * s;
      cam.rotation.z += (Math.random() - 0.5) * s * 0.1;
      this.shake *= Math.exp(-dt * 5);
    }
    if (cam.fov !== this.fov) { cam.fov = this.fov; cam.updateProjectionMatrix(); }
  }

  updatePreview(): void {
    const a = this.aim;
    const show = a && this.previewEnabled && this.camMode === 'walk' && !this.cine;
    this.preview.visible = !!show;
    this.previewRing.visible = !!show;
    if (!show || !a) return;
    const r = this.club.radius;
    const embed = Math.min(r * 0.45, 0.35);
    this.preview.position.set(a.px - a.nx * embed, a.py - a.ny * embed, a.pz - a.nz * embed);
    this.preview.scale.setScalar(r);
    (this.preview.material as THREE.MeshBasicMaterial).color.setHex(this.club.color);
    this.previewRing.position.set(a.px + a.nx * 0.03, a.py + a.ny * 0.03, a.pz + a.nz * 0.03);
    this.previewRing.lookAt(a.px + a.nx, a.py + a.ny, a.pz + a.nz);
    this.previewRing.scale.setScalar(r * 0.9);
    (this.previewRing.material as THREE.MeshBasicMaterial).color.setHex(this.club.color);
  }

  private readonly feelRng = mulberry32(0xd057);
  private feelCool = new Map<number, number>();

  /**
   * Weight for a heavy landing: when a large body hits, kick up a ring of
   * dust tinted by the ground and shake the camera with distance. Visual
   * only: it spawns into the dust renderer with its own RNG and changes no
   * body, voxel or score. Rate-limited per body.
   */
  impactFeel(e: ImpactEvent): void {
    const b = e.body, n = b.voxelCount;
    if (n < 300 || e.impulse < 40000 || e.y < SEA + 0.4) return;
    const now = this.time, last = this.feelCool.get(b.id) ?? -1;
    if (now - last < 0.35) return;
    this.feelCool.set(b.id, now);
    if (this.feelCool.size > 256) this.feelCool.clear();
    const k = Math.sqrt(e.impulse / 40000);
    const count = Math.max(4, Math.min(36, Math.round(k * 6)));
    const ring = 0.6 + Math.cbrt(n) * 0.07;
    const c = MATERIALS[e.wmat]?.color ?? [150, 140, 125];
    const cr = (c[0] / 255) * 0.45 + 0.4, cg = (c[1] / 255) * 0.45 + 0.37, cb = (c[2] / 255) * 0.45 + 0.33;
    const R = this.feelRng;
    for (let i = 0; i < count; i++) {
      const a = (i / count) * Math.PI * 2 + R() * 0.5;
      const out = 1.5 + R() * 2.5 * Math.min(2, k * 0.5);
      this.destruction.dust.spawn(e.x + Math.cos(a) * ring, e.y + 0.2, e.z + Math.sin(a) * ring,
        Math.cos(a) * out, 0.4 + R() * 1.1, Math.sin(a) * out,
        0.9 + R() * 0.8 * Math.min(2, k * 0.4), 2 + R() * 1.6, cr, cg, cb, 0.5);
    }
    const d = this.renderer.camera.position.distanceTo(new THREE.Vector3(e.x, e.y, e.z));
    this.shake = Math.max(this.shake, Math.min(0.6, (k * 2.2) / Math.max(8, d)));
  }

  /** start the ambient layer: chimneys are Island.chimneys */
  setAmbient(chimneys: number[]): void {
    this.ambient = new Ambient(this.world, chimneys);
    this.renderer.scene.add(this.ambient.group);
  }

  render(dt: number): void {
    this.renderer.updateChunks();
    this.bodies.sync(this.destruction.physics.bodies, this.renderLag / (1 / 60), this.prevPose, this.stepNo);
    this.particles.update(this.renderLag);
    this.water.update(this.time);
    const cam = this.renderer.camera;
    this.ambient?.update(dt * this.timeScale, this.time, cam.position);
    const focus = this.follow ? this.follow.pos : this.cine ? this.cine.look : cam.position.clone().add(cam.getWorldDirection(new THREE.Vector3()).multiplyScalar(25));
    const dynamic = this.destruction.physics.activeCount > 0 || this.firing.length > 0 || !!this.follow || this.particles.chipsMesh.count > 0;
    this.renderer.updateSun(focus, dynamic);
    this.updatePreview();
    // underwater tint
    const under = cam.position.y < SEA - 0.05;
    const fog = this.renderer.scene.fog as THREE.Fog;
    if (under) { fog.color.setRGB(0.1, 0.35, 0.42); fog.near = 1; fog.far = 22; }
    else { fog.color.setHex(0xcfe3ea); fog.near = 120; fog.far = 520; }
    this.renderer.render();
    this.fpsSmoothed += (1 / Math.max(1e-3, dt) - this.fpsSmoothed) * 0.05;
  }
}

export { WORLD_W, WORLD_D, WORLD_H };
