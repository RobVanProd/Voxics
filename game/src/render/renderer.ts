// three.js view of a Voxics world: chunk meshes with a remesh budget, sky,
// sun with camera-following shadows, fog.

import * as THREE from 'three';
import { VoxelWorld, CS, VS } from '../engine/world';
import { meshVolume, paddedChunk } from '../engine/mesher';
import { makeOpaqueVoxelMaterial, makeGlassVoxelMaterial, geometryFromMesh } from './voxelMaterial';

export interface ChunkView {
  opaque: THREE.Mesh | null;
  glass: THREE.Mesh | null;
}

const SKY_VERT = /* glsl */`
varying vec3 vDir;
void main() {
  vDir = normalize(position);
  vec4 p = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
  gl_Position = p.xyww;
}`;

const SKY_FRAG = /* glsl */`
uniform vec3 uZenith;
uniform vec3 uHorizon;
uniform vec3 uGround;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
varying vec3 vDir;
void main() {
  vec3 d = normalize(vDir);
  float h = d.y;
  vec3 c = mix(uHorizon, uZenith, pow(clamp(h, 0.0, 1.0), 0.55));
  c = mix(c, mix(uHorizon, uGround, 0.25), smoothstep(0.0, -0.12, h));
  float s = max(dot(d, uSunDir), 0.0);
  c += uSunColor * (pow(s, 900.0) * 6.0 + pow(s, 24.0) * 0.35 + pow(s, 4.0) * 0.12);
  gl_FragColor = vec4(c, 1.0);
  #include <tonemapping_fragment>
  #include <colorspace_fragment>
}`;

export class WorldRenderer {
  readonly renderer: THREE.WebGLRenderer;
  readonly scene = new THREE.Scene();
  readonly camera: THREE.PerspectiveCamera;
  readonly sun: THREE.DirectionalLight;
  readonly hemi: THREE.HemisphereLight;
  readonly opaqueMat = makeOpaqueVoxelMaterial();
  readonly glassMat = makeGlassVoxelMaterial();
  readonly chunkGroup = new THREE.Group();
  readonly views = new Map<number, ChunkView>();
  readonly sunDir = new THREE.Vector3(-0.45, 0.62, 0.5).normalize();
  private pad = new Uint8Array((CS + 2) ** 3);
  private sky: THREE.Mesh;
  world: VoxelWorld | null = null;
  shadowSize = 70;
  remeshBudgetMs = 6;
  stats = { remeshed: 0, triangles: 0, calls: 0, shadowRenders: 0, frames: 0 };
  private shadowKey = '';
  private remeshedSinceShadow = true;

  constructor(canvas: HTMLCanvasElement) {
    this.renderer = new THREE.WebGLRenderer({ canvas, antialias: true, powerPreference: 'high-performance' });
    this.renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
    this.renderer.shadowMap.enabled = true;
    this.renderer.shadowMap.type = THREE.PCFSoftShadowMap;
    // the world is static between edits: re-render the shadow map only when something changed
    this.renderer.shadowMap.autoUpdate = false;
    this.renderer.shadowMap.needsUpdate = true;
    this.renderer.toneMapping = THREE.ACESFilmicToneMapping;
    this.renderer.toneMappingExposure = 1.05;
    this.renderer.outputColorSpace = THREE.SRGBColorSpace;

    this.camera = new THREE.PerspectiveCamera(70, 1, 0.08, 900);
    this.scene.add(this.chunkGroup);

    const horizon = new THREE.Color(0xcfe3ea);
    this.scene.fog = new THREE.Fog(horizon, 120, 520);
    this.scene.background = null;

    this.hemi = new THREE.HemisphereLight(0xbfd8ff, 0x8a7a5a, 1.05);
    this.scene.add(this.hemi);
    this.sun = new THREE.DirectionalLight(0xfff1d6, 2.6);
    this.sun.castShadow = true;
    this.sun.shadow.mapSize.set(4096, 4096);
    this.sun.shadow.bias = -0.0004;
    this.sun.shadow.normalBias = 0.04;
    const sc = this.sun.shadow.camera;
    sc.left = -this.shadowSize; sc.right = this.shadowSize;
    sc.top = this.shadowSize; sc.bottom = -this.shadowSize;
    sc.near = 1; sc.far = 400;
    this.scene.add(this.sun);
    this.scene.add(this.sun.target);

    const skyMat = new THREE.ShaderMaterial({
      vertexShader: SKY_VERT,
      fragmentShader: SKY_FRAG,
      uniforms: {
        uZenith: { value: new THREE.Color(0x4f8fd0) },
        uHorizon: { value: horizon.clone() },
        uGround: { value: new THREE.Color(0x6d8fa0) },
        uSunDir: { value: this.sunDir },
        uSunColor: { value: new THREE.Color(1.0, 0.86, 0.62) },
      },
      side: THREE.BackSide,
      depthWrite: false,
      fog: false,
    });
    this.sky = new THREE.Mesh(new THREE.SphereGeometry(800, 32, 16), skyMat);
    this.sky.renderOrder = -1000;
    this.sky.frustumCulled = false;
    this.scene.add(this.sky);
  }

