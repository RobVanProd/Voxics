// Voxics web runtime: chunked voxel world.
//
// The world is a dense grid split into 32^3 chunks. A chunk is either a
// uniform material (no storage) or a Uint8Array of material ids. A second,
// lazily allocated byte array per chunk carries tags: bit 7 marks rubble that
// settled from debris, bits 0..6 name a registered structure (hole target or
// protected building) so scoring can follow voxels through destruction.

import { isAnchor } from './materials';

export const CS = 32;
export const CS_SHIFT = 5;
export const CS_MASK = 31;
export const CS3 = CS * CS * CS;
export const VS = 0.25; // metres per voxel
export const INV_VS = 4;

export const TAG_RUBBLE = 0x80;
export const TAG_ID_MASK = 0x7f;

export type EditListener = (x: number, y: number, z: number, oldMat: number, newMat: number, oldTag: number) => void;

export class VoxelWorld {
  readonly nx: number;
  readonly ny: number;
  readonly nz: number;
  readonly cx: number;
  readonly cy: number;
  readonly cz: number;
  readonly chunks: (Uint8Array | null)[];
  readonly uniform: Uint8Array;
  readonly tags: (Uint8Array | null)[];
  /** chunks whose mesh is stale */
  readonly dirty = new Set<number>();
  /** world version, bumps on every edit */
  version = 0;
  listeners: EditListener[] = [];

  constructor(nx: number, ny: number, nz: number) {
    this.cx = Math.ceil(nx / CS);
    this.cy = Math.ceil(ny / CS);
    this.cz = Math.ceil(nz / CS);
    this.nx = this.cx * CS;
    this.ny = this.cy * CS;
    this.nz = this.cz * CS;
    const n = this.cx * this.cy * this.cz;
    this.chunks = new Array(n).fill(null);
    this.uniform = new Uint8Array(n);
    this.tags = new Array(n).fill(null);
  }

  chunkIndex(cx: number, cy: number, cz: number): number {
    return cx + this.cx * (cz + this.cz * cy);
  }

  chunkCoords(ci: number): [number, number, number] {
    const cx = ci % this.cx;
    const r = (ci - cx) / this.cx;
    const cz = r % this.cz;
    const cy = (r - cz) / this.cz;
    return [cx, cy, cz];
  }

  inBounds(x: number, y: number, z: number): boolean {
    return x >= 0 && y >= 0 && z >= 0 && x < this.nx && y < this.ny && z < this.nz;
  }

  get(x: number, y: number, z: number): number {
    if (x < 0 || y < 0 || z < 0 || x >= this.nx || y >= this.ny || z >= this.nz) return 0;
    const ci = (x >> CS_SHIFT) + this.cx * ((z >> CS_SHIFT) + this.cz * (y >> CS_SHIFT));
    const c = this.chunks[ci];
    if (c === null) return this.uniform[ci];
    return c[(x & CS_MASK) | ((z & CS_MASK) << 5) | ((y & CS_MASK) << 10)];
  }

  /** solid test with bedrock below the world floor */
  solid(x: number, y: number, z: number): boolean {
    if (y < 0) return true;
    return this.get(x, y, z) !== 0;
  }

  getTag(x: number, y: number, z: number): number {
    if (x < 0 || y < 0 || z < 0 || x >= this.nx || y >= this.ny || z >= this.nz) return 0;
    const ci = (x >> CS_SHIFT) + this.cx * ((z >> CS_SHIFT) + this.cz * (y >> CS_SHIFT));
    const t = this.tags[ci];
    if (t === null) return 0;
    return t[(x & CS_MASK) | ((z & CS_MASK) << 5) | ((y & CS_MASK) << 10)];
  }

  private materialize(ci: number): Uint8Array {
    let c = this.chunks[ci];
    if (c === null) {
      c = new Uint8Array(CS3);
      const u = this.uniform[ci];
      if (u !== 0) c.fill(u);
      this.chunks[ci] = c;
    }
    return c;
  }

