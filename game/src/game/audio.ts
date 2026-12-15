// Procedural WebAudio: every sound is synthesised, nothing is loaded.
// Explosions arrive late with distance (343 m/s) and lose their top end.

export interface Listener { x: number; y: number; z: number; yaw: number }

export class Audio {
  ctx: AudioContext | null = null;
  private master!: GainNode;
  private sfx!: GainNode;
  private noise!: AudioBuffer;
  private engine: { osc: OscillatorNode; osc2: OscillatorNode; filter: BiquadFilterNode; gain: GainNode; kind: string } | null = null;
  private wind: GainNode | null = null;
  private surf: GainNode | null = null;
  private slowFilter: BiquadFilterNode | null = null;
  private slowNow = 1;
  listener: Listener = { x: 0, y: 0, z: 0, yaw: 0 };
  volume = 0.8;
  private debrisBudget = 0;
  muted = false;

  /** must be called from a user gesture */
  start(): void {
    if (this.ctx) { if (this.ctx.state === 'suspended') this.ctx.resume(); return; }
    const AC = window.AudioContext || (window as unknown as { webkitAudioContext: typeof AudioContext }).webkitAudioContext;
    if (!AC) return;
    const ctx = new AC();
    this.ctx = ctx;
    this.master = ctx.createGain();
    this.master.gain.value = this.volume;
    const comp = ctx.createDynamicsCompressor();
    comp.threshold.value = -14; comp.ratio.value = 4; comp.attack.value = 0.004; comp.release.value = 0.25;
    this.slowFilter = ctx.createBiquadFilter();
    this.slowFilter.type = 'lowpass'; this.slowFilter.frequency.value = 20000; this.slowFilter.Q.value = 0.5;
    this.master.connect(this.slowFilter).connect(comp).connect(ctx.destination);
    this.sfx = ctx.createGain();
    this.sfx.connect(this.master);
    const len = ctx.sampleRate * 2;
    this.noise = ctx.createBuffer(1, len, ctx.sampleRate);
    const d = this.noise.getChannelData(0);
    let b = 0;
    for (let i = 0; i < len; i++) { const w = Math.random() * 2 - 1; b = 0.97 * b + 0.03 * w; d[i] = w * 0.6 + b * 3; }
    this.ambience();
  }

  setVolume(v: number): void {
    this.volume = v;
    if (this.master) this.master.gain.value = this.muted ? 0 : v;
  }

  toggleMute(): void { this.muted = !this.muted; this.setVolume(this.volume); }

  private noiseSrc(rate = 1): AudioBufferSourceNode {
    const s = this.ctx!.createBufferSource();
    s.buffer = this.noise;
    s.loop = true;
    s.playbackRate.value = rate;
    return s;
  }

  /** gain, pan, delay and muffle for a world position */
  private spatial(x: number, y: number, z: number, ref = 12): { gain: number; pan: number; delay: number; cutoff: number } {
    const L = this.listener;
    const dx = x - L.x, dy = y - L.y, dz = z - L.z;
    const d = Math.hypot(dx, dy, dz);
    const gain = Math.min(1.4, ref / Math.max(ref * 0.35, d));
    // listener right vector for yaw (forward is -z at yaw 0)
    const rx = Math.cos(L.yaw), rz = -Math.sin(L.yaw);
    const pan = d > 0.5 ? Math.max(-0.85, Math.min(0.85, (dx * rx + dz * rz) / d)) : 0;
    return { gain, pan, delay: d / 343, cutoff: Math.max(500, 16000 / (1 + d / 35)) };
  }

  private out(pan: number): AudioNode {
    const p = this.ctx!.createStereoPanner();
    p.pan.value = pan;
    p.connect(this.sfx);
    return p;
  }

