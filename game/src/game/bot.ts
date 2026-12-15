// Timed course bot: plays the nine holes through the live Course state machine
// in game time, moving the real Player controller (collisions, step-up, jump,
// swimming) along A* routes. It knows every answer (the caddie's first line)
// and never hesitates, so its time is a lower bound on a round: movement,
// detonation and settling only. Reading cards, looking around and aiming are
// human time and are not measured here.
import { Game } from './game';
import { Course } from './course';
import { Island } from './island';
import { CLUBS } from './clubs';
import { caddieLines } from './caddie';
import { VS, INV_VS } from '../engine/world';
import { SEA } from './island/plan';

const DT = 1 / 60;
const CELL = VS; // one voxel column per cell, centred on the voxel
const cc = (i: number) => (i + 0.5) * CELL;
const SWIM_Y = SEA - 1.55; // where the swimming controller floats
const LAND_V = 7.8, SWIM_V = 3.2, WALK_V = 4.6;

/** layered walk grid: the standing level reachable from a reference height; a player centred on a voxel
 *  column overlaps exactly the 3x3 columns around it (half-width 0.28 m), as in Player.collides */
class WalkGrid {
  readonly nx: number; readonly nz: number;
  private cache = new Map<number, number>();
  constructor(private g: Game) {
    const w = g.world;
    this.nx = Math.floor(w.nx * VS / CELL); this.nz = Math.floor(w.nz * VS / CELL);
  }
  /** highest floor at or below ref + up (and above ref - 14) where the player box fits; SWIM_Y on water; NaN if none */
  standFrom(i: number, j: number, ref: number, up: number): number {
    if (i < 2 || j < 2 || i >= this.nx - 2 || j >= this.nz - 2) return NaN;
    const top = Math.floor((ref + up) * INV_VS + 1e-4);
    const key = (i + j * this.nx) * 512 + top;
    const hit = this.cache.get(key);
    if (hit !== undefined) return hit;
    const w = this.g.world;
    const any = (y: number) => { for (let z = j - 1; z <= j + 1; z++) for (let x = i - 1; x <= i + 1; x++) if (w.solid(x, y, z)) return true; return false; };
    const clear = (L: number) => { for (let y = L; y < L + 8; y++) if (any(y)) return false; return true; };
    const swimL = Math.floor(SWIM_Y * INV_VS);
    const bottom = Math.max(0, Math.floor((ref - 14) * INV_VS));
    let out = NaN;
    for (let L = top; L >= bottom; L--) {
      if (L <= swimL) { if (clear(swimL)) out = SWIM_Y; break; } // no floor above the water: float
      if (any(L - 1) && clear(L)) { out = L * VS; break; }
    }
    this.cache.set(key, out);
    return out;
  }
  reset(): void { this.cache.clear(); }
  swim(h: number): boolean { return h + 0.9 < SEA; }
}

class Heap {
  k: number[] = []; p: number[] = [];
  get size(): number { return this.k.length; }
  push(key: number, pri: number): void {
    const k = this.k, p = this.p; let i = k.length; k.push(key); p.push(pri);
    while (i > 0) { const q = (i - 1) >> 1; if (p[q] <= pri) break; k[i] = k[q]; p[i] = p[q]; i = q; }
    k[i] = key; p[i] = pri;
  }
  pop(): number {
    const k = this.k, p = this.p; const top = k[0]; const lk = k.pop()!, lp = p.pop()!;
    if (k.length) {
      let i = 0; const n = k.length;
      for (;;) { let c = 2 * i + 1; if (c >= n) break; if (c + 1 < n && p[c + 1] < p[c]) c++; if (p[c] >= lp) break; k[i] = k[c]; p[i] = p[c]; i = c; }
      k[i] = lk; p[i] = lp;
    }
    return top;
  }
}

