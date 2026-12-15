// Voxics web runtime: greedy mesher with per-vertex ambient occlusion.
//
// Input is a padded volume (one voxel of neighbour context on every side).
// Faces merge greedily when material, AO corners and emissive flag agree.
// Per-voxel colour variation is not baked: the shader hashes the voxel cell
// from the world position, so merged quads still read as individual voxels.

import { isTransparent, paletteRGBJ, MATERIALS } from './materials';

export interface MeshData {
  positions: Float32Array;
  normals: Int8Array;
  colors: Uint8Array; // r,g,b (sRGB), jitter
  aux: Uint8Array; // ao (0..255), emissive (0/255)
  indices: Uint32Array | Uint16Array;
  vertexCount: number;
}

export interface MeshPair {
  opaque: MeshData | null;
  glass: MeshData | null;
}

const emissiveOf = new Uint8Array(256);
for (const m of MATERIALS) emissiveOf[m.id] = m.emissive ? 255 : 0;

class Builder {
  pos: Float32Array;
  nrm: Int8Array;
  col: Uint8Array;
  aux: Uint8Array;
  idx: Uint32Array;
  nv = 0;
  ni = 0;
  constructor(quads: number) {
    this.pos = new Float32Array(quads * 12);
    this.nrm = new Int8Array(quads * 12);
    this.col = new Uint8Array(quads * 16);
    this.aux = new Uint8Array(quads * 8);
    this.idx = new Uint32Array(quads * 6);
  }
  reset(): void { this.nv = 0; this.ni = 0; }
  ensure(extraQuads: number): void {
    if ((this.nv + extraQuads * 4) * 3 <= this.pos.length) return;
    const q = Math.max(this.pos.length / 6, (this.nv / 4 + extraQuads) * 2);
    const grow = <T extends Float32Array | Int8Array | Uint8Array | Uint32Array>(a: T, n: number): T => {
      const b = new (a.constructor as { new(n: number): T })(n);
      b.set(a);
      return b;
    };
    this.pos = grow(this.pos, q * 12);
    this.nrm = grow(this.nrm, q * 12);
    this.col = grow(this.col, q * 16);
    this.aux = grow(this.aux, q * 8);
    this.idx = grow(this.idx, q * 6);
  }
  finish(): MeshData | null {
    if (this.nv === 0) return null;
    const nv = this.nv, ni = this.ni;
    const indices = nv <= 65535 ? Uint16Array.from(this.idx.subarray(0, ni)) : this.idx.slice(0, ni);
    return {
      positions: this.pos.slice(0, nv * 3),
      normals: this.nrm.slice(0, nv * 3),
      colors: this.col.slice(0, nv * 4),
      aux: this.aux.slice(0, nv * 2),
      indices,
      vertexCount: nv,
    };
  }
}

const opaqueB = new Builder(16384);
const glassB = new Builder(2048);
let mask = new Int32Array(64 * 64);

const AO_LEVEL = [255, 186, 140, 100];

/**
 * Mesh a padded volume of size (sx+2, sy+2, sz+2), layout x fastest, then z,
 * then y. Coordinates in the output are voxel units times `scale`, offset by
 * `origin` (in voxel units, applied before scaling).
 */
export function meshVolume(
  vol: Uint8Array, sx: number, sy: number, sz: number, scale: number,
  ox = 0, oy = 0, oz = 0, aoEnabled = true,
): MeshPair {
  const px = sx + 2, pz = sz + 2;
  const strideX = 1, strideZ = px, strideY = px * pz;
  const at = (x: number, y: number, z: number) => vol[(x + 1) + (z + 1) * strideZ + (y + 1) * strideY];
  opaqueB.reset();
  glassB.reset();
  const size = [sx, sy, sz];
  const strides = [strideX, strideY, strideZ];
  const maxMask = Math.max(sx * sy, sy * sz, sx * sz);
  if (mask.length < maxMask) mask = new Int32Array(maxMask);

  // axis order: 0=x, 1=y, 2=z
  for (let d = 0; d < 3; d++) {
    const u = (d + 1) % 3, v = (d + 2) % 3;
    const su = size[u], sv = size[v], sd = size[d];
    const sdStride = strides[d], suStride = strides[u], svStride = strides[v];
    for (let s = -1; s <= 1; s += 2) {
      for (let i = 0; i < sd; i++) {
        // build mask
        let n = 0;
        let any = false;
        for (let k = 0; k < sv; k++) {
          for (let j = 0; j < su; j++, n++) {
            const c = [0, 0, 0];
            c[d] = i; c[u] = j; c[v] = k;
            const base = (c[0] + 1) + (c[2] + 1) * strideZ + (c[1] + 1) * strideY;
            const m = vol[base];
            if (m === 0) { mask[n] = 0; continue; }
            const nbIdx = base + s * sdStride;
            const nb = vol[nbIdx];
            let visible: boolean;
            if (isTransparent[m]) visible = nb === 0;
            else visible = nb === 0 || isTransparent[nb] === 1;
            if (!visible) { mask[n] = 0; continue; }
            // AO from the layer the face looks into
            let a0 = 0, a1 = 0, a2 = 0, a3 = 0;
            if (aoEnabled && !isTransparent[m]) {
              const o = (dd: number) => { const t = vol[nbIdx + dd]; return t !== 0 && !isTransparent[t] ? 1 : 0; };
              const um = o(-suStride), up = o(suStride), vm = o(-svStride), vp = o(svStride);
              const mm = o(-suStride - svStride), pm = o(suStride - svStride);
              const mp = o(-suStride + svStride), pp = o(suStride + svStride);
              const ao = (s1: number, s2: number, cn: number) => (s1 && s2 ? 3 : s1 + s2 + cn);
              a0 = ao(um, vm, mm); // (-u,-v)
              a1 = ao(up, vm, pm); // (+u,-v)
              a2 = ao(up, vp, pp); // (+u,+v)
              a3 = ao(um, vp, mp); // (-u,+v)
            }
            mask[n] = m | (a0 << 8) | (a1 << 10) | (a2 << 12) | (a3 << 14) | 0x10000;
            any = true;
          }
        }
        if (!any) continue;
        // greedy merge
        n = 0;
        for (let k = 0; k < sv; k++) {
          for (let j = 0; j < su;) {
            const key = mask[n];
            if (key === 0) { j++; n++; continue; }
            let w = 1;
            while (j + w < su && mask[n + w] === key) w++;
            let h = 1;
            outer: while (k + h < sv) {
              const row = n + h * su;
              for (let q = 0; q < w; q++) if (mask[row + q] !== key) break outer;
              h++;
            }
            emitQuad(key, d, u, v, s, i, j, k, w, h, scale, ox, oy, oz);
            for (let hh = 0; hh < h; hh++) {
              const row = n + hh * su;
              for (let q = 0; q < w; q++) mask[row + q] = 0;
            }
            j += w; n += w;
          }
        }
      }
    }
  }
  return { opaque: opaqueB.finish(), glass: glassB.finish() };
}