  explosion(x: number, y: number, z: number, r: number): void {
    const ctx = this.ctx; if (!ctx || this.muted) return;
    const s = this.spatial(x, y, z, 25 + r * 10);
    const t = ctx.currentTime + s.delay;
    const size = Math.min(1.6, r / 0.9);
    const o = this.out(s.pan);
    // crack + body: noise through a falling lowpass
    const n = this.noiseSrc(0.7 + Math.random() * 0.2);
    const f = ctx.createBiquadFilter();
    f.type = 'lowpass';
    f.frequency.setValueAtTime(Math.min(s.cutoff, 6000), t);
    f.frequency.exponentialRampToValueAtTime(140, t + 1.2 + size * 0.6);
    const g = ctx.createGain();
    g.gain.setValueAtTime(0, t);
    g.gain.linearRampToValueAtTime(0.9 * s.gain * (0.6 + size * 0.4), t + 0.008);
    g.gain.exponentialRampToValueAtTime(0.001, t + 1.6 + size);
    n.connect(f).connect(g).connect(o);
    n.start(t, Math.random()); n.stop(t + 3);
    // thump
    const osc = ctx.createOscillator();
    osc.type = 'sine';
    osc.frequency.setValueAtTime(95 - size * 20, t);
    osc.frequency.exponentialRampToValueAtTime(28, t + 0.7);
    const og = ctx.createGain();
    og.gain.setValueAtTime(0, t);
    og.gain.linearRampToValueAtTime(1.1 * s.gain, t + 0.01);
    og.gain.exponentialRampToValueAtTime(0.001, t + 0.9 + size * 0.3);
    osc.connect(og).connect(o);
    osc.start(t); osc.stop(t + 1.5);
    // distant echo off the island
    const e = this.noiseSrc(0.5);
    const ef = ctx.createBiquadFilter(); ef.type = 'lowpass'; ef.frequency.value = 400;
    const eg = ctx.createGain();
    eg.gain.setValueAtTime(0, t + 0.35); eg.gain.linearRampToValueAtTime(0.18 * s.gain, t + 0.45); eg.gain.exponentialRampToValueAtTime(0.001, t + 2.6);
    e.connect(ef).connect(eg).connect(o);
    e.start(t + 0.35, Math.random()); e.stop(t + 3);
  }

  /** debris hitting things: short filtered bursts, budgeted per frame */
  debris(x: number, y: number, z: number, speed: number, kind: string): void {
    const ctx = this.ctx; if (!ctx || this.muted || this.debrisBudget <= 0) return;
    this.debrisBudget--;
    const s = this.spatial(x, y, z, 10);
    if (s.gain < 0.05) return;
    const t = ctx.currentTime + s.delay + Math.random() * 0.02;
    const o = this.out(s.pan);
    const n = this.noiseSrc(kind === 'metal' ? 1.6 : kind === 'wood' ? 1.0 : 0.8);
    const f = ctx.createBiquadFilter();
    f.type = 'bandpass';
    f.frequency.value = Math.min(s.cutoff, kind === 'metal' ? 2400 : kind === 'wood' ? 900 : 500 + Math.random() * 300);
    f.Q.value = kind === 'metal' ? 6 : 1.2;
    const g = ctx.createGain();
    const v = Math.min(0.5, speed * 0.05) * s.gain;
    g.gain.setValueAtTime(v, t);
    g.gain.exponentialRampToValueAtTime(0.001, t + (kind === 'metal' ? 0.5 : 0.18));
    n.connect(f).connect(g).connect(o);
    n.start(t, Math.random()); n.stop(t + 0.6);
  }

  glass(x: number, y: number, z: number, count: number): void {
    const ctx = this.ctx; if (!ctx || this.muted) return;
    const s = this.spatial(x, y, z, 12);
    const t = ctx.currentTime + s.delay;
    const o = this.out(s.pan);
    const n = this.noiseSrc(2);
    const f = ctx.createBiquadFilter(); f.type = 'highpass'; f.frequency.value = 3000;
    const g = ctx.createGain();
    g.gain.setValueAtTime(0.35 * s.gain, t); g.gain.exponentialRampToValueAtTime(0.001, t + 0.35);
    n.connect(f).connect(g).connect(o);
    n.start(t, Math.random()); n.stop(t + 0.5);
    for (let i = 0; i < Math.min(6, 2 + count / 20); i++) {
      const osc = ctx.createOscillator();
      osc.type = 'triangle';
      osc.frequency.value = 2400 + Math.random() * 3200;
      const og = ctx.createGain();
      const tt = t + Math.random() * 0.25;
      og.gain.setValueAtTime(0.06 * s.gain, tt); og.gain.exponentialRampToValueAtTime(0.0005, tt + 0.3 + Math.random() * 0.3);
      osc.connect(og).connect(o);
      osc.start(tt); osc.stop(tt + 0.7);
    }
  }

  splash(x: number, y: number, z: number, speed: number): void {
    const ctx = this.ctx; if (!ctx || this.muted) return;
    const s = this.spatial(x, y, z, 14);
    const t = ctx.currentTime + s.delay;
    const o = this.out(s.pan);
    const n = this.noiseSrc(1);
    const f = ctx.createBiquadFilter(); f.type = 'bandpass'; f.Q.value = 0.8;
    f.frequency.setValueAtTime(1800, t); f.frequency.exponentialRampToValueAtTime(300, t + 0.6);
    const g = ctx.createGain();
    g.gain.setValueAtTime(Math.min(0.6, 0.1 + speed * 0.05) * s.gain, t); g.gain.exponentialRampToValueAtTime(0.001, t + 0.8);
    n.connect(f).connect(g).connect(o);
    n.start(t, Math.random()); n.stop(t + 1);
  }

