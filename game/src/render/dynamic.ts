// Rendering of rigid bodies, voxel chips and dust.

import * as THREE from 'three';
import { Body } from '../engine/rigid';
import { Chips, Dust } from '../engine/particles';
import { meshVolume } from '../engine/mesher';
import { VS } from '../engine/world';
import { geometryFromMesh } from './voxelMaterial';

export function padGrid(grid: Uint8Array, sx: number, sy: number, sz: number): Uint8Array {
  const px = sx + 2, pz = sz + 2, py = sy + 2;
  const out = new Uint8Array(px * py * pz);
  for (let j = 0; j < sy; j++) for (let k = 0; k < sz; k++) {
    const src = sx * (k + sz * j);
    const dst = 1 + px * ((k + 1) + pz * (j + 1));
    out.set(grid.subarray(src, src + sx), dst);
  }
  return out;
}

/** Build a group of meshes for a voxel grid with geometry in grid-corner space. */
export function buildVoxelObject(grid: Uint8Array, sx: number, sy: number, sz: number, opaque: THREE.Material, glass: THREE.Material): THREE.Group {
  const res = meshVolume(padGrid(grid, sx, sy, sz), sx, sy, sz, VS);
  const g = new THREE.Group();
  if (res.opaque) {
    const m = new THREE.Mesh(geometryFromMesh(res.opaque), opaque);
    m.castShadow = true; m.receiveShadow = true;
    m.geometry.computeBoundingSphere();
    g.add(m);
  }
  if (res.glass) {
    const m = new THREE.Mesh(geometryFromMesh(res.glass), glass);
    m.renderOrder = 10;
    m.geometry.computeBoundingSphere();
    g.add(m);
  }
  return g;
}

export class BodyRenderer {
  readonly group = new THREE.Group();
  private objs = new Map<Body, { obj: THREE.Group; version: number }>();
  private m4 = new THREE.Matrix4();
  private off = new THREE.Matrix4();
  private q = new THREE.Quaternion();
  private p = new THREE.Vector3();
  private one = new THREE.Vector3(1, 1, 1);
  private dq = new THREE.Quaternion();

  constructor(private opaque: THREE.Material, private glass: THREE.Material) {}

  /**
   * back (0..1, in steps) draws each moving body that fraction of a step
   * behind its current pose, interpolating from prev (the pose at the start
   * of step stepNo). It is 0 except in slow motion, where the physics steps
   * less often than frames are drawn. Display only.
   */
  sync(bodies: Body[], back = 0, prev?: WeakMap<Body, Float64Array>, stepNo = 0): void {
    const live = new Set(bodies);
    for (const [b, o] of this.objs) {
      if (!live.has(b)) { this.dispose(o.obj); this.objs.delete(b); }
    }
    for (const b of bodies) {
      if (b.user.hidden) continue;
      let o = this.objs.get(b);
      if (!o || o.version !== b.version) {
        if (o) this.dispose(o.obj);
        const obj = (b.user.customObject as THREE.Group | undefined) ?? buildVoxelObject(b.grid, b.sx, b.sy, b.sz, this.opaque, this.glass);
        obj.matrixAutoUpdate = false;
        for (const c of obj.children) c.matrixAutoUpdate = false;
        this.group.add(obj);
        o = { obj, version: b.version };
        this.objs.set(b, o);
      }
      this.q.set(b.qx, b.qy, b.qz, b.qw);
      this.p.set(b.px, b.py, b.pz);
      const pr = back > 0 && !b.sleeping ? prev?.get(b) : undefined;
      if (pr && pr[7] === stepNo) {
        const a = 1 - back;
        this.p.set(pr[0] + (b.px - pr[0]) * a, pr[1] + (b.py - pr[1]) * a, pr[2] + (b.pz - pr[2]) * a);
        this.dq.set(pr[3], pr[4], pr[5], pr[6]).slerp(this.q, a);
        this.q.copy(this.dq);
      }
      this.m4.compose(this.p, this.q, this.one);
      this.off.makeTranslation(-b.cx * VS, -b.cy * VS, -b.cz * VS);
      o.obj.matrix.multiplyMatrices(this.m4, this.off);
      o.obj.matrixWorldNeedsUpdate = true;
    }
  }

  private dispose(obj: THREE.Group): void {
    this.group.remove(obj);
    obj.traverse((c) => { if ((c as THREE.Mesh).geometry && !(c.userData.shared)) (c as THREE.Mesh).geometry.dispose(); });
  }
}

const DUST_VERT = /* glsl */`
attribute float size;
attribute vec4 tint;
varying vec4 vTint;
uniform float uScale;
void main() {
  vTint = tint;
  vec4 mv = modelViewMatrix * vec4(position, 1.0);
  gl_PointSize = size * uScale / max(0.1, -mv.z);
  gl_Position = projectionMatrix * mv;
}`;

