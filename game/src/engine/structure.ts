// Voxics web runtime: structural failure analysis.
//
// Three tests run on the non-terrain voxels connected to an edit:
//  1. Connectivity: a component touching no anchor (terrain) falls whole.
//  2. Span: support reach propagates from load paths. A vertical load path
//     restores a voxel's full material span; every horizontal step costs one
//     voxel of reach and hanging from above costs two. Voxels left with no
//     reach are cantilevers past their span and fall.
//  3. Lever-aware layer sweep (the Voxics Gate 2 idea at game scale): for
//     every horizontal section, the part above it must have its centre of
//     mass over the section, or the section's tension must carry the
//     overturning moment about its tipping edge. Sections also crush when
//     the load above exceeds their compressive capacity.
// The sweep is bottom-up connected by union-find from the top layer down, so
// each layer costs only the voxels in it.

import { VoxelWorld, VS, TAG_RUBBLE } from './world';
import { isAnchor, massOf, compressOf, tensionOf, spanOf, isBrittle } from './materials';

export type FailReason = 'unanchored' | 'span' | 'tip' | 'crush';

export interface FallPiece {
  /** voxel coordinates, flat xyz triples */
  coords: Int32Array;
  reason: FailReason;
  /** for tip failures: overturning direction in the xz plane */
  dir?: [number, number];
}

export interface AnalysisResult {
  pieces: FallPiece[];
  /** support voxels destroyed by crushing, flat xyz */
  crushed: number[];
  visited: number;
  ms: number;
  oversized: boolean;
}

export interface AnalysisOptions {
  maxComponent?: number;
  gravity?: number;
  /** multiplies tension and compression capacities */
  strength?: number;
}

const N6 = [[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]];

/** a voxel participates in structure if solid, not terrain, not settled rubble */
function structural(w: VoxelWorld, x: number, y: number, z: number): boolean {
  const m = w.get(x, y, z);
  if (m === 0 || isAnchor[m]) return false;
  return (w.getTag(x, y, z) & TAG_RUBBLE) === 0;
}

function anchorAt(w: VoxelWorld, x: number, y: number, z: number): boolean {
  if (y < 0) return true;
  const m = w.get(x, y, z);
  return m !== 0 && isAnchor[m] === 1;
}

export function analyzeStructure(w: VoxelWorld, seeds: number[], opt: AnalysisOptions = {}): AnalysisResult {
  const t0 = performance.now();
  const maxComp = opt.maxComponent ?? 260000;
  const g = opt.gravity ?? 9.81;
  const strength = opt.strength ?? 1;
  const NX = w.nx, NXZ = w.nx * w.nz;
  const key = (x: number, y: number, z: number) => x + z * NX + y * NXZ;
  const visited = new Set<number>();
  const res: AnalysisResult = { pieces: [], crushed: [], visited: 0, ms: 0, oversized: false };

  for (let s = 0; s + 2 < seeds.length; s += 3) {
    const sx = seeds[s], sy = seeds[s + 1], sz = seeds[s + 2];
    if (!structural(w, sx, sy, sz)) continue;
    const k0 = key(sx, sy, sz);
    if (visited.has(k0)) continue;
    // BFS component
    const xs: number[] = [], ys: number[] = [], zs: number[] = [];
    visited.add(k0);
    xs.push(sx); ys.push(sy); zs.push(sz);
    let anchored = false;
    let oversized = false;
    for (let i = 0; i < xs.length; i++) {
      const x = xs[i], y = ys[i], z = zs[i];
      for (const [dx, dy, dz] of N6) {
        const nx = x + dx, ny = y + dy, nz = z + dz;
        if (anchorAt(w, nx, ny, nz)) { anchored = true; continue; }
        if (!structural(w, nx, ny, nz)) continue;
        const k = key(nx, ny, nz);
        if (visited.has(k)) continue;
        visited.add(k);
        xs.push(nx); ys.push(ny); zs.push(nz);
      }
      if (xs.length > maxComp) { oversized = true; break; }
    }
    res.visited += xs.length;
    if (oversized) { res.oversized = true; continue; }
    if (!anchored) {
      res.pieces.push({ coords: packCoords(xs, ys, zs, null), reason: 'unanchored' });
      continue;
    }
    analyzeAnchored(w, xs, ys, zs, g, strength, res);
  }
  res.ms = performance.now() - t0;
  return res;
}

