// Voxel construction primitives and rotated local frames for buildings.

import { VoxelWorld, VS, INV_VS } from '../../engine/world';
import { isAnchor } from '../../engine/materials';

export const m2v = (m: number) => Math.round(m * INV_VS);
export const v2m = (v: number) => v * VS;

export class Builder {
  tag = 0;
  /** voxel bounding box of everything written with each tag */
  readonly tagBox = new Map<number, [number, number, number, number, number, number]>();
  /** chimney caps for ambient smoke: (x, y, z, x2, z2) voxel corners of each cap */
  readonly chimneys: number[] = [];
  constructor(public w: VoxelWorld) {}

  set(x: number, y: number, z: number, m: number): void {
    this.w.setRaw(x, y, z, m);
    this.w.setTagRaw(x, y, z, m === 0 ? 0 : this.tag);
    if (this.tag !== 0 && m !== 0) {
      const b = this.tagBox.get(this.tag);
      if (!b) this.tagBox.set(this.tag, [x, y, z, x, y, z]);
      else {
        if (x < b[0]) b[0] = x; if (y < b[1]) b[1] = y; if (z < b[2]) b[2] = z;
        if (x > b[3]) b[3] = x; if (y > b[4]) b[4] = y; if (z > b[5]) b[5] = z;
      }
    }
  }

  get(x: number, y: number, z: number): number { return this.w.get(x, y, z); }

  box(x0: number, y0: number, z0: number, x1: number, y1: number, z1: number, m: number): void {
    if (x0 > x1) [x0, x1] = [x1, x0];
    if (y0 > y1) [y0, y1] = [y1, y0];
    if (z0 > z1) [z0, z1] = [z1, z0];
    for (let y = y0; y <= y1; y++) for (let z = z0; z <= z1; z++) for (let x = x0; x <= x1; x++) this.set(x, y, z, m);
  }

  /** fill a column down from y until an anchor voxel or the world floor */
  footing(x: number, y: number, z: number, m: number, maxDepth = 80): void {
    for (let k = 0; k < maxDepth; k++) {
      const yy = y - k;
      if (yy < 0) break;
      const cur = this.w.get(x, yy, z);
      if (cur !== 0 && isAnchor[cur]) break;
      this.set(x, yy, z, m);
    }
  }

  /** vertical cylinder (filled or shell) centred on voxel-corner coords */
  cylinder(cx: number, cz: number, y0: number, y1: number, r: number, m: number, shell = 0): void {
    const ri = Math.ceil(r);
    for (let z = Math.floor(cz - ri); z <= Math.ceil(cz + ri); z++)
      for (let x = Math.floor(cx - ri); x <= Math.ceil(cx + ri); x++) {
        const d = Math.hypot(x + 0.5 - cx, z + 0.5 - cz);
        if (d > r) continue;
        if (shell > 0 && d < r - shell) continue;
        for (let y = y0; y <= y1; y++) this.set(x, y, z, m);
      }
  }

  sphere(cx: number, cy: number, cz: number, r: number, m: number, shell = 0, onlyUpper = false): void {
    const ri = Math.ceil(r);
    for (let y = Math.floor(cy - ri); y <= Math.ceil(cy + ri); y++) {
      if (onlyUpper && y + 0.5 < cy) continue;
      for (let z = Math.floor(cz - ri); z <= Math.ceil(cz + ri); z++)
        for (let x = Math.floor(cx - ri); x <= Math.ceil(cx + ri); x++) {
          const d = Math.hypot(x + 0.5 - cx, y + 0.5 - cy, z + 0.5 - cz);
          if (d > r || (shell > 0 && d < r - shell)) continue;
          this.set(x, y, z, m);
        }
    }
  }

  /** thick 3-D line (beams, cables, braces) between voxel-centre points */
  line(x0: number, y0: number, z0: number, x1: number, y1: number, z1: number, m: number, thick = 1): void {
    const n = Math.ceil(Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0), Math.abs(z1 - z0)) * 2) + 1;
    const h = thick / 2;
    let px = NaN, py = NaN, pz = NaN;
    for (let i = 0; i <= n; i++) {
      const t = i / n;
      const x = x0 + (x1 - x0) * t, y = y0 + (y1 - y0) * t, z = z0 + (z1 - z0) * t;
      if (thick <= 1) {
        // keep thin lines face-connected so the structure solver sees one member
        const vx = Math.floor(x), vy = Math.floor(y), vz = Math.floor(z);
        if (px === px) {
          let cx = px, cy = py, cz = pz;
          if (cx !== vx) { cx = vx; if (cy !== vy || cz !== vz) this.set(cx, cy, cz, m); }
          if (cy !== vy) { cy = vy; if (cz !== vz) this.set(cx, cy, cz, m); }
        }
        this.set(vx, vy, vz, m);
        px = vx; py = vy; pz = vz;
      } else this.box(Math.floor(x - h + 0.5), Math.floor(y - h + 0.5), Math.floor(z - h + 0.5), Math.floor(x + h - 0.5), Math.floor(y + h - 0.5), Math.floor(z + h - 0.5), m);
    }
  }

  frame(ox: number, oy: number, oz: number, rot: number): Frame {
    return new Frame(this, ox, oy, oz, ((rot % 4) + 4) % 4);
  }
}

/**
 * Local building frame. Local u runs along the front, v runs from the front
 * (v = 0) to the back; rot turns the frame in 90 degree steps about y.
 */
export class Frame {
  constructor(public b: Builder, public ox: number, public oy: number, public oz: number, public rot: number) {}

  map(u: number, v: number): [number, number] {
    switch (this.rot) {
      case 0: return [this.ox + u, this.oz + v];
      case 1: return [this.ox - v, this.oz + u];
      case 2: return [this.ox - u, this.oz - v];
      default: return [this.ox + v, this.oz - u];
    }
  }

  set(u: number, y: number, v: number, m: number): void {
    const [x, z] = this.map(u, v);
    this.b.set(x, this.oy + y, z, m);
  }

  get(u: number, y: number, v: number): number {
    const [x, z] = this.map(u, v);
    return this.b.get(x, this.oy + y, z);
  }

  box(u0: number, y0: number, v0: number, u1: number, y1: number, v1: number, m: number): void {
    const [xa, za] = this.map(u0, v0), [xb, zb] = this.map(u1, v1);
    this.b.box(xa, this.oy + y0, za, xb, this.oy + y1, zb, m);
  }

  footing(u: number, y: number, v: number, m: number): void {
    const [x, z] = this.map(u, v);
    this.b.footing(x, this.oy + y, z, m);
  }

  /** world voxel coordinates of a local point */
  world(u: number, y: number, v: number): [number, number, number] {
    const [x, z] = this.map(u, v);
    return [x, this.oy + y, z];
  }

  /** local direction to world direction (unit xz) */
  dir(du: number, dv: number): [number, number] {
    const [x0, z0] = this.map(0, 0), [x1, z1] = this.map(du, dv);
    return [x1 - x0, z1 - z0];
  }

  /** world-space bounding box of a local box */
  bounds(u0: number, y0: number, v0: number, u1: number, y1: number, v1: number): [number, number, number, number, number, number] {
    const [xa, za] = this.map(u0, v0), [xb, zb] = this.map(u1, v1);
    return [Math.min(xa, xb), this.oy + Math.min(y0, y1), Math.min(za, zb), Math.max(xa, xb), this.oy + Math.max(y0, y1), Math.max(za, zb)];
  }
}