const DUST_FRAG = /* glsl */`
varying vec4 vTint;
void main() {
  vec2 c = gl_PointCoord - 0.5;
  float d = dot(c, c) * 4.0;
  if (d > 1.0) discard;
  float a = (1.0 - d) * vTint.a;
  gl_FragColor = vec4(vTint.rgb, a);
  #include <colorspace_fragment>
}`;

export class ParticleRenderer {
  readonly chipsMesh: THREE.InstancedMesh;
  readonly dustPoints: THREE.Points;
  private dustGeo: THREE.BufferGeometry;
  private dummy = new THREE.Object3D();
  private color = new THREE.Color();
  private dustMat: THREE.ShaderMaterial;

  constructor(private chips: Chips, private dust: Dust) {
    const box = new THREE.BoxGeometry(1, 1, 1);
    const mat = new THREE.MeshLambertMaterial({ color: 0xffffff });
    this.chipsMesh = new THREE.InstancedMesh(box, mat, chips.cap);
    this.chipsMesh.instanceColor = new THREE.InstancedBufferAttribute(new Float32Array(chips.cap * 3), 3);
    this.chipsMesh.castShadow = true;
    this.chipsMesh.frustumCulled = false;
    this.chipsMesh.count = 0;
    this.dustGeo = new THREE.BufferGeometry();
    this.dustGeo.setAttribute('position', new THREE.BufferAttribute(dust.pos, 3));
    this.dustGeo.setAttribute('size', new THREE.BufferAttribute(new Float32Array(dust.cap), 1));
    this.dustGeo.setAttribute('tint', new THREE.BufferAttribute(new Float32Array(dust.cap * 4), 4));
    this.dustMat = new THREE.ShaderMaterial({
      vertexShader: DUST_VERT, fragmentShader: DUST_FRAG, transparent: true, depthWrite: false,
      uniforms: { uScale: { value: 600 } },
    });
    this.dustPoints = new THREE.Points(this.dustGeo, this.dustMat);
    this.dustPoints.frustumCulled = false;
    this.dustPoints.renderOrder = 20;
  }

  setViewportHeight(h: number, fovDeg: number): void {
    this.dustMat.uniforms.uScale.value = h / (2 * Math.tan((fovDeg * Math.PI) / 360));
  }

  /** lag: see BodyRenderer.sync (chips only; dust is too slow to show it) */
  update(lag = 0): void {
    const c = this.chips;
    const d = this.dummy;
    for (let i = 0; i < c.n; i++) {
      const l = c.resting[i] ? 0 : lag;
      d.position.set(c.pos[i * 3] - c.vel[i * 3] * l, c.pos[i * 3 + 1] - c.vel[i * 3 + 1] * l, c.pos[i * 3 + 2] - c.vel[i * 3 + 2] * l);
      d.rotation.set(c.rot[i * 3] - c.spin[i * 3] * l, c.rot[i * 3 + 1] - c.spin[i * 3 + 1] * l, c.rot[i * 3 + 2] - c.spin[i * 3 + 2] * l);
      const s = c.size[i] * Math.min(1, c.life[i] * 2);
      d.scale.set(s, s, s);
      d.updateMatrix();
      this.chipsMesh.setMatrixAt(i, d.matrix);
      this.color.setRGB(c.col[i * 3] / 255, c.col[i * 3 + 1] / 255, c.col[i * 3 + 2] / 255, THREE.SRGBColorSpace);
      this.chipsMesh.setColorAt(i, this.color);
    }
    this.chipsMesh.count = c.n;
    this.chipsMesh.instanceMatrix.needsUpdate = true;
    if (this.chipsMesh.instanceColor) this.chipsMesh.instanceColor.needsUpdate = true;

    const du = this.dust;
    const size = this.dustGeo.getAttribute('size') as THREE.BufferAttribute;
    const tint = this.dustGeo.getAttribute('tint') as THREE.BufferAttribute;
    const sa = size.array as Float32Array, ta = tint.array as Float32Array;
    for (let i = 0; i < du.n; i++) {
      sa[i] = du.size[i];
      const f = du.life[i] / du.maxLife[i];
      const fade = Math.min(1, f * 2.5) * Math.min(1, (1 - f) * 8 + 0.2);
      ta[i * 4] = du.col[i * 4]; ta[i * 4 + 1] = du.col[i * 4 + 1]; ta[i * 4 + 2] = du.col[i * 4 + 2];
      ta[i * 4 + 3] = du.col[i * 4 + 3] * fade;
    }
    (this.dustGeo.getAttribute('position') as THREE.BufferAttribute).needsUpdate = true;
    size.needsUpdate = true; tint.needsUpdate = true;
    this.dustGeo.setDrawRange(0, du.n);
  }
}
