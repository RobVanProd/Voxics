// "Read the load": an X-ray of where a target's weight goes.
//
// This is a visual heuristic, not the structural solver. Load flows top-down:
// each voxel carries its own mass plus the load of the voxel above it. In a
// layer, voxels with nothing under them hand their load to the nearest voxel
// in the same layer that does have support (multi-source BFS), which is how
// slabs, tank floors and beams deliver weight into legs and walls. The result
// is shown relative to each voxel's compressive capacity, normalised within
// the structure, so the members doing the work glow.

import * as THREE from 'three';
import { VoxelWorld, VS } from '../engine/world';
import { massOf, compressOf } from '../engine/materials';

export interface LoadField { xs: Int32Array; ys: Int32Array; zs: Int32Array; util: Float32Array; n: number }

export function computeLoad(w: VoxelWorld, coords: Int32Array, tag: number): LoadField {
  const live: number[] = [];
  for (let i = 0; i < coords.length; i += 3) {
    const x = coords[i], y = coords[i + 1], z = coords[i + 2];
    if (w.get(x, y, z) !== 0 && w.getTag(x, y, z) === tag) live.push(x, y, z);
  }
  const n = live.length / 3;
  const xs = new Int32Array(n), ys = new Int32Array(n), zs = new Int32Array(n);
  const idx = new Map<number, number>();
  const K = (x: number, y: number, z: number) => x + w.nx * (z + w.nz * y);
  let yMin = Infinity, yMax = -Infinity;
  for (let i = 0; i < n; i++) {
    xs[i] = live[i * 3]; ys[i] = live[i * 3 + 1]; zs[i] = live[i * 3 + 2];
    idx.set(K(xs[i], ys[i], zs[i]), i);
    if (ys[i] < yMin) yMin = ys[i];
    if (ys[i] > yMax) yMax = ys[i];
  }
  const load = new Float32Array(n);
  const mat = new Uint8Array(n);
  for (let i = 0; i < n; i++) { mat[i] = w.get(xs[i], ys[i], zs[i]); load[i] += massOf[mat[i]]; }
  // bucket by layer
  const layers: number[][] = [];
  for (let i = 0; i < n; i++) (layers[ys[i] - yMin] ??= []).push(i);
  const owner = new Int32Array(n).fill(-1);
  for (let ly = yMax - yMin; ly >= 0; ly--) {
    const layer = layers[ly];
    if (!layer) continue;
    const y = ly + yMin;
    const queue: number[] = [];
    for (const i of layer) {
      const below = y > 0 ? w.get(xs[i], y - 1, zs[i]) : 1;
      if (below !== 0) { owner[i] = i; queue.push(i); }
    }
    // nearest supported voxel in the layer
    for (let q = 0; q < queue.length; q++) {
      const i = queue[q];
      for (const [dx, dz] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
        const j = idx.get(K(xs[i] + dx, y, zs[i] + dz));
        if (j === undefined || owner[j] >= 0) continue;
        owner[j] = owner[i];
        queue.push(j);
      }
    }
    for (const i of layer) if (owner[i] >= 0 && owner[i] !== i) load[owner[i]] += load[i];
    // supported voxels pass their load to the target voxel below, if any
    for (const i of layer) {
      if (owner[i] !== i) continue;
      const j = idx.get(K(xs[i], y - 1, zs[i]));
      if (j !== undefined) load[j] += load[i];
    }
  }
  const util = new Float32Array(n);
  let mx = 0;
  for (let i = 0; i < n; i++) { util[i] = load[i] / Math.max(1, compressOf[mat[i]]); if (util[i] > mx) mx = util[i]; }
  const lm = Math.log1p(mx * 1e3);
  for (let i = 0; i < n; i++) util[i] = lm > 0 ? Math.log1p(util[i] * 1e3) / lm : 0;
  return { xs, ys, zs, util, n };
}

const C0 = new THREE.Color(0x3a8cff), C1 = new THREE.Color(0xffe066), C2 = new THREE.Color(0xff3b2f);

export class LoadScan {
  readonly group = new THREE.Group();
  private mesh: THREE.InstancedMesh | null = null;
  visible = false;
  /** fraction of the structure shown: only the most loaded members */
  threshold = 0.55;

  show(field: LoadField): void {
    this.clear();
    let count = 0;
    for (let i = 0; i < field.n; i++) if (field.util[i] >= this.threshold) count++;
    if (count === 0) return;
    const geo = new THREE.BoxGeometry(VS * 1.04, VS * 1.04, VS * 1.04);
    const mat = new THREE.MeshBasicMaterial({ transparent: true, opacity: 0.62, depthTest: false, depthWrite: false, fog: false });
    const mesh = new THREE.InstancedMesh(geo, mat, count);
    mesh.renderOrder = 50;
    const m4 = new THREE.Matrix4();
    const c = new THREE.Color();
    let k = 0;
    for (let i = 0; i < field.n; i++) {
      const u = field.util[i];
      if (u < this.threshold) continue;
      const f = (u - this.threshold) / (1 - this.threshold);
      if (f < 0.5) c.copy(C0).lerp(C1, f * 2); else c.copy(C1).lerp(C2, (f - 0.5) * 2);
      m4.makeTranslation((field.xs[i] + 0.5) * VS, (field.ys[i] + 0.5) * VS, (field.zs[i] + 0.5) * VS);
      mesh.setMatrixAt(k, m4);
      mesh.setColorAt(k, c);
      k++;
    }
    mesh.instanceMatrix.needsUpdate = true;
    if (mesh.instanceColor) mesh.instanceColor.needsUpdate = true;
    mesh.frustumCulled = false;
    this.mesh = mesh;
    this.group.add(mesh);
    this.visible = true;
  }

  clear(): void {
    if (this.mesh) {
      this.group.remove(this.mesh);
      this.mesh.geometry.dispose();
      (this.mesh.material as THREE.Material).dispose();
      this.mesh = null;
    }
    this.visible = false;
  }
}