  thud(speed: number): void {
    const ctx = this.ctx; if (!ctx || this.muted) return;
    const t = ctx.currentTime;
    const osc = ctx.createOscillator();
    osc.frequency.setValueAtTime(70, t); osc.frequency.exponentialRampToValueAtTime(35, t + 0.25);
    const g = ctx.createGain();
    g.gain.setValueAtTime(Math.min(0.7, speed * 0.07), t); g.gain.exponentialRampToValueAtTime(0.001, t + 0.3);
    osc.connect(g).connect(this.sfx);
    osc.start(t); osc.stop(t + 0.4);
    this.debrisBudget = Math.max(this.debrisBudget, 1);
    this.debris(this.listener.x, this.listener.y, this.listener.z, speed, 'metal');
  }

  /** short UI blips */
  ui(kind: 'place' | 'deny' | 'arm' | 'start' | 'click'): void {
    const ctx = this.ctx; if (!ctx || this.muted) return;
    const t = ctx.currentTime;
    const notes: Record<string, [number, number][]> = {
      place: [[880, 0]], deny: [[220, 0], [180, 0.08]], arm: [[660, 0], [880, 0.09], [1320, 0.18]], start: [[523, 0], [659, 0.1], [784, 0.2]], click: [[1200, 0]],
    };
    for (const [fq, dt] of notes[kind]) {
      const osc = ctx.createOscillator();
      osc.type = kind === 'deny' ? 'square' : 'triangle';
      osc.frequency.value = fq;
      const g = ctx.createGain();
      g.gain.setValueAtTime(0, t + dt); g.gain.linearRampToValueAtTime(kind === 'deny' ? 0.05 : 0.12, t + dt + 0.01); g.gain.exponentialRampToValueAtTime(0.001, t + dt + 0.18);
      osc.connect(g).connect(this.sfx);
      osc.start(t + dt); osc.stop(t + dt + 0.25);
    }
  }

  /** a little phrase for the hole result: lower is better */
  score(diff: number): void {
    const ctx = this.ctx; if (!ctx || this.muted) return;
    const t = ctx.currentTime + 0.1;
    const phrase: [number, number][] = diff <= -2 ? [[523, 0], [659, 0.12], [784, 0.24], [1047, 0.36], [1319, 0.52]]
      : diff === -1 ? [[523, 0], [659, 0.12], [784, 0.24], [1047, 0.4]]
      : diff === 0 ? [[523, 0], [659, 0.14], [784, 0.3]]
      : diff <= 2 ? [[392, 0], [349, 0.18]]
      : [[330, 0], [294, 0.2], [262, 0.42]];
    for (const [fq, dt] of phrase) {
      for (const [type, mul, vol] of [['triangle', 1, 0.16], ['sine', 2, 0.05]] as [OscillatorType, number, number][]) {
        const osc = ctx.createOscillator();
        osc.type = type; osc.frequency.value = fq * mul;
        const g = ctx.createGain();
        g.gain.setValueAtTime(0, t + dt); g.gain.linearRampToValueAtTime(vol, t + dt + 0.015); g.gain.exponentialRampToValueAtTime(0.001, t + dt + 0.5);
        osc.connect(g).connect(this.sfx);
        osc.start(t + dt); osc.stop(t + dt + 0.6);
      }
    }
  }

  /** continuous engine voice for the driven vehicle; null stops it */
  setEngine(kind: string | null, rev: number, load: number): void {
    const ctx = this.ctx; if (!ctx) return;
    if (!kind || this.muted) {
      if (this.engine) {
        const e = this.engine;
        e.gain.gain.setTargetAtTime(0, ctx.currentTime, 0.08);
        e.osc.stop(ctx.currentTime + 0.5); e.osc2.stop(ctx.currentTime + 0.5);
        this.engine = null;
      }
      return;
    }
    if (!this.engine || this.engine.kind !== kind) {
      this.setEngine(null, 0, 0);
      const osc = ctx.createOscillator(), osc2 = ctx.createOscillator();
      osc.type = 'sawtooth'; osc2.type = kind === 'buggy' ? 'triangle' : 'square';
      const filter = ctx.createBiquadFilter(); filter.type = 'lowpass'; filter.Q.value = 2;
      const gain = ctx.createGain(); gain.gain.value = 0;
      osc.connect(filter); osc2.connect(filter); filter.connect(gain).connect(this.sfx);
      osc.start(); osc2.start();
      this.engine = { osc, osc2, filter, gain, kind };
    }
    const e = this.engine;
    const base = kind === 'truck' ? 38 : kind === 'skiff' ? 60 : 85;
    const f = base * (1 + rev * 1.8);
    const now = ctx.currentTime;
    e.osc.frequency.setTargetAtTime(f, now, 0.06);
    e.osc2.frequency.setTargetAtTime(f * (kind === 'buggy' ? 2.01 : 0.5), now, 0.06);
    e.filter.frequency.setTargetAtTime(300 + rev * 900 + load * 700, now, 0.08);
    e.gain.gain.setTargetAtTime((kind === 'buggy' ? 0.05 : 0.08) * (0.5 + load * 0.5), now, 0.08);
  }

