// DOM interface: HUD, cards, toasts, minimap and map.

import { Island } from './island';
import { HoleSpec } from './island/holes';
import { SEA } from './island/plan';
import { M } from '../engine/materials';
import { CLUBS } from './clubs';
import { HoleResult } from './score';
import type { Course } from './course';

const esc = (s: string) => s.replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]!));

function el<K extends keyof HTMLElementTagNameMap>(tag: K, cls: string, parent?: HTMLElement, html?: string): HTMLElementTagNameMap[K] {
  const e = document.createElement(tag);
  if (cls) e.className = cls;
  if (html !== undefined) e.innerHTML = html;
  if (parent) parent.appendChild(e);
  return e;
}

export function fmtToPar(d: number): string { return d === 0 ? 'E' : d > 0 ? `+${d}` : `${d}`; }

export interface MapMarker { x: number; z: number; kind: 'player' | 'vehicle' | 'hole' | 'next' | 'done'; label?: string; yaw?: number }

export class UI {
  readonly root: HTMLElement;
  readonly hud: HTMLElement;
  private holePanel: HTMLElement;
  private objective: HTMLElement;
  private toasts: HTMLElement;
  private clubs: HTMLElement;
  private clubEls: HTMLElement[] = [];
  private chargeInfo: HTMLElement;
  private hint: HTMLElement;
  private prompt: HTMLElement;
  private speedo: HTMLElement;
  private crosshair: HTMLElement;
  private card: HTMLElement;
  private cardInner: HTMLElement;
  private mini: HTMLCanvasElement;
  private miniCtx: CanvasRenderingContext2D;
  private base: HTMLCanvasElement;
  private bigmap: HTMLElement;
  private bigCanvas: HTMLCanvasElement;
  private flash: HTMLElement;
  private cache = new Map<HTMLElement, string>();
  cardKind: string | null = null;
  onAction: (a: string, arg?: number) => void = () => {};
  course!: Course;

  constructor(private island: Island) {
    this.root = document.getElementById('ui')!;
    this.hud = el('div', 'hud hidden', this.root);
    this.holePanel = el('div', 'panel hole-panel', this.hud);
    this.objective = el('div', 'objective', this.hud);
    this.toasts = el('div', 'toasts', this.hud);
    const mapWrap = el('div', 'mini-wrap', this.hud);
    this.mini = el('canvas', 'mini', mapWrap);
    this.mini.width = 216; this.mini.height = 196;
    this.miniCtx = this.mini.getContext('2d')!;
    el('div', 'mini-n', mapWrap, 'N');
    this.crosshair = el('div', 'crosshair', this.hud);
    this.clubs = el('div', 'clubs', this.hud);
    for (const c of CLUBS) {
      const e = el('div', 'club', this.clubs, `<span class="key">${c.key}</span><span class="sw" style="background:#${c.color.toString(16).padStart(6, '0')}"></span><span class="nm">${c.name}</span>`);
      e.title = c.blurb;
      const i = this.clubEls.length;
      e.addEventListener('pointerdown', (ev) => { ev.preventDefault(); ev.stopPropagation(); this.onAction('club', i); });
      this.clubEls.push(e);
    }
    this.chargeInfo = el('div', 'charge-info', this.hud);
    this.prompt = el('div', 'prompt', this.hud);
    this.hint = el('div', 'hint', this.hud);
    this.speedo = el('div', 'speedo', this.hud);
    this.flash = el('div', 'flash', this.root);
    this.card = el('div', 'card-wrap hidden', this.root);
    this.cardInner = el('div', 'card', this.card);
    this.card.addEventListener('click', (e) => {
      const b = (e.target as HTMLElement).closest('[data-a]') as HTMLElement | null;
      if (b) { e.stopPropagation(); this.onAction(b.dataset.a!, b.dataset.n ? +b.dataset.n : undefined); }
    });
    this.card.addEventListener('input', (e) => {
      const t = e.target as HTMLInputElement;
      if (t.dataset.s) this.onAction(t.dataset.s, t.type === 'checkbox' ? (t.checked ? 1 : 0) : +t.value);
    });
    this.bigmap = el('div', 'bigmap hidden', this.root);
    this.bigCanvas = el('canvas', 'big', this.bigmap);
    this.bigmap.addEventListener('pointerdown', () => this.toggleBigMap(false)); // touch: tap to close
    this.bigCanvas.width = 720; this.bigCanvas.height = 648;
    this.base = this.renderBase();
  }

