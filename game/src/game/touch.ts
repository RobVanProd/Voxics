// Touch controls for phones and tablets. They feed the same Input the
// keyboard and mouse do (an analog stick, look deltas, taps and key presses),
// so the game logic does not know which one it is reading.
//
//   left 42% of the screen   a floating thumbstick: walk, or drive
//   the rest                 drag to look; a short tap places a charge there
//   buttons                  bottom right, shown only when they apply

import { Input } from '../engine/input';

/** what the game is doing this frame, for which buttons to show */
export interface TouchView {
  hidden: boolean;      // title screen, a card, the big map, a benchmark
  planning: boolean;    // placing charges (a hole's plan phase, or free play)
  plan: boolean;        // a hole's plan phase (caddie and load scan)
  travel: boolean;      // on the way to a tee
  driving: boolean;
  charges: number;
  nearVehicle: boolean;
  moving: boolean;      // a shot is going off or debris is moving
  intro: boolean;
  course: boolean;      // playing the course (the scorecard exists)
}

interface Btn { el: HTMLButtonElement; show: (v: TouchView) => boolean; label?: (v: TouchView) => string }

export class TouchControls {
  readonly root: HTMLDivElement;
  private readonly zone: HTMLDivElement;
  private readonly base: HTMLDivElement;
  private readonly knob: HTMLDivElement;
  private readonly ghost: HTMLDivElement;
  private readonly btns: Btn[] = [];
  private readonly top: HTMLDivElement;
  private layoutTick = 0;
  private lastTop = -1;
  private lastHudB = -1;
  private stickId = -1;
  private sx = 0; private sy = 0;
  private lookId = -1;
  private lx = 0; private ly = 0; private lt = 0; private moved = 0;
  /** the player has looked and walked at least once (the coaching prompt goes away) */
  looked = false;
  walked = false;
  static readonly R = 52;
  /** look gain: drag pixels to mouse pixels */
  gain = 1.6;
  onFirstTouch: () => void = () => {};
  onAction: (a: string) => void = () => {};

  constructor(private readonly input: Input, before: HTMLElement) {
    const el = <K extends keyof HTMLElementTagNameMap>(tag: K, cls: string, parent: HTMLElement, html = ''): HTMLElementTagNameMap[K] => {
      const e = document.createElement(tag); e.className = cls; e.innerHTML = html; parent.appendChild(e); return e;
    };
    this.root = document.createElement('div');
    this.root.className = 'touch-layer hidden';
    before.parentElement!.insertBefore(this.root, before); // under #ui, so cards and the club bar sit on top
    this.zone = el('div', 't-zone', this.root);
    this.ghost = el('div', 't-base t-ghost', this.root, '<div class="t-knob"></div>');
    this.base = el('div', 't-base', this.root);
    this.knob = el('div', 't-knob', this.base);
    const top = el('div', 't-top', this.root);
    this.top = top;
    const pad = el('div', 't-pad', this.root);
    const add = (parent: HTMLElement, cls: string, text: string, press: { code?: string; act?: string }, show: Btn['show'], label?: Btn['label']): void => {
      const b = el('button', 't-btn ' + cls, parent, text);
      b.hidden = true;
      const down = (e: PointerEvent): void => {
        e.preventDefault(); e.stopPropagation();
        this.onFirstTouch();
        b.classList.add('down');
        try { b.setPointerCapture(e.pointerId); } catch { /* not all browsers */ }
        if (press.code) this.input.inject(press.code, true);
        if (press.act) this.onAction(press.act);
      };
      const up = (e: PointerEvent): void => {
        e.preventDefault(); e.stopPropagation();
        if (!b.classList.contains('down')) return;
        b.classList.remove('down');
        if (press.code) this.input.inject(press.code, false);
      };
      b.addEventListener('pointerdown', down);
      b.addEventListener('pointerup', up);
      b.addEventListener('pointercancel', up);
      b.addEventListener('contextmenu', (e) => e.preventDefault());
      this.btns.push({ el: b, show, label });
    };
    // top left, under the hole panel
    add(top, 'small', 'Menu', { act: 'pause' }, () => true);
    add(top, 'small', 'Map', { code: 'KeyM' }, () => true);
    add(top, 'small', 'Card', { code: 'Tab' }, (v) => v.course);
    // bottom right: the first one shown sits in the corner, the rest stack above it and wrap left
    add(pad, 'big fire', 'Fire', { code: 'KeyF' }, (v) => v.planning && !v.driving && v.charges > 0 && !v.moving);
    add(pad, 'big slow', 'Slow<br>motion', { code: 'KeyQ' }, (v) => v.moving);
    add(pad, 'big brake', 'Brake', { code: 'Space' }, (v) => v.driving && !v.moving);
    add(pad, '', 'Undo', { code: 'KeyZ' }, (v) => v.planning && !v.driving && v.charges > 0 && !v.moving);
    add(pad, '', 'Caddie', { code: 'KeyH' }, (v) => v.plan && !v.driving && !v.moving);
    add(pad, '', 'Load', { code: 'KeyR' }, (v) => v.plan && !v.driving && !v.moving);
    add(pad, '', 'Get in', { code: 'KeyE' }, (v) => (v.driving || v.nearVehicle) && !v.moving && !v.intro, (v) => v.driving ? 'Get out' : 'Get in');
    add(pad, '', 'Jump', { code: 'Space' }, (v) => !v.driving && !v.moving);
    add(pad, '', 'Skip to tee', { code: 'KeyT' }, (v) => v.travel && !v.driving);

    this.zone.addEventListener('pointerdown', (e) => this.down(e));
    this.zone.addEventListener('pointermove', (e) => this.move(e));
    this.zone.addEventListener('pointerup', (e) => this.up(e));
    this.zone.addEventListener('pointercancel', (e) => this.up(e, true));
    this.zone.addEventListener('contextmenu', (e) => e.preventDefault());
  }