  /** render quality levels: pixel-ratio cap and shadow-map resolution */
  static readonly QUALITY = [
    { name: 'High', ratio: 2, shadow: 4096 },
    { name: 'Medium', ratio: 1.25, shadow: 2048 },
    { name: 'Low', ratio: 1, shadow: 2048 },
    { name: 'Lowest', ratio: 0.75, shadow: 1024 },
  ];
  quality = 0;

  setQuality(level: number): void {
    const q = WorldRenderer.QUALITY[Math.max(0, Math.min(WorldRenderer.QUALITY.length - 1, level))];
    this.quality = WorldRenderer.QUALITY.indexOf(q);
    this.renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, q.ratio));
    if (this.sun.shadow.mapSize.x !== q.shadow) {
      this.sun.shadow.mapSize.set(q.shadow, q.shadow);
      this.sun.shadow.map?.dispose();
      (this.sun.shadow as { map: THREE.WebGLRenderTarget | null }).map = null;
      this.renderer.shadowMap.needsUpdate = true;
    }
  }

  /** GPU name as the browser reports it (unmasked where allowed) */
  gpuName(): string {
    const gl = this.renderer.getContext();
    const ext = gl.getExtension('WEBGL_debug_renderer_info');
    try { return String(ext ? gl.getParameter(ext.UNMASKED_RENDERER_WEBGL) : gl.getParameter(gl.RENDERER)); } catch { return 'unknown'; }
  }

  resize(w: number, h: number): void {
    this.renderer.setSize(w, h, false);
    this.camera.aspect = w / h;
    this.camera.updateProjectionMatrix();
  }

  setWorld(w: VoxelWorld): void {
    this.world = w;
    for (const v of this.views.values()) this.disposeView(v);
    this.views.clear();
    w.markAllDirty();
  }

  private disposeView(v: ChunkView): void {
    for (const m of [v.opaque, v.glass]) {
      if (!m) continue;
      this.chunkGroup.remove(m);
      m.geometry.dispose();
    }
  }

  /** Remesh one chunk now. Returns triangles produced. */
  remeshChunk(ci: number): number {
    const w = this.world!;
    const [cx, cy, cz] = w.chunkCoords(ci);
    const old = this.views.get(ci);
    if (old) { this.disposeView(old); this.views.delete(ci); }
    const chunk = w.chunks[ci];
    const uni = w.uniform[ci];
    if (chunk === null && uni === 0) return 0;
    const x0 = cx * CS, y0 = cy * CS, z0 = cz * CS;
    if (chunk === null) {
      // uniform solid chunk: only visible if a neighbour face is open
      let open = false;
      const nb = [[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]];
      for (const [dx, dy, dz] of nb) {
        const nx = cx + dx, ny = cy + dy, nz = cz + dz;
        if (nx < 0 || ny < 0 || nz < 0 || nx >= w.cx || ny >= w.cy || nz >= w.cz) { if (dy !== -1) open = true; continue; }
        const nci = w.chunkIndex(nx, ny, nz);
        if (w.chunks[nci] !== null || w.uniform[nci] === 0) { open = true; break; }
      }
      if (!open) return 0;
    }
    paddedChunk((x, y, z) => w.get(x, y, z), chunk, uni, x0, y0, z0, CS, this.pad);
    const res = meshVolume(this.pad, CS, CS, CS, VS, x0, y0, z0);
    const view: ChunkView = { opaque: null, glass: null };
    let tris = 0;
    const center = new THREE.Vector3((x0 + CS / 2) * VS, (y0 + CS / 2) * VS, (z0 + CS / 2) * VS);
    const radius = CS * VS * 0.8661;
    if (res.opaque) {
      const g = geometryFromMesh(res.opaque);
      g.boundingSphere = new THREE.Sphere(center.clone(), radius);
      const m = new THREE.Mesh(g, this.opaqueMat);
      m.castShadow = true; m.receiveShadow = true;
      m.matrixAutoUpdate = false;
      this.chunkGroup.add(m);
      view.opaque = m;
      tris += res.opaque.indices.length / 3;
    }
    if (res.glass) {
      const g = geometryFromMesh(res.glass);
      g.boundingSphere = new THREE.Sphere(center.clone(), radius);
      const m = new THREE.Mesh(g, this.glassMat);
      m.receiveShadow = true;
      m.matrixAutoUpdate = false;
      m.renderOrder = 10;
      this.chunkGroup.add(m);
      view.glass = m;
      tris += res.glass.indices.length / 3;
    }
    if (view.opaque || view.glass) this.views.set(ci, view);
    return tris;
  }

  /** Remesh dirty chunks nearest the camera first within a time budget. */
  updateChunks(budgetMs = this.remeshBudgetMs, all = false): number {
    const w = this.world;
    if (!w || w.dirty.size === 0) return 0;
    const t0 = performance.now();
    const cam = this.camera.position;
    const list = [...w.dirty];
    if (!all) {
      const key = (ci: number) => {
        const [cx, cy, cz] = w.chunkCoords(ci);
        const dx = (cx + 0.5) * CS * VS - cam.x, dy = (cy + 0.5) * CS * VS - cam.y, dz = (cz + 0.5) * CS * VS - cam.z;
        return dx * dx + dy * dy + dz * dz;
      };
      const keys = new Map<number, number>();
      for (const ci of list) keys.set(ci, key(ci));
      list.sort((a, b) => keys.get(a)! - keys.get(b)!);
    }
    let n = 0;
    for (const ci of list) {
      w.dirty.delete(ci);
      this.remeshChunk(ci);
      n++;
      if (!all && performance.now() - t0 > budgetMs) break;
    }
    this.stats.remeshed += n;
    if (n) this.remeshedSinceShadow = true;
    return n;
  }

  /** Move the shadow frustum with the focus point (quantised to 4 m, then snapped to texels).
   *  The shadow map is re-rendered only when the frustum moved, chunks were remeshed, or
   *  something dynamic (debris, a driven vehicle) is moving. */
  updateSun(focusIn: THREE.Vector3, dynamic = false): void {
    const q = 4;
    const focus = new THREE.Vector3(Math.round(focusIn.x / q) * q, Math.round(focusIn.y / q) * q, Math.round(focusIn.z / q) * q);
    const key = `${focus.x},${focus.y},${focus.z}`;
    if (dynamic || key !== this.shadowKey || this.remeshedSinceShadow) {
      this.renderer.shadowMap.needsUpdate = true;
      this.shadowKey = key; this.remeshedSinceShadow = false;
      this.stats.shadowRenders++;
    }
    const d = this.sunDir;
    const texel = (this.shadowSize * 2) / this.sun.shadow.mapSize.x;
    // snap in light space to avoid shimmering
    const lightRot = new THREE.Matrix4().lookAt(new THREE.Vector3(0, 0, 0), d.clone().negate(), new THREE.Vector3(0, 1, 0));
    const inv = lightRot.clone().invert();
    const f = focus.clone().applyMatrix4(inv);
    f.x = Math.round(f.x / texel) * texel;
    f.y = Math.round(f.y / texel) * texel;
    f.applyMatrix4(lightRot);
    this.sun.target.position.copy(f);
    this.sun.position.copy(f).addScaledVector(d, 180);
    this.sun.target.updateMatrixWorld();
  }

  render(): void {
    this.sky.position.copy(this.camera.position);
    this.renderer.render(this.scene, this.camera);
    this.stats.triangles = this.renderer.info.render.triangles;
    this.stats.calls = this.renderer.info.render.calls;
    this.stats.frames++;
  }
}