  private set(e: HTMLElement, html: string): void {
    if (this.cache.get(e) === html) return;
    this.cache.set(e, html);
    e.innerHTML = html;
  }

  // ------------------------------------------------------------------ map

  private renderBase(): HTMLCanvasElement {
    const t = this.island.terrain, d = this.island.districts;
    const W = 240, H = 216;
    const c = document.createElement('canvas');
    c.width = W; c.height = H;
    const g = c.getContext('2d')!;
    const img = g.createImageData(W, H);
    for (let z = 0; z < H; z++) for (let x = 0; x < W; x++) {
      const h = t.heightAt(x + 0.5, z + 0.5);
      const vx = Math.floor((x + 0.5) * 4), vz = Math.floor((z + 0.5) * 4);
      const surf = t.surface[vx + vz * t.nx];
      let r: number, gg: number, b: number;
      if (h < SEA - 0.05) {
        const dpt = Math.min(1, (SEA - h) / 9);
        r = 120 - dpt * 80; gg = 196 - dpt * 90; b = 205 - dpt * 50;
      } else {
        const k = Math.min(1, (h - SEA) / 18);
        if (surf === M.SAND || surf === M.SAND_WET) { r = 226; gg = 206; b = 150; }
        else if (surf === M.ROCK || surf === M.CLIFF || surf === M.ROCK_DARK || surf === M.GRAVEL) { r = 150 + k * 20; gg = 146 + k * 20; b = 136 + k * 20; }
        else { r = 112 + k * 40; gg = 158 + k * 25; b = 92 + k * 10; }
        if (t.road[vx + vz * t.nx]) { r = 96; gg = 98; b = 104; }
        const o = d.occ[x + z * d.ow];
        if (o === 1) { r = 120; gg = 86; b = 70; }
        else if (o === 4) { r = 196; gg = 182; b = 108; }
        else if (o === 5 || o === 6) { r *= 0.72; gg *= 0.82; b *= 0.7; }
        // hill shading from the west-north-west
        const s = (t.heightAt(x - 0.5, z - 0.2) - t.heightAt(x + 1.5, z + 0.4)) * 0.08;
        const sh = Math.max(0.75, Math.min(1.2, 1 + s));
        r *= sh; gg *= sh; b *= sh;
      }
      const i = (x + z * W) * 4;
      img.data[i] = r; img.data[i + 1] = gg; img.data[i + 2] = b; img.data[i + 3] = 255;
    }
    g.putImageData(img, 0, 0);
    return c;
  }