/** A* in seconds of sprint/swim time; goal(i,j,h) ends the search; hint(i,j) is an admissible lower bound in metres */
function route(grid: WalkGrid, sx: number, sz: number, sy: number, goal: (i: number, j: number, h: number) => boolean, hint: (i: number, j: number) => number, speed: number): [number, number, number][] | null {
  const nx = grid.nx;
  const si = Math.floor(sx / CELL), sj = Math.floor(sz / CELL);
  const g = new Map<number, number>(), from = new Map<number, number>(), height = new Map<number, number>();
  const open = new Heap();
  const s = si + sj * nx;
  g.set(s, 0); open.push(s, hint(si, sj) / speed);
  let exp = 0, best = s, bestH = hint(si, sj);
  const unwind = (c: number): [number, number, number][] => {
    const out: [number, number, number][] = [];
    for (let q: number | undefined = c; q !== undefined; q = from.get(q)) { const qi = q % nx; out.push([cc(qi), cc((q - qi) / nx), q === s ? sy : height.get(q)!]); }
    return out.reverse();
  };
  while (open.size && exp++ < 2500000) {
    const c = open.pop();
    const ci = c % nx, cj = (c - ci) / nx;
    const ch = c === s ? sy : height.get(c)!;
    if (goal(ci, cj, ch)) return unwind(c);
    const hc = hint(ci, cj);
    if (hc < bestH) { bestH = hc; best = c; }
    const gc = g.get(c)!;
    // step up 0.5 m free, jump 1 m, climb out of the water up to 3 m; drops are free
    const up = grid.swim(ch) ? 3.0 : 1.0;
    const rise = (h: number) => (h - ch <= 0.51 ? 0 : grid.swim(ch) ? 0.6 : 0.3);
    for (let dj = -1; dj <= 1; dj++) for (let di = -1; di <= 1; di++) {
      if (!di && !dj) continue;
      const ni = ci + di, nj = cj + dj;
      const nh = grid.standFrom(ni, nj, ch, up);
      if (Number.isNaN(nh)) continue;
      const extra = rise(nh);
      if (di && dj) { // no corner cutting
        const a = grid.standFrom(ci + di, cj, ch, up), b = grid.standFrom(ci, cj + dj, ch, up);
        if (Number.isNaN(a) || Number.isNaN(b) || Math.abs(a - ch) > 1.01 || Math.abs(b - ch) > 1.01) continue;
      }
      const v = grid.swim(nh) || grid.swim(ch) ? SWIM_V : speed;
      const ng = gc + Math.hypot(di, dj) * CELL / v + extra;
      const n = ni + nj * nx;
      if (ng < (g.get(n) ?? Infinity)) { g.set(n, ng); from.set(n, c); height.set(n, nh); open.push(n, ng + hint(ni, nj) / LAND_V); }
    }
  }
  lastPartial = { path: unwind(best), gap: bestH, expanded: exp };
  return null;
}
/** closest approach of the last failed route: its path and the remaining gap in metres */
export let lastPartial: { path: [number, number, number][]; gap: number; expanded: number } | null = null;

export interface BotHole { hole: number; label: string; strokes: number; total: number | null; travelS: number; travelM: number; walkS: number; walkM: number; fireS: number; assists: number; routeFail: number; replans: number; fails: string[] }