  /** raw write used by generators: no listeners, marks dirty */
  setRaw(x: number, y: number, z: number, m: number): void {
    if (x < 0 || y < 0 || z < 0 || x >= this.nx || y >= this.ny || z >= this.nz) return;
    const ci = (x >> CS_SHIFT) + this.cx * ((z >> CS_SHIFT) + this.cz * (y >> CS_SHIFT));
    let c = this.chunks[ci];
    if (c === null) {
      if (this.uniform[ci] === m) return;
      c = this.materialize(ci);
    }
    c[(x & CS_MASK) | ((z & CS_MASK) << 5) | ((y & CS_MASK) << 10)] = m;
  }

  setTagRaw(x: number, y: number, z: number, tag: number): void {
    if (x < 0 || y < 0 || z < 0 || x >= this.nx || y >= this.ny || z >= this.nz) return;
    const ci = (x >> CS_SHIFT) + this.cx * ((z >> CS_SHIFT) + this.cz * (y >> CS_SHIFT));
    let t = this.tags[ci];
    if (t === null) {
      if (tag === 0) return;
      t = this.tags[ci] = new Uint8Array(CS3);
    }
    t[(x & CS_MASK) | ((z & CS_MASK) << 5) | ((y & CS_MASK) << 10)] = tag;
  }

  /** gameplay write: notifies listeners and marks meshes dirty */
  set(x: number, y: number, z: number, m: number, tag = 0): void {
    if (x < 0 || y < 0 || z < 0 || x >= this.nx || y >= this.ny || z >= this.nz) return;
    const ci = (x >> CS_SHIFT) + this.cx * ((z >> CS_SHIFT) + this.cz * (y >> CS_SHIFT));
    const li = (x & CS_MASK) | ((z & CS_MASK) << 5) | ((y & CS_MASK) << 10);
    const c = this.chunks[ci];
    const old = c === null ? this.uniform[ci] : c[li];
    const tg = this.tags[ci];
    const oldTag = tg === null ? 0 : tg[li];
    if (old === m && oldTag === tag) return;
    if (old !== m) this.materialize(ci)[li] = m;
    if (tag !== oldTag) this.setTagRaw(x, y, z, tag);
    this.version++;
    this.markDirtyAround(x, y, z);
    for (const l of this.listeners) l(x, y, z, old, m, oldTag);
  }

  markDirtyAround(x: number, y: number, z: number): void {
    const cx = x >> CS_SHIFT, cy = y >> CS_SHIFT, cz = z >> CS_SHIFT;
    this.dirty.add(this.chunkIndex(cx, cy, cz));
    const lx = x & CS_MASK, ly = y & CS_MASK, lz = z & CS_MASK;
    // neighbours sample this voxel for face culling and AO
    const xs = lx === 0 ? -1 : lx === CS_MASK ? 1 : 0;
    const ys = ly === 0 ? -1 : ly === CS_MASK ? 1 : 0;
    const zs = lz === 0 ? -1 : lz === CS_MASK ? 1 : 0;
    if (xs === 0 && ys === 0 && zs === 0) return;
    for (let dy = Math.min(0, ys); dy <= Math.max(0, ys); dy++)
      for (let dz = Math.min(0, zs); dz <= Math.max(0, zs); dz++)
        for (let dx = Math.min(0, xs); dx <= Math.max(0, xs); dx++) {
          const nx = cx + dx, ny = cy + dy, nz = cz + dz;
          if (nx < 0 || ny < 0 || nz < 0 || nx >= this.cx || ny >= this.cy || nz >= this.cz) continue;
          this.dirty.add(this.chunkIndex(nx, ny, nz));
        }
  }

  markAllDirty(): void {
    for (let i = 0; i < this.chunks.length; i++) {
      if (this.chunks[i] !== null || this.uniform[i] !== 0) this.dirty.add(i);
    }
  }

  /** collapse chunks that became uniform to save memory */
  compact(): void {
    for (let i = 0; i < this.chunks.length; i++) {
      const c = this.chunks[i];
      if (c === null) continue;
      const v = c[0];
      let uni = true;
      for (let j = 1; j < CS3; j++) if (c[j] !== v) { uni = false; break; }
      if (uni) { this.chunks[i] = null; this.uniform[i] = v; }
    }
  }

  fillBox(x0: number, y0: number, z0: number, x1: number, y1: number, z1: number, m: number): void {
    for (let y = y0; y <= y1; y++)
      for (let z = z0; z <= z1; z++)
        for (let x = x0; x <= x1; x++) this.setRaw(x, y, z, m);
  }