  private drawMap(ctx: CanvasRenderingContext2D, w: number, h: number, markers: MapMarker[], big: boolean): void {
    const sx = w / 240, sz = h / 216;
    ctx.imageSmoothingEnabled = true;
    ctx.drawImage(this.base, 0, 0, w, h);
    const t = performance.now() / 1000;
    for (const m of markers) {
      const x = m.x * sx, y = m.z * sz;
      if (m.kind === 'hole' || m.kind === 'next' || m.kind === 'done') {
        const r = big ? 13 : 6.5;
        if (m.kind === 'next') {
          ctx.strokeStyle = `rgba(255,226,122,${0.6 + Math.sin(t * 4) * 0.3})`;
          ctx.lineWidth = big ? 3 : 2;
          ctx.beginPath(); ctx.arc(x, y, r + 3 + Math.sin(t * 4) * 1.5, 0, Math.PI * 2); ctx.stroke();
        }
        ctx.fillStyle = m.kind === 'done' ? 'rgba(40,60,40,0.85)' : m.kind === 'next' ? '#ffe27a' : 'rgba(255,255,255,0.9)';
        ctx.beginPath(); ctx.arc(x, y, r, 0, Math.PI * 2); ctx.fill();
        ctx.fillStyle = m.kind === 'done' ? '#cfe8c8' : '#1d2a22';
        ctx.font = `700 ${big ? 14 : 8}px system-ui, sans-serif`;
        ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
        ctx.fillText(m.label ?? '', x, y + 0.5);
        if (big && m.kind !== 'done') {
          const h0 = this.island.holes.find((q) => String(q.n) === m.label);
          if (h0) {
            ctx.font = '600 13px system-ui, sans-serif';
            ctx.fillStyle = 'rgba(20,24,28,0.75)';
            const tw = ctx.measureText(h0.name).width;
            ctx.fillRect(x + r + 4, y - 9, tw + 10, 18);
            ctx.fillStyle = '#fff'; ctx.textAlign = 'left';
            ctx.fillText(h0.name, x + r + 9, y + 0.5);
          }
        }
      } else if (m.kind === 'vehicle') {
        ctx.fillStyle = '#2b6cb0';
        ctx.fillRect(x - (big ? 4 : 2.5), y - (big ? 4 : 2.5), big ? 8 : 5, big ? 8 : 5);
      }
    }
    if (big) {
      ctx.font = '600 12px system-ui, sans-serif';
      ctx.textAlign = 'center';
      for (const l of this.island.districts.landmarks) {
        ctx.fillStyle = 'rgba(255,255,255,0.85)';
        ctx.strokeStyle = 'rgba(0,0,0,0.5)'; ctx.lineWidth = 3;
        ctx.strokeText(l.name, l.x * sx, l.z * sz); ctx.fillText(l.name, l.x * sx, l.z * sz);
      }
    }
    const p = markers.find((m) => m.kind === 'player');
    if (p) {
      const x = p.x * sx, y = p.z * sz, a = p.yaw ?? 0, s = big ? 11 : 7;
      ctx.save(); ctx.translate(x, y); ctx.rotate(-a);
      ctx.fillStyle = '#ff4d3a'; ctx.strokeStyle = '#fff'; ctx.lineWidth = 1.5;
      ctx.beginPath(); ctx.moveTo(0, -s); ctx.lineTo(s * 0.65, s * 0.7); ctx.lineTo(0, s * 0.35); ctx.lineTo(-s * 0.65, s * 0.7); ctx.closePath();
      ctx.fill(); ctx.stroke(); ctx.restore();
    }
  }

  updateMap(markers: MapMarker[]): void {
    this.drawMap(this.miniCtx, this.mini.width, this.mini.height, markers, false);
    if (!this.bigmap.classList.contains('hidden')) this.drawMap(this.bigCanvas.getContext('2d')!, this.bigCanvas.width, this.bigCanvas.height, markers, true);
  }

  toggleBigMap(show?: boolean): void {
    const on = show ?? this.bigmap.classList.contains('hidden');
    this.bigmap.classList.toggle('hidden', !on);
  }

  get bigMapOpen(): boolean { return !this.bigmap.classList.contains('hidden'); }

  // ------------------------------------------------------------------ HUD

  showHud(on: boolean): void { this.hud.classList.toggle('hidden', !on); }