export function timedRound(game: Game, course: Course, island: Island, opts: { sprint?: boolean; start?: () => void } = {}): { holes: BotHole[]; totalS: number; travelS: number; walkS: number; fireS: number; assists: number; routeFail: number; replans: number } {
  const sprint = opts.sprint ?? true;
  const speed = sprint ? LAND_V : WALK_V;
  const grid = new WalkGrid(game);
  const p = game.player;
  const holes: BotHole[] = [];

  /** move along a path with the real controller until done() or the path ends; returns seconds and metres */
  const follow = (path: [number, number, number][], done: () => boolean, rec: BotHole, replan: () => [number, number, number][] | null): [number, number] => {
    let replanned = false;
    let t = 0, m = 0, idx = 0, jump = false, stuckT = 0, lastX = p.x, lastZ = p.z, chk = 0;
    let end = path[path.length - 1];
    while (t < 400) {
      if (done()) break;
      while (idx < path.length - 1 && Math.hypot(path[idx][0] - p.x, path[idx][1] - p.z) < 0.5) idx++;
      const tgt = path[Math.min(path.length - 1, idx + 2)];
      const dEnd = Math.hypot(end[0] - p.x, end[1] - p.z);
      if (idx >= path.length - 1 && dEnd < 0.5) break;
      p.yaw = Math.atan2(-(tgt[0] - p.x), -(tgt[1] - p.z));
      if (p.swimming && tgt[2] > p.y + 0.6) jump = true; // climb out where the route leaves the water
      const ox = p.x, oz = p.z;
      p.update(DT, 1, 0, jump, sprint);
      jump = false;
      game.step(DT);
      t += DT; m += Math.hypot(p.x - ox, p.z - oz);
      if ((chk += DT) >= 0.5) {
        chk = 0;
        if (Math.hypot(p.x - lastX, p.z - lastZ) < 0.3) {
          jump = true; stuckT += 0.5;
          if (stuckT >= 1.5 && !replanned) { // the world changed under the cached grid (baked rubble): re-plan from here
            grid.reset();
            const np = replan();
            replanned = true; rec.replans++;
            if (np && np.length > 1) { path = np; end = np[np.length - 1]; idx = 0; stuckT = 0; }
          }
          if (stuckT >= 3) { // navigation assist: hop to a later waypoint, counted
            const q = path[Math.min(path.length - 1, idx + 12)];
            p.x = q[0]; p.z = q[1]; p.y = q[2] + 0.05; p.vx = p.vz = p.vy = 0;
            let near = Infinity;
            for (const bd of game.destruction.physics.bodies) near = Math.min(near, Math.hypot(bd.px - ox, bd.pz - oz));
            rec.assists++; rec.fails.push(`assist at (${ox.toFixed(1)},${p.y.toFixed(1)},${oz.toFixed(1)}), nearest debris body ${near.toFixed(1)} m, blocked ahead ${p.collides(ox - Math.sin(p.yaw) * 0.3, p.y + 0.3, oz - Math.cos(p.yaw) * 0.3)}, by voxels alone ${((ex) => { p.extra = null; const r = p.collides(ox - Math.sin(p.yaw) * 0.3, p.y + 0.3, oz - Math.cos(p.yaw) * 0.3); p.extra = ex; return r; })(p.extra)}`); stuckT = 0; idx = Math.min(path.length - 1, idx + 12);
          }
        } else stuckT = 0;
        lastX = p.x; lastZ = p.z;
      }
    }
    // settle the walker
    p.vx = p.vz = 0;
    return [t, m];
  };

  opts.start?.();
  const phase = (): string => course.phase;
  for (let i = 0; i < island.holes.length; i++) {
    const h = island.holes[i];
    const rec: BotHole = { hole: h.n, label: '', strokes: 0, total: null, travelS: 0, travelM: 0, walkS: 0, walkM: 0, fireS: 0, assists: 0, routeFail: 0, replans: 0, fails: [] };
    holes.push(rec);
    if (course.phase !== 'travel' || course.holeIdx !== i) throw new Error(`bot: expected travel to hole ${i + 1}, got ${course.phase} ${course.holeIdx + 1}`);
    // travel: route to the tee; arrival is decided by the course (7 m)
    const tee = course.teePos();
    const ti = tee.x / CELL - 0.5, tj = tee.z / CELL - 0.5;
    const toTee = () => route(grid, p.x, p.z, p.y, (a, b) => Math.hypot(a - ti, b - tj) * CELL < 3, (a, b) => Math.max(0, Math.hypot(a - ti, b - tj) * CELL - 3), speed);
    const path = toTee();
    if (!path) {
      rec.routeFail++;
      const e = lastPartial!.path[lastPartial!.path.length - 1];
      rec.fails.push(`travel from (${p.x.toFixed(1)},${p.z.toFixed(1)}) to tee (${tee.x.toFixed(1)},${tee.y.toFixed(2)},${tee.z.toFixed(1)}): stopped at ${JSON.stringify(lastPartial!.path.slice(-4))}, gap ${lastPartial!.gap.toFixed(1)} m, expanded ${lastPartial!.expanded}`);
      course.travelTo(i, true);
    }
    else { const [s, m] = follow(path, () => phase() !== 'travel', rec, toTee); rec.travelS = s; rec.travelM = m; }
    let guard = 0;
    while (phase() === 'travel' && guard++ < 600) { game.step(DT); rec.travelS += DT; }
    if (phase() !== 'intro') { rec.routeFail++; course.travelTo(i, true); while (phase() !== 'intro' && guard++ < 1200) game.step(DT); }
    course.play();
    // plan: walk within reach of each charge, then set it
    const line = caddieLines(h, island.terrain)[0];
    for (const q of line.charges) {
      const reach = game.reach - 0.6;
      const qi = q.x / CELL - 0.5, qj = q.z / CELL - 0.5;
      const inReach = (a: number, b: number, hh: number) => Math.hypot((a - qi) * CELL, (b - qj) * CELL, hh + 1.6 - q.y) < reach;
      const toCharge = () => route(grid, p.x, p.z, p.y, inReach, (a, b) => Math.max(0, Math.hypot(a - qi, b - qj) * CELL - reach), speed);
      const wp = toCharge();
      if (!wp) {
        rec.routeFail++;
        const e = lastPartial!.path[lastPartial!.path.length - 1];
        rec.fails.push(`charge ${q.club} (${q.x},${q.y.toFixed(2)},${q.z}) from (${p.x.toFixed(1)},${p.z.toFixed(1)}): closest (${e[0]},${e[1]}) h ${grid.standFrom(Math.round(e[0] / CELL), Math.round(e[1] / CELL), p.y, 1.0).toFixed(2)}, gap ${lastPartial!.gap.toFixed(1)} m`);
      }
      else if (wp.length > 1) { const [s, m] = follow(wp, () => false, rec, toCharge); rec.walkS += s; rec.walkM += m; }
      const club = CLUBS.find((k) => k.id === q.club)!;
      const d = q.dir ?? [0, 0, -1];
      game.addCharge(q.x, q.y, q.z, 0, 1, 0, d[0], d[1], d[2], club);
    }
    game.fire();
    guard = 0;
    while (phase() !== 'result' && phase() !== 'plan' && guard++ < 3000) { game.step(DT); rec.fireS += DT; }
    if (phase() === 'plan') course.pickUp();
    grid.reset();
    const r = course.lastResult;
    rec.strokes = course.strokes; rec.total = r?.total ?? null; rec.label = r?.label ?? '';
    course.next();
  }
  const sum = (f: (h: BotHole) => number) => holes.reduce((a, h) => a + f(h), 0);
  const travelS = sum((h) => h.travelS), walkS = sum((h) => h.walkS), fireS = sum((h) => h.fireS);
  return { holes, totalS: travelS + walkS + fireS, travelS, walkS, fireS, assists: sum((h) => h.assists), routeFail: sum((h) => h.routeFail), replans: sum((h) => h.replans) };
}