  /** highest solid voxel in a column, or -1 */
  topSolid(x: number, z: number, fromY = this.ny - 1): number {
    for (let y = fromY; y >= 0; y--) if (this.get(x, y, z) !== 0) return y;
    return -1;
  }

  isAnchorAt(x: number, y: number, z: number): boolean {
    if (y < 0) return true;
    const m = this.get(x, y, z);
    if (m === 0) return false;
    if (isAnchor[m]) return true;
    return (this.getTag(x, y, z) & TAG_RUBBLE) !== 0;
  }

  /** snapshot of a box for exact hole resets */
  snapshot(x0: number, y0: number, z0: number, x1: number, y1: number, z1: number): BoxSnapshot {
    const sx = x1 - x0 + 1, sy = y1 - y0 + 1, sz = z1 - z0 + 1;
    const mat = new Uint8Array(sx * sy * sz);
    const tag = new Uint8Array(sx * sy * sz);
    let i = 0;
    for (let y = y0; y <= y1; y++)
      for (let z = z0; z <= z1; z++)
        for (let x = x0; x <= x1; x++, i++) {
          mat[i] = this.get(x, y, z);
          tag[i] = this.getTag(x, y, z);
        }
    return { x0, y0, z0, x1, y1, z1, mat, tag };
  }

  restore(s: BoxSnapshot): void {
    let i = 0;
    for (let y = s.y0; y <= s.y1; y++)
      for (let z = s.z0; z <= s.z1; z++)
        for (let x = s.x0; x <= s.x1; x++, i++) {
          const m = s.mat[i], t = s.tag[i];
          if (this.get(x, y, z) !== m || this.getTag(x, y, z) !== t) {
            this.setRaw(x, y, z, m);
            this.setTagRaw(x, y, z, t);
            this.markDirtyAround(x, y, z);
          }
        }
    this.version++;
  }
}

export interface BoxSnapshot {
  x0: number; y0: number; z0: number; x1: number; y1: number; z1: number;
  mat: Uint8Array; tag: Uint8Array;
}

/** 3-D DDA ray cast through the voxel grid (voxel units). */
export interface RayHit {
  x: number; y: number; z: number;
  /** face normal of the entered face */
  nx: number; ny: number; nz: number;
  /** distance in voxel units */
  t: number;
  mat: number;
}

export function raycastVoxels(
  w: VoxelWorld, ox: number, oy: number, oz: number,
  dx: number, dy: number, dz: number, maxT: number,
  pred: (m: number, x: number, y: number, z: number) => boolean = (m) => m !== 0,
): RayHit | null {
  let x = Math.floor(ox), y = Math.floor(oy), z = Math.floor(oz);
  const stepX = dx > 0 ? 1 : -1, stepY = dy > 0 ? 1 : -1, stepZ = dz > 0 ? 1 : -1;
  const tdx = dx !== 0 ? Math.abs(1 / dx) : Infinity;
  const tdy = dy !== 0 ? Math.abs(1 / dy) : Infinity;
  const tdz = dz !== 0 ? Math.abs(1 / dz) : Infinity;
  let tmx = dx !== 0 ? ((dx > 0 ? x + 1 - ox : ox - x) * tdx) : Infinity;
  let tmy = dy !== 0 ? ((dy > 0 ? y + 1 - oy : oy - y) * tdy) : Infinity;
  let tmz = dz !== 0 ? ((dz > 0 ? z + 1 - oz : oz - z) * tdz) : Infinity;
  let nx = 0, ny = 0, nz = 0, t = 0;
  for (let i = 0; i < 4096; i++) {
    const m = y < 0 ? 1 : w.get(x, y, z);
    if (m !== 0 && pred(m, x, y, z)) return { x, y, z, nx, ny, nz, t, mat: m };
    if (tmx < tmy && tmx < tmz) {
      t = tmx; tmx += tdx; x += stepX; nx = -stepX; ny = 0; nz = 0;
    } else if (tmy < tmz) {
      t = tmy; tmy += tdy; y += stepY; nx = 0; ny = -stepY; nz = 0;
    } else {
      t = tmz; tmz += tdz; z += stepZ; nx = 0; ny = 0; nz = -stepZ;
    }
    if (t > maxT) return null;
    if (y >= w.ny && dy > 0) return null;
  }
  return null;
}