  updateHud(s: {
    phase: string; hole: HoleSpec; strokes: number; charges: number; club: number; toPar: { total: number; par: number; played: number };
    standing: number; dist: number; bearing: string; driving: string | null; speed: number; prompt: string; free: boolean; freeShots: number; penalties: number; scan: boolean; inReach: boolean; touch?: boolean;
  }): void {
    const h = s.hole;
    if (s.free) {
      this.set(this.holePanel, `<div class="t">Free play</div><div class="sub">No strokes, no par. ${s.freeShots} charges fired.</div>`);
    } else {
      const tp = s.toPar.played ? `<span class="topar">${fmtToPar(s.toPar.total - s.toPar.par)}</span> thru ${s.toPar.played}` : 'Round not started';
      const pen = s.penalties ? ` <span class="pen">+${s.penalties} pen.</span>` : '';
      this.set(this.holePanel, `<div class="t"><b>${h.n}</b> ${esc(h.name)}</div><div class="sub">${esc(h.district)} · Par ${h.par}</div>` +
        `<div class="row"><span>Strokes <b>${s.strokes}</b>${s.charges ? ` <i>+${s.charges} set</i>` : ''}${pen}</span><span>${tp}</span></div>`);
    }
    let obj = '';
    if (s.free) obj = 'Free play: charges anywhere on the island.';
    else if (s.phase === 'travel') obj = `Next: hole ${h.n}, ${esc(h.name)}. <b>${Math.round(s.dist)} m ${s.bearing}</b> · follow the light`;
    else if (s.phase === 'plan') obj = `Drop it on the <b>${esc(h.green.label)}</b> · standing ${Math.round(s.standing * 100)}%, down at ${Math.round(h.downAt * 100)}%`;
    else if (s.phase === 'firing' || s.phase === 'settle') obj = 'Fire in the hole…';
    this.set(this.objective, obj);
    this.clubEls.forEach((e, i) => e.classList.toggle('on', i === s.club));
    const playing = s.phase === 'plan' || s.free;
    this.clubs.classList.toggle('hidden', !playing || !!s.driving);
    this.crosshair.classList.toggle('hidden', !!s.driving || s.phase === 'firing' || s.phase === 'settle');
    this.set(this.chargeInfo, playing && !s.driving ? (s.touch
      ? (s.charges ? `${s.charges} charge${s.charges > 1 ? 's' : ''} set · tap <b>Fire</b>` : '<b>Tap</b> the structure (within 7 m) to place a charge')
      : (s.charges ? `${s.charges} charge${s.charges > 1 ? 's' : ''} set · <b>F</b> to fire` : s.inReach ? '<b>Click</b> to place a charge' : 'Walk closer to place a charge (7 m reach)')) : '');
    let hint = '';
    if (s.driving) hint = '<b>W/S</b> drive · <b>A/D</b> steer · <b>Space</b> brake · <b>E</b> get out';
    else if (s.phase === 'plan') hint = `<b>1–4</b> club · <b>Z</b> undo · <b>R</b> ${s.scan ? 'hide' : 'read the'} load · <b>H</b> caddie · <b>Tab</b> card · <b>Backspace</b> replay · <b>P</b> pick up`;
    else if (s.free) hint = '<b>1–4</b> club · <b>Z</b> undo · <b>F</b> fire · <b>Q</b> slow-mo · <b>E</b> vehicles · <b>M</b> map · <b>Esc</b> menu';
    else if (s.phase === 'firing' || s.phase === 'settle') hint = '<b>Hold Q</b> slow motion';
    else if (s.phase === 'travel') hint = '<b>WASD</b> walk · <b>Shift</b> run · <b>E</b> vehicles · <b>M</b> map · <b>T</b> skip to tee · <b>Tab</b> card';
    this.set(this.hint, hint);
    this.set(this.prompt, s.prompt);
    this.set(this.speedo, s.driving ? `<b>${Math.round(Math.abs(s.speed) * 3.6)}</b> km/h<div>${esc(s.driving)}</div>` : '');
  }

  toast(text: string, kind: 'info' | 'good' | 'bad' = 'info'): void {
    const t = el('div', `toast ${kind}`, this.toasts, esc(text));
    while (this.toasts.children.length > 3) this.toasts.firstChild!.remove();
    setTimeout(() => t.classList.add('out'), 4200);
    setTimeout(() => t.remove(), 4800);
  }

  flashWhite(a = 0.5): void {
    this.flash.style.transition = 'none';
    this.flash.style.opacity = String(a);
    requestAnimationFrame(() => { this.flash.style.transition = 'opacity 0.6s'; this.flash.style.opacity = '0'; });
  }

  // ---------------------------------------------------------------- cards

  showCard(kind: string, html: string): void {
    this.cardKind = kind;
    this.cardInner.className = `card ${kind}`;
    this.cardInner.innerHTML = html;
    this.card.classList.remove('hidden');
  }

  hideCards(): void {
    this.cardKind = null;
    this.card.classList.add('hidden');
  }

  get cardOpen(): boolean { return this.cardKind !== null; }