function packCoords(xs: number[], ys: number[], zs: number[], keep: Uint8Array | null, want = 1): Int32Array {
  let n = 0;
  for (let i = 0; i < xs.length; i++) if (!keep || keep[i] === want) n++;
  const out = new Int32Array(n * 3);
  let o = 0;
  for (let i = 0; i < xs.length; i++) {
    if (keep && keep[i] !== want) continue;
    out[o++] = xs[i]; out[o++] = ys[i]; out[o++] = zs[i];
  }
  return out;
}

function analyzeAnchored(
  w: VoxelWorld, xs: number[], ys: number[], zs: number[], g: number, strength: number, res: AnalysisResult,
): void {
  const n = xs.length;
  let x0 = Infinity, y0 = Infinity, z0 = Infinity, x1 = -Infinity, y1 = -Infinity, z1 = -Infinity;
  for (let i = 0; i < n; i++) {
    if (xs[i] < x0) x0 = xs[i]; if (xs[i] > x1) x1 = xs[i];
    if (ys[i] < y0) y0 = ys[i]; if (ys[i] > y1) y1 = ys[i];
    if (zs[i] < z0) z0 = zs[i]; if (zs[i] > z1) z1 = zs[i];
  }
  const bx = x1 - x0 + 1, by = y1 - y0 + 1, bz = z1 - z0 + 1;
  const grid = new Int32Array(bx * by * bz).fill(-1);
  const gi = (x: number, y: number, z: number) => (x - x0) + bx * ((z - z0) + bz * (y - y0));
  const at = (x: number, y: number, z: number) =>
    x < x0 || x > x1 || y < y0 || y > y1 || z < z0 || z > z1 ? -1 : grid[gi(x, y, z)];
  const mat = new Uint8Array(n);
  for (let i = 0; i < n; i++) {
    grid[gi(xs[i], ys[i], zs[i])] = i;
    mat[i] = w.get(xs[i], ys[i], zs[i]);
  }
  // anchor relations
  const anchorBelow = new Uint8Array(n);
  const anchorSide = new Uint8Array(n);
  for (let i = 0; i < n; i++) {
    const x = xs[i], y = ys[i], z = zs[i];
    if (anchorAt(w, x, y - 1, z)) anchorBelow[i] = 1;
    if (anchorAt(w, x + 1, y, z) || anchorAt(w, x - 1, y, z) || anchorAt(w, x, y, z + 1) ||
        anchorAt(w, x, y, z - 1) || anchorAt(w, x, y + 1, z)) anchorSide[i] = 1;
  }

  // ---- 1. span propagation (SPFA on small integer reach values)
  const S = new Int16Array(n);
  const queue = new Int32Array(Math.max(16, n * 4));
  let qh = 0, qt = 0;
  const inQ = new Uint8Array(n);
  const push = (i: number) => {
    if (inQ[i]) return;
    inQ[i] = 1;
    queue[qt] = i; qt = (qt + 1) % queue.length;
  };
  // vertical load paths: a voxel stacked on terrain through structure only
  const vert = new Uint8Array(n);
  {
    // process bottom-up so the voxel below is final
    const byY = [...Array(n).keys()].sort((a, b) => ys[a] - ys[b]);
    for (const i of byY) {
      if (anchorBelow[i] || anchorSide[i]) { vert[i] = 1; continue; }
      const b = at(xs[i], ys[i] - 1, zs[i]);
      if (b >= 0 && vert[b]) vert[i] = 1;
    }
  }
  for (let i = 0; i < n; i++) {
    if (vert[i]) { S[i] = spanOf[mat[i]] + 1; push(i); }
  }
  while (qh !== qt) {
    const i = queue[qh]; qh = (qh + 1) % queue.length;
    inQ[i] = 0;
    const s = S[i];
    if (s <= 0) continue;
    const x = xs[i], y = ys[i], z = zs[i];
    // up: load carried straight down keeps its reach (no gain, no loss);
    // full reach only comes from a vertical path to the ground (vert flag)
    const up = at(x, y + 1, z);
    if (up >= 0) {
      const v = Math.min(s, spanOf[mat[up]] + 1);
      if (v > S[up]) { S[up] = v; push(up); }
    }
    // horizontal: a member resting on a vertical load path spans its own
    // length (a timber floor on masonry walls is limited by the timber)
    const hs = [at(x + 1, y, z), at(x - 1, y, z), at(x, y, z + 1), at(x, y, z - 1)];
    for (const h of hs) {
      if (h < 0) continue;
      const base = vert[i] ? Math.max(s, spanOf[mat[h]] + 1) : s;
      const v = Math.min(base - 1, spanOf[mat[h]] + 1);
      if (v > S[h]) { S[h] = v; push(h); }
    }
    // hanging below
    const dn = at(x, y - 1, z);
    if (dn >= 0) {
      const v = Math.min(s - 2, spanOf[mat[dn]] + 1);
      if (v > S[dn]) { S[dn] = v; push(dn); }
    }
  }
  const supported = new Uint8Array(n);
  let unsupportedCount = 0;
  for (let i = 0; i < n; i++) { if (S[i] > 0) supported[i] = 1; else unsupportedCount++; }
  if (unsupportedCount > 0) {
    // split unsupported voxels into connected pieces
    const seen = new Uint8Array(n);
    for (let i = 0; i < n; i++) {
      if (supported[i] || seen[i]) continue;
      const px: number[] = [], py: number[] = [], pz: number[] = [];
      const stack = [i];
      seen[i] = 1;
      while (stack.length) {
        const j = stack.pop()!;
        px.push(xs[j]); py.push(ys[j]); pz.push(zs[j]);
        for (const [dx, dy, dz] of N6) {
          const k = at(xs[j] + dx, ys[j] + dy, zs[j] + dz);
          if (k >= 0 && !supported[k] && !seen[k]) { seen[k] = 1; stack.push(k); }
        }
      }
      res.pieces.push({ coords: packCoords(px, py, pz, null), reason: 'span' });
    }
  }

  // ---- 2. lever-aware layer sweep over supported voxels
  // bucket voxels by layer
  const layerStart = new Int32Array(by + 1);
  for (let i = 0; i < n; i++) if (supported[i]) layerStart[ys[i] - y0 + 1]++;
  for (let l = 0; l < by; l++) layerStart[l + 1] += layerStart[l];
  const order = new Int32Array(layerStart[by]);
  const fillPos = layerStart.slice();
  for (let i = 0; i < n; i++) if (supported[i]) order[fillPos[ys[i] - y0]++] = i;

  const parent = new Int32Array(n).fill(-1);
  const mass = new Float64Array(n);
  const mxs = new Float64Array(n);
  const mzs = new Float64Array(n);
  const side = new Uint8Array(n);
  // linked list of anchor-below contacts per root
  const cHead = new Int32Array(n).fill(-1);
  const cTail = new Int32Array(n).fill(-1);
  const cNext = new Int32Array(n).fill(-1);
  const failed = new Uint8Array(n); // per root
  const find = (i: number): number => {
    let r = i;
    while (parent[r] !== r) r = parent[r];
    while (parent[i] !== r) { const p = parent[i]; parent[i] = r; i = p; }
    return r;
  };
  const union = (a: number, b: number) => {
    let ra = find(a), rb = find(b);
    if (ra === rb) return;
    if (mass[ra] < mass[rb]) { const t = ra; ra = rb; rb = t; }
    parent[rb] = ra;
    mass[ra] += mass[rb]; mxs[ra] += mxs[rb]; mzs[ra] += mzs[rb];
    side[ra] |= side[rb];
    failed[ra] |= failed[rb];
    if (cHead[rb] >= 0) {
      if (cHead[ra] < 0) { cHead[ra] = cHead[rb]; cTail[ra] = cTail[rb]; }
      else { cNext[cTail[ra]] = cHead[rb]; cTail[ra] = cTail[rb]; }
    }
  };

  const supX: number[] = [], supZ: number[] = [], supM: number[] = [], supI: number[] = [];
  const rootSupports = new Map<number, number[]>();
  const failedRoots: { root: number; reason: FailReason; dir?: [number, number]; crushed?: number[] }[] = [];

  for (let l = by - 1; l >= -1; l--) {
    // l is the section layer (local); components above are those with layer > l
    if (l < by - 1) {
      rootSupports.clear();
      // structural supports: voxels at layer l under voxels at layer l+1
      const a = layerStart[l + 1], b = layerStart[l + 2];
      for (let q = a; q < b; q++) {
        const u = order[q];
        if (parent[u] < 0) continue;
        const r = find(u);
        if (failed[r]) continue;
        let list = rootSupports.get(r);
        if (!list) { list = []; rootSupports.set(r, list); }
        if (l >= 0) {
          const bi = at(xs[u], ys[u] - 1, zs[u]);
          if (bi >= 0 && supported[bi]) list.push(bi);
        }
      }
      for (const [r, list] of rootSupports) {
        if (side[r]) continue;
        // gather support points
        supX.length = 0; supZ.length = 0; supM.length = 0; supI.length = 0;
        for (const bi of list) { supX.push(xs[bi]); supZ.push(zs[bi]); supM.push(mat[bi]); supI.push(bi); }
        for (let c = cHead[r]; c >= 0; c = cNext[c]) { supX.push(xs[c]); supZ.push(zs[c]); supM.push(mat[c]); supI.push(-1); }
        if (supX.length === 0) continue; // span pass guarantees a path; be safe
        const W = mass[r] * g;
        const cx = mxs[r] / mass[r], cz = mzs[r] / mass[r];
        // crushing: only structural supports at this section crush
        let cap = 0;
        for (let k = 0; k < supX.length; k++) cap += compressOf[supM[k]] * strength;
        if (W > cap) {
          const crushed: number[] = [];
          for (let k = 0; k < supI.length; k++) if (supI[k] >= 0) crushed.push(supI[k]);
          failed[r] = 1;
          failedRoots.push({ root: r, reason: 'crush', crushed });
          continue;
        }
        // tipping about the support edge in the direction of the centre of mass
        let sx = 0, sz = 0;
        for (let k = 0; k < supX.length; k++) { sx += supX[k] + 0.5; sz += supZ[k] + 0.5; }
        sx /= supX.length; sz /= supX.length;
        const ex = cx - sx, ez = cz - sz;
        const el = Math.hypot(ex, ez);
        if (el < 1e-6) continue;
        const ux = ex / el, uz = ez / el;
        let pmax = -Infinity;
        for (let k = 0; k < supX.length; k++) {
          const p = (supX[k] + 0.5 - sx) * ux + (supZ[k] + 0.5 - sz) * uz + 0.5;
          if (p > pmax) pmax = p;
        }
        // finite compression: the reaction needs a compressed strip at the
        // edge, so the effective pivot sits half that strip inside the edge
        let strip = 0;
        {
          const ordered = supX.map((_, k) => k).sort((a, b) =>
            ((supX[b] - supX[a]) * ux + (supZ[b] - supZ[a]) * uz));
          let acc = 0;
          for (const k of ordered) {
            const p = (supX[k] + 0.5 - sx) * ux + (supZ[k] + 0.5 - sz) * uz + 0.5;
            acc += compressOf[supM[k]] * strength;
            strip = pmax - p + 1;
            if (acc >= W) break;
          }
          // linear share of the last strip
          strip = Math.max(0.25, strip * Math.min(1, W / Math.max(1, acc)));
        }
        const pivot = pmax - strip * 0.5;
        const d = el - pivot; // overhang of the centre of mass past the pivot, voxels
        if (d <= 0) continue;
        let mcap = 0;
        for (let k = 0; k < supX.length; k++) {
          const p = (supX[k] + 0.5 - sx) * ux + (supZ[k] + 0.5 - sz) * uz;
          const arm = pivot - p;
          if (arm > 0) mcap += tensionOf[supM[k]] * strength * arm * VS;
        }
        const mreq = W * d * VS;
        if (mreq > mcap) {
          failed[r] = 1;
          // the compressed strip at the hinge crushes as the piece goes over:
          // material on both sides of the section, so the piece's own
          // footprint loses its edge too (a wide plinth below must not keep
          // carrying it)
          const crushed: number[] = [];
          const lim = Math.max(1, Math.ceil(strip));
          for (let k = 0; k < supX.length; k++) {
            if (supI[k] < 0) continue;
            const p = (supX[k] + 0.5 - sx) * ux + (supZ[k] + 0.5 - sz) * uz + 0.5;
            if (pmax - p < lim) {
              crushed.push(supI[k]);
              const up = at(supX[k], ys[supI[k]] + 1, supZ[k]);
              if (up >= 0) crushed.push(up);
            }
          }
          failedRoots.push({ root: r, reason: 'tip', dir: [ux, uz], crushed });
        }
      }
    }
    if (l < 0) break;
    // add layer l voxels
    const a = layerStart[l], b = layerStart[l + 1];
    for (let q = a; q < b; q++) {
      const i = order[q];
      parent[i] = i;
      const m = massOf[mat[i]];
      mass[i] = m; mxs[i] = m * (xs[i] + 0.5); mzs[i] = m * (zs[i] + 0.5);
      side[i] = anchorSide[i];
      if (anchorBelow[i]) { cHead[i] = i; cTail[i] = i; }
    }
    for (let q = a; q < b; q++) {
      const i = order[q];
      const x = xs[i], y = ys[i], z = zs[i];
      const nb = [at(x + 1, y, z), at(x - 1, y, z), at(x, y, z + 1), at(x, y, z - 1)];
      for (const j of nb) if (j >= 0 && supported[j] && parent[j] >= 0) {
        if (failed[find(j)]) continue;
        union(i, j);
      }
      const up = at(x, y + 1, z);
      if (up >= 0 && supported[up] && parent[up] >= 0) {
        if (!failed[find(up)]) union(i, up);
      }
    }
  }

  if (failedRoots.length === 0) return;
  // collect voxels of failed roots. A voxel belongs to the failed root it
  // was united with before the failure; failed roots never merge afterwards.
  const pieceOf = new Int32Array(n).fill(-1);
  const rootIndex = new Map<number, number>();
  failedRoots.forEach((f, idx) => rootIndex.set(f.root, idx));
  for (let i = 0; i < n; i++) {
    if (!supported[i] || parent[i] < 0) continue;
    const r = find(i);
    const idx = rootIndex.get(r);
    if (idx !== undefined) pieceOf[i] = idx;
  }
  for (let fi = 0; fi < failedRoots.length; fi++) {
    const px: number[] = [], py: number[] = [], pz: number[] = [];
    for (let i = 0; i < n; i++) if (pieceOf[i] === fi) { px.push(xs[i]); py.push(ys[i]); pz.push(zs[i]); }
    if (px.length === 0) continue;
    const f = failedRoots[fi];
    res.pieces.push({ coords: packCoords(px, py, pz, null), reason: f.reason, dir: f.dir });
    if (f.crushed) for (const c of f.crushed) res.crushed.push(xs[c], ys[c], zs[c]);
  }
}

/** Glass-connected panes touching a voxel set, for brittle whole-pane failure. */
export function collectPane(w: VoxelWorld, sx: number, sy: number, sz: number, limit = 4000): number[] {
  const m0 = w.get(sx, sy, sz);
  if (!isBrittle[m0]) return [];
  const NX = w.nx, NXZ = w.nx * w.nz;
  const seen = new Set<number>([sx + sz * NX + sy * NXZ]);
  const out = [sx, sy, sz];
  for (let i = 0; i < out.length && out.length < limit * 3; i += 3) {
    const x = out[i], y = out[i + 1], z = out[i + 2];
    for (const [dx, dy, dz] of N6) {
      const nx = x + dx, ny = y + dy, nz = z + dz;
      if (!isBrittle[w.get(nx, ny, nz)]) continue;
      const k = nx + nz * NX + ny * NXZ;
      if (seen.has(k)) continue;
      seen.add(k);
      out.push(nx, ny, nz);
    }
  }
  return out;
}