function emitQuad(
  key: number, d: number, u: number, v: number, s: number,
  i: number, j: number, k: number, w: number, h: number,
  scale: number, ox: number, oy: number, oz: number,
): void {
  const m = key & 0xff;
  const b = isTransparent[m] ? glassB : opaqueB;
  b.ensure(1);
  const a = [(key >> 8) & 3, (key >> 10) & 3, (key >> 12) & 3, (key >> 14) & 3];
  const plane = s > 0 ? i + 1 : i;
  // corners in (u,v): (j,k) (j+w,k) (j+w,k+h) (j,k+h)
  const cu = [j, j + w, j + w, j];
  const cv = [k, k, k + h, k + h];
  const vi = b.nv;
  const off = [ox, oy, oz];
  for (let q = 0; q < 4; q++) {
    const p = [0, 0, 0];
    p[d] = plane; p[u] = cu[q]; p[v] = cv[q];
    const o3 = (vi + q) * 3;
    b.pos[o3] = (p[0] + off[0]) * scale;
    b.pos[o3 + 1] = (p[1] + off[1]) * scale;
    b.pos[o3 + 2] = (p[2] + off[2]) * scale;
    const nn = [0, 0, 0]; nn[d] = s * 127;
    b.nrm[o3] = nn[0]; b.nrm[o3 + 1] = nn[1]; b.nrm[o3 + 2] = nn[2];
    const o4 = (vi + q) * 4;
    b.col[o4] = paletteRGBJ[m * 4];
    b.col[o4 + 1] = paletteRGBJ[m * 4 + 1];
    b.col[o4 + 2] = paletteRGBJ[m * 4 + 2];
    b.col[o4 + 3] = paletteRGBJ[m * 4 + 3];
    const o2 = (vi + q) * 2;
    b.aux[o2] = AO_LEVEL[a[q]];
    b.aux[o2 + 1] = emissiveOf[m];
  }
  b.nv += 4;
  // winding: (u,v,d) right-handed for d=x: u=y,v=z -> y cross z = x. Same cyclic order for all d.
  const flip = a[0] + a[2] > a[1] + a[3];
  const ii = b.ni;
  if (s > 0) {
    if (!flip) { b.idx.set([vi, vi + 1, vi + 2, vi, vi + 2, vi + 3], ii); }
    else { b.idx.set([vi + 1, vi + 2, vi + 3, vi + 1, vi + 3, vi], ii); }
  } else {
    if (!flip) { b.idx.set([vi, vi + 2, vi + 1, vi, vi + 3, vi + 2], ii); }
    else { b.idx.set([vi + 1, vi + 3, vi + 2, vi + 1, vi, vi + 3], ii); }
  }
  b.ni += 6;
}

/** Copy a world chunk plus a one-voxel border into a padded volume. */
export function paddedChunk(
  get: (x: number, y: number, z: number) => number,
  chunk: Uint8Array | null, uniform: number,
  x0: number, y0: number, z0: number, cs: number, out: Uint8Array,
): void {
  const p = cs + 2;
  const sy = p * p, sz = p;
  // border via get, interior via direct copy
  for (let y = -1; y <= cs; y++) {
    for (let z = -1; z <= cs; z++) {
      const rowBase = (z + 1) * sz + (y + 1) * sy;
      const interiorRow = y >= 0 && y < cs && z >= 0 && z < cs;
      if (interiorRow) {
        out[rowBase] = get(x0 - 1, y0 + y, z0 + z);
        out[rowBase + cs + 1] = get(x0 + cs, y0 + y, z0 + z);
        if (chunk === null) out.fill(uniform, rowBase + 1, rowBase + 1 + cs);
        else {
          const src = (z << 5) | (y << 10);
          out.set(chunk.subarray(src, src + cs), rowBase + 1);
        }
      } else {
        for (let x = -1; x <= cs; x++) out[rowBase + x + 1] = get(x0 + x, y0 + y, z0 + z);
      }
    }
  }
}