  title(best: number | null, par: number, rounds: number): void {
    this.showCard('title', `
      <div class="logo">KEYSTONE ISLE</div>
      <div class="tag">Demolition golf on a condemned island</div>
      <p>Eighteen structures are coming down. Every charge you fire is a stroke, and on the ram holes so is every run with the works truck. Drop each one on its green, keep the neighbours standing, and go round in as few as you can.</p>
      <div class="btns">
        <button data-a="start" class="primary">Play the course <small>par ${par}</small></button>
        <button data-a="free">Free play</button>
        <button data-a="help">How to play</button>
      </div>
      ${best !== null ? `<div class="best">Best round: <b>${best}</b> (${fmtToPar(best - par)}) · ${rounds} round${rounds === 1 ? '' : 's'} played</div>` : ''}
      <div class="foot">Voxics engine · every structure is simulated voxel by voxel · <button data-a="bench" class="linkish">Benchmark</button></div>`);
  }

  help(touch = false): void {
    this.showCard('help', `
      <h2>How to play</h2>
      <div class="cols">
        <div>
          <h3>The game</h3>
          <ul>
            <li>Each hole is a condemned structure. Walk or drive to its <b>tee</b> (the column of light).</li>
            <li>Place charges on the structure, then fire them all with ${touch ? 'the <b>Fire</b> button' : '<b>F</b>'}. Each charge fired is one <b>stroke</b>.</li>
            <li>The hole is finished when the target is down. It must land on the <b>green</b> (the bright outline), or take +1.</li>
            <li>Damage a <b>protected</b> building (red box) and you are out of bounds: +2.</li>
            <li>Structures fail for real: cut what carries the load and the rest follows its centre of mass.</li>
            <li><b>Ram holes</b> (15 and 16): the works truck is a club. Every run that hits the target at ramming speed (18 km/h and up) is a stroke; the truck hits hardest from 27 km/h.</li>
          </ul>
          <h3>Clubs</h3>
          <ul>${CLUBS.map((c) => `<li><b>${c.key} ${c.name}</b>: ${c.blurb}</li>`).join('')}</ul>
        </div>
        <div>
          <h3>Controls</h3>
          ${touch ? `<table class="keys">
            <tr><td>Left thumb</td><td>Walk (push to the rim to run) or drive</td></tr>
            <tr><td>Drag on the right</td><td>Look</td></tr>
            <tr><td>Tap the structure</td><td>Place a charge there (within 7 m)</td></tr>
            <tr><td>Club bar</td><td>Tap a club to choose it</td></tr>
            <tr><td>Fire · Undo</td><td>Fire all charges · remove the last one</td></tr>
            <tr><td>Caddie · Load</td><td>Ask the caddie · read the load (X-ray)</td></tr>
            <tr><td>Hold Slow motion</td><td>While things are falling</td></tr>
            <tr><td>Get in · Brake</td><td>Vehicles</td></tr>
            <tr><td>Menu · Map · Card</td><td>Replay or pick up a hole is in Menu</td></tr>
          </table>
          <p>Hold the phone sideways.</p>` : `<table class="keys">
            <tr><td>Mouse</td><td>Look (click to capture)</td></tr>
            <tr><td>WASD, Shift, Space</td><td>Walk, run, jump / swim; Space climbs out of the water</td></tr>
            <tr><td>Left click</td><td>Place charge</td></tr>
            <tr><td>F</td><td>Fire all charges</td></tr>
            <tr><td>Hold Q</td><td>Slow motion while things are falling</td></tr>
            <tr><td>Z / right click</td><td>Remove last charge</td></tr>
            <tr><td>1–4, wheel</td><td>Choose club</td></tr>
            <tr><td>R</td><td>Read the load (load path X-ray)</td></tr>
            <tr><td>H</td><td>Ask the caddie</td></tr>
            <tr><td>E</td><td>Get in / out of a vehicle</td></tr>
            <tr><td>M / Tab</td><td>Map / scorecard</td></tr>
            <tr><td>T</td><td>Skip to the next tee</td></tr>
            <tr><td>Backspace / P</td><td>Replay hole / pick up</td></tr>
            <tr><td>Esc</td><td>Menu</td></tr>
          </table>`}
        </div>
      </div>
      <div class="btns"><button data-a="back" class="primary">Back</button></div>`);
  }

