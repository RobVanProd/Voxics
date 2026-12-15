// In-play frame-time record for playtests: a fixed-bin histogram, so a whole
// round costs a few KB and no allocation per frame. Bins are 0.5 ms wide
// below 100 ms and 5 ms wide from 100 ms to 1 s (the frame loop clamps a frame
// at 1 s). Quantiles are bin centres (within 0.25 ms below 100 ms, 2.5 ms
// above); the worst frame is exact.

export interface FrameStats { frames: number; medianMs: number; p95Ms: number; p99Ms: number; worstMs: number; meanMs: number }

export class FrameLog {
  private static readonly FINE = 200; // 0.5 ms bins to 100 ms
  private readonly bins = new Uint32Array(FrameLog.FINE + 181); // + 5 ms bins to 1000 ms, + one at or past 1 s

  private static bin(ms: number): number {
    if (ms < 100) return Math.max(0, Math.floor(ms * 2));
    return Math.min(FrameLog.FINE + 180, FrameLog.FINE + Math.floor((ms - 100) / 5));
  }

  private static centre(i: number): number {
    return i < FrameLog.FINE ? (i + 0.5) / 2 : 100 + (i - FrameLog.FINE + 0.5) * 5;
  }
  n = 0;
  private sum = 0;
  private max = 0;

  add(ms: number): void {
    this.bins[FrameLog.bin(ms)]++;
    this.n++; this.sum += ms;
    if (ms > this.max) this.max = ms;
  }

  private q(f: number): number {
    const k = Math.min(this.n - 1, Math.floor(f * this.n));
    let c = 0;
    for (let i = 0; i < this.bins.length; i++) { c += this.bins[i]; if (c > k) return Math.min(this.max, FrameLog.centre(i)); }
    return this.max;
  }

  stats(): FrameStats | null {
    if (!this.n) return null;
    const r = (x: number) => +x.toFixed(1);
    return { frames: this.n, medianMs: r(this.q(0.5)), p95Ms: r(this.q(0.95)), p99Ms: r(this.q(0.99)), worstMs: r(this.max), meanMs: r(this.sum / this.n) };
  }
}

/** everything a round records about how it ran on this machine */
export class PlayLog {
  readonly all = new FrameLog();
  /** frames while a shot goes off or settles: the heaviest part of the game */
  readonly action = new FrameLog();
  readonly holes = new Map<number, FrameLog>();
  /** real seconds spent in slow motion (they count toward the round time) */
  slowS = 0;
  /** real seconds at each render quality level */
  readonly qualityS: Record<string, number> = {};

  add(wallS: number, hole: number, action: boolean, slow: boolean, quality: string): void {
    const ms = wallS * 1000;
    this.all.add(ms);
    if (action) this.action.add(ms);
    let h = this.holes.get(hole);
    if (!h) { h = new FrameLog(); this.holes.set(hole, h); }
    h.add(ms);
    if (slow) this.slowS += wallS;
    this.qualityS[quality] = (this.qualityS[quality] ?? 0) + wallS;
  }
}