  private down(e: PointerEvent): void {
    e.preventDefault();
    this.onFirstTouch();
    try { this.zone.setPointerCapture(e.pointerId); } catch { /* not all browsers */ }
    if (e.clientX < window.innerWidth * 0.42 && this.stickId < 0) {
      this.stickId = e.pointerId;
      this.sx = e.clientX; this.sy = e.clientY;
      this.base.style.left = this.sx + 'px'; this.base.style.top = this.sy + 'px';
      this.base.style.display = 'block';
      this.knob.style.transform = '';
      this.input.stick = { x: 0, y: 0 };
    } else if (this.lookId < 0) {
      this.lookId = e.pointerId;
      this.lx = e.clientX; this.ly = e.clientY; this.lt = e.timeStamp; this.moved = 0;
      this.input.touchLooking = true;
    }
  }

  private move(e: PointerEvent): void {
    if (e.pointerId === this.stickId) {
      let dx = e.clientX - this.sx, dy = e.clientY - this.sy;
      const l = Math.hypot(dx, dy), R = TouchControls.R;
      if (l > R) { dx *= R / l; dy *= R / l; }
      this.knob.style.transform = `translate(${dx}px, ${dy}px)`;
      // a small dead zone, then linear to the rim
      const m = Math.min(1, l / R), k = m < 0.12 ? 0 : (m - 0.12) / 0.88 / Math.max(1e-6, m);
      this.input.stick = { x: (dx / R) * k, y: (-dy / R) * k };
      if (k > 0) this.walked = true;
    } else if (e.pointerId === this.lookId) {
      const dx = e.clientX - this.lx, dy = e.clientY - this.ly;
      this.lx = e.clientX; this.ly = e.clientY;
      this.moved += Math.abs(dx) + Math.abs(dy);
      if (this.moved > 10) { this.input.look(dx * this.gain, dy * this.gain); this.looked = true; }
    }
  }

  private up(e: PointerEvent, cancel = false): void {
    if (e.pointerId === this.stickId) {
      this.stickId = -1;
      this.input.stick = null;
      this.base.style.display = 'none';
    } else if (e.pointerId === this.lookId) {
      this.lookId = -1;
      this.input.touchLooking = false;
      // event timestamps, not handler times: a slow frame between finger down and up must not eat the tap
      if (!cancel && this.moved <= 10 && e.timeStamp - this.lt < 400) this.input.tap(e.clientX, e.clientY);
    }
  }

  /** per frame: show the layer and the buttons that apply */
  update(v: TouchView): void {
    this.root.classList.toggle('hidden', v.hidden);
    if (v.hidden) { this.release(); return; }
    this.ghost.style.display = this.stickId < 0 && !this.walked ? 'block' : 'none';
    for (const b of this.btns) {
      const on = b.show(v);
      if (b.el.hidden === on) b.el.hidden = !on;
      if (on && b.label) { const t = b.label(v); if (b.el.textContent !== t) b.el.textContent = t; }
    }
    if (this.layoutTick++ % 10 === 0) this.layoutHud();
  }

  /** the Menu row sits under the hole panel, whose height changes with its text;
   * --hud-b is the bottom of the top-corner HUD, for portrait layouts below it */
  private layoutHud(): void {
    const bottom = (sel: string): number => {
      const e = document.querySelector(sel) as HTMLElement | null;
      return e && e.offsetParent ? e.getBoundingClientRect().bottom : 0;
    };
    const pb = bottom('.hole-panel');
    const top = Math.round((pb || 56) + 6);
    if (top !== this.lastTop) { this.top.style.top = top + 'px'; this.lastTop = top; }
    const hb = Math.round(Math.max(pb, this.top.getBoundingClientRect().bottom, bottom('.mini-wrap')));
    if (hb !== this.lastHudB) { document.documentElement.style.setProperty('--hud-b', hb + 'px'); this.lastHudB = hb; }
  }

  /** drop every held input (a card opened under a finger) */
  private release(): void {
    if (this.stickId >= 0) { this.stickId = -1; this.input.stick = null; this.base.style.display = 'none'; }
    if (this.lookId >= 0) { this.lookId = -1; this.input.touchLooking = false; }
    for (const b of this.btns) if (b.el.classList.contains('down')) b.el.dispatchEvent(new PointerEvent('pointercancel'));
  }
}

/** a phone or tablet: the primary pointer is coarse, or it has touch and no fine pointer */
export function isTouchDevice(): boolean {
  const mm = (q: string): boolean => typeof matchMedia === 'function' && matchMedia(q).matches;
  return mm('(pointer: coarse)') || ((navigator.maxTouchPoints ?? 0) > 0 && !mm('(pointer: fine)'));
}