  intro(h: HoleSpec, best: number | null): void {
    this.showCard('intro', `
      <div class="holeno">Hole ${h.n}</div>
      <h2>${esc(h.name)}</h2>
      <div class="meta"><span>${esc(h.district)}</span><span>Par ${h.par}</span>${best !== null ? `<span>Best ${best}</span>` : ''}</div>
      <p>${esc(h.intro)}</p>
      <div class="facts">
        <div><b>Green</b>${esc(h.green.label)}</div>
        <div><b>Protect</b>${h.protect.map((p) => esc(p.name)).join(', ') || 'nothing nearby'}</div>
        <div><b>Down at</b>${Math.round(h.downAt * 100)}% standing</div>
      </div>
      <div class="btns"><button data-a="play" class="primary">Tee off <small>Enter</small></button></div>`);
  }

  result(h: HoleSpec, r: HoleResult, pickedUp: boolean, course: Course): void {
    const cls = pickedUp ? 'bad' : r.diff < 0 ? 'great' : r.diff === 0 ? 'good' : 'bad';
    const rows = [`<tr><td>${h.ram ? 'Strokes (charges and rams)' : 'Charges fired'}</td><td>${r.strokes}</td></tr>`]
      .concat(r.penalties.map((p) => `<tr class="pen"><td>${esc(p.reason)}</td><td>+${p.strokes}</td></tr>`));
    if (pickedUp) rows.push(`<tr class="pen"><td>Picked up: scored as par + 4</td><td></td></tr>`);
    const last = course.holeIdx + 1 >= course.island.holes.length;
    this.showCard('result', `
      <div class="holeno">Hole ${h.n} · ${esc(h.name)}</div>
      <div class="label ${cls}">${esc(r.label)}</div>
      <table class="tally">${rows.join('')}<tr class="tot"><td>Score</td><td>${r.total} <small>(par ${h.par})</small></td></tr></table>
      <div class="stats">${pickedUp ? '' : `Target ${Math.round((1 - r.standingFrac) * 100)}% down · ${Math.round(r.greenFrac * 100)}% on the green`}</div>
      ${this.cardTable(course)}
      <div class="btns">
        <button data-a="next" class="primary">${last ? 'Finish the round' : `Next hole <small>Enter</small>`}</button>
        <button data-a="retry">Replay this hole</button>
      </div>`);
  }

  finished(course: Course, frames?: { medianMs: number; p95Ms: number } | null, slowS = 0): void {
    const tp = course.toPar();
    const best = course.saved.bestTotal;
    const full = tp.played === course.island.holes.length;
    this.showCard('finished', `
      <div class="holeno">Round complete</div>
      <div class="label great">${full ? `${tp.total} · ${fmtToPar(tp.total - tp.par)}` : 'Partial round'}</div>
      <p>${full ? this.verdict(tp.total - tp.par) : 'Some holes were skipped, so this round does not count for a best score.'}</p>
      ${this.cardTable(course)}
      <div class="best">Round time <b>${fmtClock(course.roundTime)}</b> (pauses excluded${slowS >= 1 ? `; ${fmtClock(slowS)} of it in slow motion` : ''})</div>
      ${frames ? `<div class="best">Frame time in play: median <b>${frames.medianMs} ms</b>, 95% under <b>${frames.p95Ms} ms</b></div>` : ''}
      ${best !== null ? `<div class="best">Best round: <b>${best}</b> (${fmtToPar(best - course.coursePar)})</div>` : ''}
      <div class="btns">
        <button data-a="free" class="primary">Free play the island</button>
        <button data-a="start">Play again</button>
        <button data-a="roundcopy">Copy round</button>
        <button data-a="title">Title</button>
      </div>`);
  }