  /** a herring-gull-ish call: n nasal 'kyow' syllables from a world position */
  gull(x: number, y: number, z: number, n: number): void {
    const ctx = this.ctx; if (!ctx || this.muted) return;
    const s = this.spatial(x, y, z, 14);
    if (s.gain < 0.08) return;
    const o = this.out(s.pan);
    const f = ctx.createBiquadFilter(); f.type = 'bandpass'; f.frequency.value = Math.min(s.cutoff, 1900); f.Q.value = 1.4;
    const g = ctx.createGain(); g.gain.value = 0.11 * s.gain;
    f.connect(g).connect(o);
    const base = 780 + Math.random() * 160;
    let t = ctx.currentTime + s.delay + 0.02;
    for (let k = 0; k < n; k++) {
      const len = k === 0 ? 0.32 : 0.2 + Math.random() * 0.06;
      const osc = ctx.createOscillator(); osc.type = 'sawtooth';
      osc.frequency.setValueAtTime(base * 0.8, t);
      osc.frequency.exponentialRampToValueAtTime(base * (k === 0 ? 1.55 : 1.4), t + len * 0.3);
      osc.frequency.exponentialRampToValueAtTime(base * 0.95, t + len);
      const e = ctx.createGain();
      e.gain.setValueAtTime(0, t); e.gain.linearRampToValueAtTime(1, t + 0.025);
      e.gain.setValueAtTime(1, t + len * 0.55); e.gain.exponentialRampToValueAtTime(0.001, t + len);
      osc.connect(e).connect(f);
      osc.start(t); osc.stop(t + len + 0.02);
      t += len + 0.05 + Math.random() * 0.05;
    }
  }

  private ambience(): void {
    const ctx = this.ctx!;
    // wind: slow band-passed noise
    const w = this.noiseSrc(0.25);
    const wf = ctx.createBiquadFilter(); wf.type = 'bandpass'; wf.frequency.value = 420; wf.Q.value = 0.6;
    this.wind = ctx.createGain(); this.wind.gain.value = 0.035;
    const lfo = ctx.createOscillator(); lfo.frequency.value = 0.07;
    const lg = ctx.createGain(); lg.gain.value = 0.02;
    lfo.connect(lg).connect(this.wind.gain);
    w.connect(wf).connect(this.wind).connect(this.master);
    w.start(); lfo.start();
    // surf: low noise swelling every few seconds
    const s = this.noiseSrc(0.35);
    const sf = ctx.createBiquadFilter(); sf.type = 'lowpass'; sf.frequency.value = 700;
    this.surf = ctx.createGain(); this.surf.gain.value = 0.03;
    const sl = ctx.createOscillator(); sl.frequency.value = 0.13;
    const sg = ctx.createGain(); sg.gain.value = 0.025;
    sl.connect(sg).connect(this.surf.gain);
    s.connect(sf).connect(this.surf).connect(this.master);
    s.start(); sl.start();
  }

  /** slow motion (1 = normal): muffle the whole mix as time slows */
  setSlow(k: number): void {
    if (!this.ctx || !this.slowFilter || Math.abs(k - this.slowNow) < 0.01) return;
    this.slowNow = k;
    this.slowFilter.frequency.setTargetAtTime(k >= 0.999 ? 20000 : 700 + 19300 * Math.pow((k - 0.25) / 0.75, 2), this.ctx.currentTime, 0.05);
  }

  /** per frame: refill budgets, surf louder near the shore */
  tick(coastDist: number): void {
    this.debrisBudget = 5;
    if (this.surf && this.ctx) this.surf.gain.setTargetAtTime(0.012 + 0.04 * Math.max(0, 1 - Math.abs(coastDist) / 40), this.ctx.currentTime, 0.5);
  }
}