  private verdict(d: number): string {
    if (d <= -5) return 'The demolition board is speechless. Precise, efficient, not a single wasted gram.';
    if (d <= -1) return 'Under par. The island committee would like to know how you did the windmill.';
    if (d === 0) return 'Level par. Clean work, tidy greens, and the neighbours still have roofs.';
    if (d <= 4) return 'Over par, but the island is cleared. The caddie has some notes.';
    return 'A long day. Everything is down, most of it in roughly the right place.';
  }

  cardTable(course: Course): string {
    const hs = course.island.holes;
    const cell = (r: { total: number | null; par: number; pickedUp: boolean }) => {
      if (r.total === null) return '<td></td>';
      const d = r.total - r.par;
      const c = r.pickedUp ? 'pu' : d <= -2 ? 'eagle' : d === -1 ? 'birdie' : d === 0 ? 'par' : d === 1 ? 'bogey' : 'dbl';
      return `<td><span class="sc ${c}">${r.total}</span></td>`;
    };
    const tp = course.toPar();
    const sum = (xs: number[]) => xs.reduce((a, b) => a + b, 0);
    // a nine per table: Out, then In with the round total
    const nines: number[][] = [];
    for (let i = 0; i < hs.length; i += 9) nines.push(hs.slice(i, i + 9).map((_, k) => i + k));
    const names = nines.length > 1 ? ['Out', 'In'] : ['Tot'];
    return nines.map((ix, t) => {
      const last = t === nines.length - 1;
      const recs = ix.map((i) => course.records[i]);
      const played = recs.filter((r) => r.total !== null);
      const bests = ix.map((i) => course.saved.holeBest[i]);
      const time = sum(recs.map((r) => r.time));
      const tot = (a: string, b: string) => (names[t] === 'Tot' ? '' : a) + (last && names[t] !== 'Tot' ? b : '');
      return `<table class="scorecard nine">
      <tr><th>Hole</th>${ix.map((i) => `<th class="${i === course.holeIdx ? 'cur' : ''}">${hs[i].n}</th>`).join('')}<th class="sum">${names[t]}</th>${last && names[t] !== 'Tot' ? '<th class="sum">Tot</th>' : ''}</tr>
      <tr><td class="l">Par</td>${ix.map((i) => `<td>${hs[i].par}</td>`).join('')}${names[t] === 'Tot' ? `<td>${course.coursePar}</td>` : tot(`<td>${sum(ix.map((i) => hs[i].par))}</td>`, `<td>${course.coursePar}</td>`)}</tr>
      <tr><td class="l">Score</td>${recs.map(cell).join('')}${names[t] === 'Tot' ? `<td><b>${tp.played ? tp.total : ''}</b></td>` : tot(`<td><b>${played.length ? sum(played.map((r) => r.total!)) : ''}</b></td>`, `<td><b>${tp.played ? tp.total : ''}</b></td>`)}</tr>
      <tr><td class="l">Time</td>${recs.map((r) => `<td class="dim">${r.time >= 1 ? fmtClock(r.time) : ''}</td>`).join('')}${names[t] === 'Tot' ? `<td class="dim">${course.roundTime >= 1 ? fmtClock(course.roundTime) : ''}</td>` : tot(`<td class="dim">${time >= 1 ? fmtClock(time) : ''}</td>`, `<td class="dim">${course.roundTime >= 1 ? fmtClock(course.roundTime) : ''}</td>`)}</tr>
      <tr><td class="l">Best</td>${bests.map((b) => `<td class="dim">${b ?? ''}</td>`).join('')}${names[t] === 'Tot' ? `<td class="dim">${course.saved.bestTotal ?? ''}</td>` : tot(`<td class="dim">${bests.every((b) => b !== null && b !== undefined) ? sum(bests as number[]) : ''}</td>`, `<td class="dim">${course.saved.bestTotal ?? ''}</td>`)}</tr>
    </table>`;
    }).join('');
  }

  scorecard(course: Course): void {
    const tp = course.toPar();
    this.showCard('scorecard', `<h2>Scorecard</h2>${this.cardTable(course)}
      <div class="stats">${tp.played ? `${fmtToPar(tp.total - tp.par)} through ${tp.played}` : 'No holes finished yet'}</div>
      <div class="btns"><button data-a="close" class="primary">Close <small>Tab</small></button></div>`);
  }

  benchCard(r: Record<string, unknown>): void {
    const row = (k: string, v: unknown) => `<tr><td class="l">${esc(k)}</td><td>${esc(String(v))}</td></tr>`;
    this.showCard('bench', `
      <h2>Benchmark</h2>
      <p>A fixed 20-second flight over the harbour, the Works and Coral Strand, timed on this machine.</p>
      <table class="scorecard bench">
        ${row('Median frame', `${r.medianMs} ms (${r.medianFps} fps)`)}
        ${row('95th percentile', `${r.p95Ms} ms`)}
        ${row('Worst frame', `${r.worstMs} ms`)}
        ${row('Draw calls / triangles', `${r.meanDrawCalls} / ${Number(r.meanTriangles).toLocaleString()}`)}
        ${row('Quality', `${r.quality}, pixel ratio ${r.pixelRatio}, ${r.canvas}`)}
        ${row('GPU', r.gpu)}
      </table>
      <div class="btns"><button data-a="benchcopy">Copy result</button><button data-a="benchdone" class="primary">Done</button></div>`);
  }

  pause(course: Course, sens: number, vol: number, inCourse: boolean, qualityMode = -1, level = 0,
    sync?: { enabled: boolean; available: boolean; saved: number; error: string }): void {
    const qn = ['High', 'Medium', 'Low', 'Lowest'];
    const qopts = [`<option value="-1"${qualityMode === -1 ? ' selected' : ''}>Auto (now ${qn[level]})</option>`]
      .concat(qn.map((n, i) => `<option value="${i}"${qualityMode === i ? ' selected' : ''}>${n}</option>`)).join('');
    const holes = course.island.holes.map((h, i) => `<button data-a="goto" data-n="${i}" class="mini-b ${course.records[i].total !== null ? 'done' : ''}">${h.n}</button>`).join('');
    this.showCard('pause', `
      <h2>Paused</h2>
      <div class="btns col">
        <button data-a="resume" class="primary">Resume</button>
        ${inCourse && course.playing ? '<button data-a="retry">Replay this hole</button><button data-a="pickup">Pick up / skip hole (par + 4)</button>' : ''}
        ${inCourse ? '' : '<button data-a="start">Play the course</button>'}
        <button data-a="help">How to play</button>
        <button data-a="title">Quit to title</button>
      </div>
      ${inCourse && !course.playing ? `<div class="goto"><span>Go to tee:</span>${holes}</div>` : ''}
      <div class="sliders">
        <label>Look speed <input type="range" min="0.6" max="4" step="0.1" value="${(sens * 1000).toFixed(1)}" data-s="sens"></label>
        <label>Volume <input type="range" min="0" max="1" step="0.05" value="${vol}" data-s="vol"></label>
        <label>Quality <select data-s="quality">${qopts}</select></label>
      </div>
      ${sync && sync.available ? `<label class="sync"><input type="checkbox" data-s="sync"${sync.enabled ? ' checked' : ''}> Save round records to this artifact for Claude
        <small>Per-hole strokes and times, frame times and the GPU name; nothing else. ${sync.error ? 'Last save failed.' : sync.saved ? `Saved ${sync.saved} time${sync.saved === 1 ? '' : 's'} this session.` : 'Saved after each hole.'}</small></label>` : ''}
      <div class="foot"><button data-a="bench" class="linkish">Run the 20 s benchmark</button></div>`);
  }

}

export function showLoading(text: string, frac: number): void {
  let l = document.getElementById('loading');
  if (!l) { l = el('div', 'loading', document.body); l.id = 'loading'; }
  l.innerHTML = `<div class="logo">KEYSTONE ISLE</div><div class="bar"><i style="width:${Math.round(frac * 100)}%"></i></div><div class="lt">${esc(text)}</div>`;
}

/** m:ss */
export function fmtClock(s: number): string {
  const m = Math.floor(s / 60), r = Math.floor(s % 60);
  return `${m}:${r < 10 ? '0' : ''}${r}`;
}

export function clearLoading(): void { document.getElementById('loading')?.remove(); }
