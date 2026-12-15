// Keystone Isle: boot, modes and input routing.

import * as THREE from 'three';
import { generateIslandAsync, Island } from './game/island';
import { Game } from './game/game';
import { WorldRenderer } from './render/renderer';
import { CLUBS } from './game/clubs';
import { PlayLog } from './game/framelog';
import { TouchControls, isTouchDevice } from './game/touch';
import { RoundSync, roundId } from './game/roundsync';
import { Course, CourseUI } from './game/course';
import { UI, MapMarker, showLoading, clearLoading } from './game/ui';
import { Vehicles, Vehicle } from './game/vehicles';
import { Audio } from './game/audio';
import { LoadScan, computeLoad } from './game/loadscan';
import { MATERIALS } from './engine/materials';
import { coastDistance } from './game/island/plan';
import { caddieLines } from './game/caddie';
import { timedRound } from './game/bot';

const DT = 1 / 60;
const SETTINGS = 'keystone-isle-settings';
const nextFrame = () => new Promise<void>((r) => requestAnimationFrame(() => r()));

type Mode = 'title' | 'course' | 'free';

class App {
  mode: Mode = 'title';
  readonly ui: UI;
  readonly course: Course;
  readonly vehicles: Vehicles;
  /** the last ram, for tests */
  lastRam: { x: number; y: number; z: number; speed: number; kind: string; tag: number; strokesBefore: number } | null = null;
  readonly audio = new Audio();
  readonly scan = new LoadScan();
  private quietUnlock = false;
  private prevCard: string | null = null;
  private titleAngle = 0.6;
  private last = performance.now();
  private acc = 0;
  /** slow motion: hold Q while a shot is going off or debris is moving (display rate only; same physics steps) */
  private slow = 1;
  /** frame times, slow motion and quality during the current round, for Copy round */
  private playLog = new PlayLog();
  /** phones and tablets: on-screen stick, look drag, tap to place, buttons */
  readonly touch: TouchControls;
  private rotateHinted = false;
  /** round records to the artifact's database (in the Claude viewer only) */
  readonly sync = new RoundSync();
  private roundKey = '';
  private roundStartMs = 0;
  private roundStartIso = '';
  private lastPhase = '';
  private mapTimer = 0;
  frameMs = 0;

  constructor(readonly game: Game, readonly island: Island) {
    this.ui = new UI(island);
    const courseUI: CourseUI = {
      toast: (t, k) => this.ui.toast(t, k),
      intro: (h, b) => { this.unlockQuiet(); this.ui.intro(h, b); },
      result: (h, r, p) => { this.unlockQuiet(); this.scan.clear(); this.ui.result(h, r, p, this.course); },
      finished: () => { this.unlockQuiet(); this.ui.finished(this.course, this.playLog.all.stats(), this.playLog.slowS); },
      hideCards: () => this.ui.hideCards(),
    };
    this.course = new Course(game, island, courseUI);
    this.ui.course = this.course;
    this.course.sound = { score: (d) => this.audio.score(d), ui: (k) => this.audio.ui(k) };
    const r = game.renderer;
    const sp = island.districts.spawns;
    this.vehicles = new Vehicles(game.world, island.terrain, game.destruction, r.opaqueMat, r.glassMat,
      { buggy: sp.buggy.map((s, i) => [s[0], s[1], s[2], i === 0 ? -Math.PI / 2 : 0]), truck: sp.truck.map((s) => [s[0], s[1], s[2], Math.PI]), skiff: sp.skiff.map((s) => [s[0], s[1], s[2], Math.PI]) },
      {
        canRam: (tag, kind) => this.course.canRam(tag, kind),
        toast: (m, k) => this.ui.toast(m, k),
        thud: (s) => { this.audio.thud(s); this.game.shake = Math.max(this.game.shake, Math.min(0.5, s * 0.04)); },
        ram: (x, y, z, s, kind, tag) => { this.lastRam = { x, y, z, speed: s, kind, tag, strokesBefore: this.course.strokes }; this.game.shake = Math.max(this.game.shake, Math.min(0.7, s * 0.05)); this.course.onRam(x, y, z, s, kind); },
      });
    r.scene.add(this.vehicles.group, this.scan.group);
    game.leaveVehicle = () => this.exitVehicle();
    game.parkVehicle = (kind, x, z, yaw) => { this.vehicles.park(kind, x, z, yaw); };
    game.vehiclePos = () => { const v = this.vehicles.active; return v ? new THREE.Vector3(v.x, v.y, v.z) : null; };
    const phys = game.destruction.physics;
    game.player.extra = { overlapsBox: (a, b, c, d, e, f) => phys.overlapsBox(a, b, c, d, e, f) || this.vehicles.overlapsBox(a, b, c, d, e, f) };
    // sound and feel
    game.listeners.explosion = (x, y, z, rad) => {
      this.audio.explosion(x, y, z, rad);
      const d = r.camera.position.distanceTo(new THREE.Vector3(x, y, z));
      if (d < 40) this.ui.flashWhite(Math.min(0.35, 4 / Math.max(6, d)));
    };
    const ev = game.destruction.events;
    ev.impact = (e) => { this.audio.debris(e.x, e.y, e.z, e.speed, MATERIALS[e.wmat]?.sound ?? 'stone'); game.impactFeel(e); };
    ev.shatter = (x, y, z, n) => this.audio.glass(x, y, z, n);
    ev.splash = (x, y, z, s) => this.audio.splash(x, y, z, s);
    this.ui.onAction = (a, n) => this.action(a, n);
    this.touch = new TouchControls(game.input, document.getElementById('ui')!);
    this.touch.onFirstTouch = () => { this.audio.start(); this.enableTouch(); };
    this.touch.onAction = (a) => { if (a === 'pause' && this.mode !== 'title' && !this.ui.cardOpen) this.pause(); };
    // a finger anywhere (a card button included) switches to touch; so does a phone at load
    window.addEventListener('pointerdown', (e) => { if (e.pointerType === 'touch') this.enableTouch(); }, { capture: true });
    this.loadSettings();
    if (isTouchDevice()) this.enableTouch();
    // pointer lock and pause
    const canvas = game.canvas;
    canvas.addEventListener('mousedown', () => { this.audio.start(); });
    window.addEventListener('keydown', () => this.audio.start(), { once: true });
    document.addEventListener('pointerlockchange', () => {
      if (document.pointerLockElement) return;
      if (this.quietUnlock) { this.quietUnlock = false; return; }
      if (this.mode !== 'title' && !this.ui.cardOpen) this.pause();
    });
    this.toTitle();
  }

  private loadSettings(): void {
    try {
      const s = JSON.parse(localStorage.getItem(SETTINGS) || '{}');
      if (s.sens) this.game.sensitivity = s.sens;
      if (s.vol !== undefined) this.audio.setVolume(s.vol);
      if (typeof s.quality === 'number') this.setQualityMode(s.quality);
      if (s.sync === false) this.sync.enabled = false;
    } catch { /* ignore */ }
  }

  private saveSettings(): void {
    try { localStorage.setItem(SETTINGS, JSON.stringify({ sens: this.game.sensitivity, vol: this.audio.volume, quality: this.qualityMode, sync: this.sync.enabled })); } catch { /* ignore */ }
  }

  /** switch to touch controls; on first switch, start a phone at Low quality unless a level is fixed */
  enableTouch(): void {
    const inp = this.game.input;
    if (inp.touch) return;
    inp.touch = true;
    document.body.classList.add('touch');
    if (this.qualityMode === -1) this.game.renderer.setQuality(Math.max(this.game.renderer.quality, 2));
  }

  unlockQuiet(): void {
    if (this.game.input.locked) { this.quietUnlock = true; this.game.input.unlock(); }
  }

  // ---------------------------------------------------------------- modes

  toTitle(): void {
    if (this.mode === 'course') this.syncRound(); // a partial round still says how far it got
    this.mode = 'title';
    this.exitVehicle();
    this.course.phase = 'title';
    this.scan.clear();
    this.game.clearCharges();
    this.ui.showHud(false);
    this.ui.toggleBigMap(false);
    this.unlockQuiet();
    this.ui.title(this.course.saved.bestTotal, this.course.coursePar, this.course.saved.rounds);
  }

  private spawnAtClubhouse(): void {
    this.exitVehicle();
    const p = this.game.player;
    // on Harbour Street, the club buggy to the right and hole 1's light ahead
    p.x = 110; p.z = 145.5; p.y = this.course.surfaceAt(p.x, p.z) + 0.05;
    p.vx = p.vy = p.vz = 0;
    const [tx, tz] = this.island.holes[0].tee;
    p.yaw = Math.atan2(-(tx - p.x), -(tz - p.z)); p.pitch = 0.02;
  }

  pause(): void {
    this.prevCard = 'pause';
    const sy = this.sync;
    this.ui.pause(this.course, this.game.sensitivity, this.audio.volume, this.mode === 'course', this.qualityMode, this.game.renderer.quality,
      { enabled: sy.enabled, available: sy.available, saved: sy.saved, error: sy.lastError });
  }

  action(a: string, n?: number): void {
    this.audio.start();
    this.audio.ui('click');
    switch (a) {
      case 'start':
        this.playLog = new PlayLog();
        this.roundKey = roundId(); this.roundStartMs = performance.now(); this.roundStartIso = new Date().toISOString();
        this.mode = 'course';
        this.ui.hideCards();
        this.game.cine = null;
        this.spawnAtClubhouse();
        this.course.startCourse();
        this.ui.showHud(true);
        this.ui.toast('Hole 1 is down at the harbour. Follow the column of light.', 'info');
        break;
      case 'free':
        if (this.mode === 'title') this.spawnAtClubhouse();
        this.mode = 'free';
        this.course.startFree();
        this.game.cine = null;
        this.ui.showHud(true);
        this.ui.toast('Free play: anything goes. Esc for the menu.', 'info');
        break;
      case 'club': if (n !== undefined) this.game.clubIndex = n; break;
      case 'help': this.prevCard = this.ui.cardKind; this.ui.help(this.game.input.touch); break;
      case 'back':
        if (this.prevCard === 'pause') this.pause();
        else this.ui.title(this.course.saved.bestTotal, this.course.coursePar, this.course.saved.rounds);
        break;
      case 'play': this.course.play(); break;
      case 'next': this.course.next(); break;
      case 'retry': this.ui.hideCards(); this.scan.clear(); this.course.retry(); break;
      case 'pickup': this.ui.hideCards(); this.course.pickUp(); break;
      case 'close': case 'resume': this.ui.hideCards(); break;
      case 'title': this.toTitle(); break;
      case 'goto': this.ui.hideCards(); this.course.travelTo(n ?? 0, true); break;
      case 'sens': this.game.sensitivity = (n ?? 2.2) / 1000; this.saveSettings(); break;
      case 'vol': this.audio.setVolume(n ?? 0.8); this.saveSettings(); break;
      case 'quality': this.setQualityMode(n ?? -1); this.saveSettings(); break;
      case 'sync': this.sync.enabled = !!n; this.saveSettings(); if (this.sync.enabled) this.syncRound(); break;
      case 'bench': this.startBench(); break;
      case 'benchdone':
        if (this.mode === 'title') this.ui.title(this.course.saved.bestTotal, this.course.coursePar, this.course.saved.rounds);
        else this.ui.hideCards();
        break;
      case 'roundcopy': {
        const txt = JSON.stringify(this.roundRecord());
        try { navigator.clipboard.writeText(txt).then(() => this.ui.toast('Round copied.', 'info'), () => this.ui.toast('Copy was refused; the times are on the card.', 'info')); }
        catch { this.ui.toast('Copy was refused; the times are on the card.', 'info'); }
        break;
      }
      case 'benchcopy': {
        const txt = JSON.stringify(this.benchResult);
        try { navigator.clipboard.writeText(txt).then(() => this.ui.toast('Benchmark result copied.', 'info'), () => this.ui.toast('Copy was refused; the numbers are on the card.', 'info')); }
        catch { this.ui.toast('Copy was refused; the numbers are on the card.', 'info'); }
        break;
      }
    }
  }

  /** a playtest record: per-hole strokes and wall time, how the round ran
   *  here, and the last benchmark on this machine if one was run */
  roundRecord(): Record<string, unknown> {
    const c = this.course;
    let bench = this.benchResult;
    try { bench ??= JSON.parse(localStorage.getItem('keystone-isle-bench') || 'null'); } catch { /* storage unavailable */ }
    return {
      game: 'keystone-isle', id: this.roundKey, startedAt: this.roundStartIso, phase: c.phase,
      round: c.saved.rounds, par: c.coursePar, roundTime: +c.roundTime.toFixed(1),
      // wall time since Play the course, pauses and cards included
      elapsedS: this.roundStartMs ? +((performance.now() - this.roundStartMs) / 1000).toFixed(1) : null,
      device: { touch: this.game.input.touch, viewport: `${innerWidth}x${innerHeight}`, dpr: +devicePixelRatio.toFixed(2) },
      holes: c.records.map((r) => ({ n: r.n, par: r.par, total: r.total, strokes: r.strokes, penalties: r.penalties, pickedUp: r.pickedUp, time: +r.time.toFixed(1) })),
      play: this.playSummary(),
      bench,
    };
  }

  /** save this round's record so far (after each hole, at the end, on quitting) */
  private syncRound(): void {
    if (this.roundKey && this.sync.enabled) this.sync.save(this.roundKey, this.roundRecord());
  }

  /** how this round ran here: frame times in play (not a benchmark path), slow motion, quality */
  playSummary(): Record<string, unknown> {
    const L = this.playLog, r = this.game.renderer;
    const qs: Record<string, number> = {};
    for (const [k, v] of Object.entries(L.qualityS)) qs[k] = +v.toFixed(1);
    return {
      gpu: r.gpuName(), canvas: `${r.renderer.domElement.width}x${r.renderer.domElement.height}`, pixelRatio: +r.renderer.getPixelRatio().toFixed(2),
      frames: L.all.stats(), shotFrames: L.action.stats(), slowMotionS: +L.slowS.toFixed(1), qualityS: qs,
      holes: [...L.holes.entries()].sort((a, b) => a[0] - b[0]).map(([i, f]) => { const s = f.stats()!; return { n: i + 1, frames: s.frames, medianMs: s.medianMs, p95Ms: s.p95Ms, worstMs: s.worstMs }; }),
    };
  }

  // ------------------------------------------------------- render quality

  /** -1 = automatic, else a fixed WorldRenderer.QUALITY level */
  qualityMode = -1;
  private ftEma = 16.7;
  private qCool = 2;
  private sinceUp = 1e9;
  private fastT = 0;
  private qCeiling = 0;
  private slowRun = 0;

  setQualityMode(m: number): void {
    this.qualityMode = m;
    if (m >= 0) this.game.renderer.setQuality(m);
    else { this.qCeiling = 0; this.qCool = 2; }
  }

  /** automatic quality: step down when frames run long, probe back up when they sit at vsync;
   *  a step down soon after a probe up fixes the ceiling so it cannot oscillate */
  private autoQuality(wall: number): void {
    if (this.qualityMode !== -1) return;
    let ms = wall * 1000;
    if (ms <= 0) return;
    if (ms > 250) { // a tab switch or loading hitch, unless it keeps happening: then the device is slow
      if (++this.slowRun < 5) return;
      ms = 250;
    } else this.slowRun = 0;
    this.ftEma += (ms - this.ftEma) * 0.05;
    this.qCool -= wall; this.sinceUp += wall;
    const r = this.game.renderer;
    this.fastT = this.ftEma < 17.5 ? this.fastT + wall : 0;
    if (this.qCool > 0) return;
    if (this.ftEma > 24 && r.quality < WorldRenderer.QUALITY.length - 1) {
      r.setQuality(r.quality + 1);
      if (this.sinceUp < 15) this.qCeiling = r.quality;
      this.qCool = 3; this.ftEma = 16.7; this.fastT = 0;
    } else if (this.fastT > 10 && r.quality > this.qCeiling) {
      r.setQuality(r.quality - 1);
      this.qCool = 3; this.sinceUp = 0; this.fastT = 0;
    }
  }

  // ------------------------------------------------------------ benchmark

  private bench: { t: number; ms: number[]; calls: number; tris: number; n: number; hud: boolean } | null = null;
  benchResult: Record<string, unknown> | null = null;
  static readonly BENCH_S = 20;

  private startBench(): void {
    this.ui.hideCards();
    this.unlockQuiet();
    this.bench = { t: 0, ms: [], calls: 0, tris: 0, n: 0, hud: this.mode !== 'title' };
    this.ui.showHud(false);
  }

  /** camera along a fixed path over the districts: high orbit, Harbour Street, the Works, Coral Strand */
  private benchCamera(t: number): { pos: THREE.Vector3; look: THREE.Vector3 } {
    const seg = Math.min(3, Math.floor(t / 5)), u = Math.min(1, (t - seg * 5) / 5);
    const L = (a: number, b: number) => a + (b - a) * u;
    if (seg === 0) {
      const a = L(0.6, 1.4);
      return { pos: new THREE.Vector3(122 + Math.sin(a) * 140, 70, 106 + Math.cos(a) * 140), look: new THREE.Vector3(122, 10, 106) };
    }
    if (seg === 1) { const x = L(95, 170); return { pos: new THREE.Vector3(x, 15, 152), look: new THREE.Vector3(x + 20, 11, 149) }; }
    if (seg === 2) { const x = L(130, 175), z = L(80, 50); return { pos: new THREE.Vector3(x, 30, z), look: new THREE.Vector3(165, 12, 45) }; }
    const z = L(80, 135);
    return { pos: new THREE.Vector3(205, 14, z), look: new THREE.Vector3(185, 10, z + 10) };
  }

  private benchFrame(wall: number): void {
    const b = this.bench!;
    b.t += wall;
    const g = this.game;
    const c = this.benchCamera(b.t);
    g.cine = { pos: c.pos, look: c.look, t: 0, dur: 1 };
    g.renderer.camera.position.copy(c.pos);
    g.renderer.camera.lookAt(c.look);
    if (b.t > 0.75) { b.ms.push(wall * 1000); b.calls += g.renderer.stats.calls; b.tris += g.renderer.stats.triangles; b.n++; }
    if (b.t < App.BENCH_S) return;
    const ms = b.ms.slice().sort((x, y) => x - y);
    const q = (f: number) => ms[Math.min(ms.length - 1, Math.floor(f * ms.length))];
    const r = g.renderer;
    this.benchResult = {
      frames: ms.length, medianMs: +q(0.5).toFixed(1), p95Ms: +q(0.95).toFixed(1), worstMs: +ms[ms.length - 1].toFixed(1),
      medianFps: +(1000 / q(0.5)).toFixed(0), meanDrawCalls: Math.round(b.calls / Math.max(1, b.n)), meanTriangles: Math.round(b.tris / Math.max(1, b.n)),
      quality: WorldRenderer.QUALITY[r.quality].name, pixelRatio: +r.renderer.getPixelRatio().toFixed(2),
      canvas: `${r.renderer.domElement.width}x${r.renderer.domElement.height}`, gpu: r.gpuName(), date: new Date().toISOString().slice(0, 10),
    };
    try { localStorage.setItem('keystone-isle-bench', JSON.stringify(this.benchResult)); } catch { /* ignore */ }
    this.bench = null;
    g.cine = null;
    if (b.hud) this.ui.showHud(true);
    this.ui.benchCard(this.benchResult);
  }

  // -------------------------------------------------------------- vehicles

  private enterNearest(): boolean {
    const p = this.game.player;
    const v = this.vehicles.nearest(p.x, p.y, p.z);
    if (!v) return false;
    this.vehicles.enter(v);
    this.game.camMode = 'drive';
    this.ui.toast(`${v.spec.name}. W/S to drive, A/D to steer, E to get out.`, 'info');
    return true;
  }

  /** one fixed step of driving the occupied vehicle (the frame loop and the bot both use it) */
  driveTick(f: number, s: number, brake = false, mouseDX = 0): void {
    const v = this.vehicles.active;
    if (!v) return;
    this.vehicles.drive(DT, f, s, brake, mouseDX);
    const p = this.game.player;
    p.x = v.x; p.z = v.z; p.y = v.y + 0.3;
  }

  /** get into a vehicle (debug and bot) */
  enterVehicle(v: Vehicle): void {
    this.vehicles.enter(v);
    this.game.camMode = 'drive';
  }

  exitVehicle(): void {
    if (!this.vehicles.active) return;
    const spot = this.vehicles.exit();
    this.game.camMode = 'walk';
    this.game.follow = null;
    this.audio.setEngine(null, 0, 0);
    if (spot) {
      const p = this.game.player;
      p.x = spot.x; p.y = spot.y; p.z = spot.z; p.vx = p.vy = p.vz = 0;
    }
  }

  // ------------------------------------------------------------------ loop

  private keys(): void {
    const g = this.game, inp = g.input, ui = this.ui, c = this.course;
    if (ui.cardOpen) {
      if (inp.pressed('Enter') || inp.pressed('NumpadEnter')) {
        const map: Record<string, string> = { title: 'start', intro: 'play', result: 'next', finished: 'free', scorecard: 'close', help: 'back', pause: 'resume', bench: 'benchdone' };
        const a = map[ui.cardKind!];
        if (a) this.action(a);
      }
      if (inp.pressed('Tab') && ui.cardKind === 'scorecard') ui.hideCards();
      if (inp.pressed('Backspace') && ui.cardKind === 'result') this.action('retry');
      return;
    }
    if (inp.pressed('KeyM')) ui.toggleBigMap();
    if (inp.pressed('Tab') && this.mode === 'course') { this.unlockQuiet(); ui.scorecard(c); return; }
    if (inp.pressed('Escape') && ui.bigMapOpen) ui.toggleBigMap(false);
    if (inp.pressed('KeyE')) {
      if (this.vehicles.active) this.exitVehicle();
      else if (c.phase !== 'firing' && c.phase !== 'settle' && c.phase !== 'intro') this.enterNearest();
    }
    if (this.vehicles.active) return;
    const planning = c.phase === 'plan' || this.mode === 'free';
    if (planning) {
      for (let i = 0; i < CLUBS.length; i++) if (inp.pressed('Digit' + (i + 1))) g.clubIndex = i;
      if (inp.wheel) g.clubIndex = (g.clubIndex + (inp.wheel > 0 ? 1 : CLUBS.length - 1)) % CLUBS.length;
      if (inp.clicked(0)) {
        if (inp.touch) this.placeAtTap();
        else if (!inp.locked && !inp.lockFailed) inp.lock();
        else g.placeCharge();
      }
      if ((inp.clicked(2) && !inp.lockFailed) || inp.pressed('KeyZ')) g.removeLastCharge();
      if (inp.pressed('KeyF') && g.charges.length) { this.scan.clear(); g.fire(); }
    } else if (inp.clicked(0) && !inp.locked) inp.lock();
    if (c.phase === 'plan') {
      if (inp.pressed('KeyR')) this.toggleScan();
      if (inp.pressed('KeyH')) c.toggleCaddie();
      if (inp.pressed('Backspace')) { this.scan.clear(); c.retry(); }
      if (inp.pressed('KeyP')) { this.scan.clear(); c.pickUp(); }
    }
    if (c.phase === 'travel' && inp.pressed('KeyT')) { c.travelTo(c.holeIdx, true); ui.toast(`Skipped ahead to the tee of hole ${c.hole.n}.`, 'info'); }
  }

  /** touch: place a charge where the finger tapped, and say why when it cannot go there */
  private placeAtTap(): void {
    const g = this.game, inp = g.input, r = g.canvas.getBoundingClientRect();
    const nx = ((inp.tapX - r.left) / r.width) * 2 - 1, ny = -(((inp.tapY - r.top) / r.height) * 2 - 1);
    const c = g.placeChargeAtScreen(nx, ny);
    if (c === 'far') { this.ui.toast('Too far: walk within 7 m and tap the structure.', 'info'); this.audio.ui('deny'); }
    else if (!c) { this.ui.toast('Charges only go on this hole\'s structure and the ground around it.', 'info'); this.audio.ui('deny'); }
  }

  toggleScan(): void {
    if (this.scan.visible) { this.scan.clear(); return; }
    const c = this.course;
    const f = computeLoad(this.game.world, c.target, c.hole.targetTag);
    this.scan.show(f);
    this.ui.toast('Load scan: red members carry the most weight for their strength. Cut those and the rest follows.', 'info');
  }

  frame(now: number): void {
    const t0 = performance.now();
    const wall = Math.min(1, Math.max(0, (now - this.last) / 1000)); // real time, for the round clock
    const dt = Math.min(0.1, wall);
    this.last = now;
    const g = this.game, inp = g.input;
    if (this.mode === 'title') {
      this.titleAngle += dt * 0.05;
      const cx = 122, cz = 106, r = 150;
      g.cine = { pos: new THREE.Vector3(cx + Math.sin(this.titleAngle) * r, 72, cz + Math.cos(this.titleAngle) * r), look: new THREE.Vector3(cx, 10, cz), t: 0, dur: 1 };
      g.renderer.camera.position.copy(g.cine.pos);
      g.renderer.camera.lookAt(g.cine.look);
    }
    if (this.bench) this.benchFrame(wall);
    else this.autoQuality(wall);
    if (this.mode === 'course' && !this.bench && this.ui.cardKind !== 'pause' && this.ui.cardKind !== 'help') {
      this.course.clock(wall);
      const ph = this.course.phase;
      this.playLog.add(wall, this.course.holeIdx, ph === 'firing' || ph === 'settle', this.slow < 0.999, WorldRenderer.QUALITY[g.renderer.quality].name);
    }
    if (this.mode === 'course') {
      const ph = this.course.phase;
      if (ph !== this.lastPhase) { if (ph === 'result' || ph === 'finished') this.syncRound(); this.lastPhase = ph; }
    }
    const watchable = this.mode !== 'title' && !this.ui.cardOpen && !this.bench && (g.firing.length > 0 || g.destruction.physics.activeCount > 0);
    const want = watchable && inp.key('KeyQ') ? 0.25 : 1;
    this.slow += (want - this.slow) * Math.min(1, dt * 8);
    if (Math.abs(this.slow - want) < 0.005) this.slow = want;
    this.acc += dt * this.slow;
    g.timeScale = this.slow; // before stepping: steps record start poses for drawing between them
    let steps = 0;
    while (this.acc >= DT && steps < 4) {
      if (this.mode !== 'title') {
        this.keys();
        const c = this.course;
        const frozen = this.ui.cardOpen || this.ui.bigMapOpen || c.phase === 'intro' || c.phase === 'firing' || c.phase === 'settle' || c.phase === 'result' || c.phase === 'finished';
        if (this.vehicles.active && !frozen) {
          let f = (inp.key('KeyW') || inp.key('ArrowUp') ? 1 : 0) - (inp.key('KeyS') || inp.key('ArrowDown') ? 1 : 0);
          let s = (inp.key('KeyA') || inp.key('ArrowLeft') ? 1 : 0) - (inp.key('KeyD') || inp.key('ArrowRight') ? 1 : 0);
          if (inp.stick) { f = Math.max(-1, Math.min(1, f + inp.stick.y)); s = Math.max(-1, Math.min(1, s - inp.stick.x)); }
          this.driveTick(f, s, inp.key('Space'), inp.looking ? inp.mouseDX : 0);
        } else {
          this.vehicles.drive(DT, 0, 0, true, 0);
          if (!frozen && !this.vehicles.active) g.walkInput(DT);
          g.updateAim();
        }
      }
      g.step(DT);
      inp.endFrame();
      this.acc -= DT;
      steps++;
    }
    if (this.acc > DT * 4) this.acc = 0;
    g.renderLag = this.slow < 1 ? Math.min(1, (1 - this.slow) / 0.75) * Math.max(0, Math.min(DT, DT - this.acc)) : 0;
    this.audio.setSlow(this.slow);
    g.previewEnabled = (this.course.phase === 'plan' || this.mode === 'free') && !this.ui.cardOpen && !this.vehicles.active;
    // camera
    const v = this.vehicles.active;
    g.follow = v && !g.cine ? this.vehicles.followTarget() : null;
    g.updateCamera(dt);
    // audio
    const cam = g.renderer.camera;
    const dir = cam.getWorldDirection(new THREE.Vector3());
    this.audio.listener = { x: cam.position.x, y: cam.position.y, z: cam.position.z, yaw: Math.atan2(-dir.x, -dir.z) };
    this.audio.tick(coastDistance(cam.position.x, cam.position.z));
    if (v) this.audio.setEngine(v.kind, Math.min(1, Math.abs(v.speed) / v.spec.maxSpeed), Math.abs(v.throttle));
    // HUD
    if (this.mode !== 'title') this.hud(dt);
    g.render(dt);
    this.frameMs = performance.now() - t0;
  }

  private hud(dt: number): void {
    const g = this.game, c = this.course, p = g.player;
    const h = c.hole;
    const tee = c.teePos();
    const dx = tee.x - p.x, dz = tee.z - p.z;
    const ang = Math.atan2(dx, -dz);
    const bearing = ['N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW'][((Math.round(ang / (Math.PI / 4)) % 8) + 8) % 8];
    let prompt = '';
    if (!this.vehicles.active && !this.ui.cardOpen && c.phase !== 'firing' && c.phase !== 'settle') {
      const nv = this.vehicles.nearest(p.x, p.y, p.z);
      if (nv) prompt = `<b>E</b> ${nv.spec.name}`;
      else if (p.climbable) prompt = '<b>Space</b> climb out';
    }
    if (g.input.touch) {
      if (prompt) prompt = prompt.replace('<b>E</b>', '<b>Get in</b>').replace('<b>Space</b>', '<b>Jump</b> to');
      if (!this.ui.cardOpen && !this.vehicles.active && !(this.touch.looked && this.touch.walked)) prompt = prompt || 'Left thumb to walk · drag on the right to look';
    } else if (!g.input.locked && !this.ui.cardOpen && !this.vehicles.active) prompt = prompt || (g.input.lockFailed ? 'Hold the right mouse button to look around' : 'Click to look around');
    if (g.input.touch) {
      const moving = g.firing.length > 0 || g.destruction.physics.activeCount > 0;
      this.touch.update({
        hidden: this.mode === 'title' || this.ui.cardOpen || this.ui.bigMapOpen || !!this.bench,
        planning: c.phase === 'plan' || this.mode === 'free', plan: c.phase === 'plan', travel: c.phase === 'travel' && this.mode === 'course',
        driving: !!this.vehicles.active, charges: g.charges.length, nearVehicle: !!this.vehicles.nearest(p.x, p.y, p.z), moving: moving && (c.phase === 'firing' || c.phase === 'settle' || this.mode === 'free'),
        intro: c.phase === 'intro', course: this.mode === 'course',
      });
      // a phone held upright: say once per turn that sideways is better
      const portrait = innerHeight > innerWidth;
      if (portrait && !this.rotateHinted && this.mode !== 'title' && !this.ui.cardOpen) { this.ui.toast('Turn your phone sideways for the best view'); this.rotateHinted = true; }
      else if (!portrait) this.rotateHinted = false;
    }
    let pen = 0;
    for (const pr of c.prot) if (pr.out) pen += 2;
    this.ui.updateHud({
      phase: c.phase, hole: h, strokes: c.strokes, charges: g.charges.length, club: g.clubIndex, toPar: c.toPar(),
      standing: c.standingFrac, dist: Math.hypot(dx, dz), bearing, driving: this.vehicles.active?.spec.name ?? null,
      speed: this.vehicles.active?.speed ?? 0, prompt, free: this.mode === 'free', freeShots: c.freeShots, penalties: pen, scan: this.scan.visible, inReach: !!g.aim, touch: g.input.touch,
    });
    this.mapTimer -= dt;
    if (this.mapTimer <= 0) {
      this.mapTimer = 0.1;
      const markers: MapMarker[] = [];
      if (this.mode === 'course') {
        this.island.holes.forEach((hh, i) => {
          const done = c.records[i].total !== null;
          markers.push({ x: hh.marker[0], z: hh.marker[2], kind: i === c.holeIdx && !done ? 'next' : done ? 'done' : 'hole', label: String(hh.n) });
        });
      }
      for (const vv of this.vehicles.list) if (!vv.occupied) markers.push({ x: vv.x, z: vv.z, kind: 'vehicle' });
      const yaw = this.vehicles.active ? this.vehicles.active.yaw : p.yaw;
      markers.push({ x: p.x, z: p.z, kind: 'player', yaw });
      this.ui.updateMap(markers);
    }
  }
}

async function boot(): Promise<void> {
  showLoading('Raising the island', 0.02);
  await nextFrame();
  const island = await generateIslandAsync((label, f) => showLoading(label, f * 0.7));
  const canvas = document.getElementById('view') as HTMLCanvasElement;
  const game = new Game(canvas, island.world, island.terrain);
  game.setAmbient(island.chimneys);
  const total = island.world.dirty.size;
  game.renderer.camera.position.set(122 + Math.sin(0.6) * 150, 72, 106 + Math.cos(0.6) * 150);
  while (island.world.dirty.size) {
    game.renderer.updateChunks(45);
    showLoading('Meshing the island', 0.7 + 0.3 * (1 - island.world.dirty.size / total));
    await nextFrame();
  }
  const app = new App(game, island);
  if (game.ambient) game.ambient.onCall = (x, y, z, n) => app.audio.gull(x, y, z, n);
  clearLoading();
  const loop = (t: number) => { app.frame(t); requestAnimationFrame(loop); };
  requestAnimationFrame(loop);
  // debug and test hooks
  (window as unknown as Record<string, unknown>).__vx = {
    app, game, island, THREE, CLUBS,
    tp(x: number, y: number, z: number, yaw = 0, pitch = 0) { const p = game.player; p.x = x; p.y = y; p.z = z; p.yaw = yaw; p.pitch = pitch; },
    lookAt(x: number, y: number, z: number) {
      const p = game.player; const e = game.eye();
      const dx = x - e.x, dy = y - e.y, dz = z - e.z;
      p.yaw = Math.atan2(-dx, -dz); p.pitch = Math.atan2(dy, Math.hypot(dx, dz));
    },
    sim(n: number) { for (let i = 0; i < n; i++) { game.updateAim(); game.step(DT); } },
    place(club: number) { game.clubIndex = club; game.updateAim(); return !!game.placeCharge(); },
    charge(club: number, x: number, y: number, z: number) { const c = CLUBS[club]; return !!game.addCharge(x, y, z, 0, 1, 0, 0, 0, -1, c); },
    fire() { return game.fire().length; },
    key(code: string, down = true) { game.input.inject(code, down); },
    cam(px: number, py: number, pz: number, tx: number, ty: number, tz: number) { game.cine = { pos: new THREE.Vector3(px, py, pz), look: new THREE.Vector3(tx, ty, tz), t: 0, dur: 1 }; game.renderer.camera.position.set(px, py, pz); game.renderer.camera.lookAt(tx, ty, tz); },
    caddie(n: number) { return caddieLines(island.holes[n - 1], island.terrain); },
    /**
     * Drive the real truck at one ram of a hole's first caddie line: park it
     * `back` metres short along the line's direction, hold W through the real
     * vehicle controller, and report the contact and what the course made of it.
     */
    ramRun(n: number, k = 0, back = n === 15 ? 16 : 9, offset = 0) {
      const c = app.course, h = island.holes[n - 1];
      if (c.holeIdx !== n - 1 || (c.phase !== 'plan' && c.phase !== 'settle')) {
        if (app.mode !== 'course') app.action('start');
        if (c.playing) c.pickUp();
        c.travelTo(n - 1, true);
        let guard = 0;
        while (c.phase !== 'intro' && guard++ < 30) { game.updateAim(); game.step(DT); }
        c.play();
      }
      const q = caddieLines(h, island.terrain)[0].charges[k];
      const d = q.dir ?? [0, 0, -1];
      const rx = -d[2], rz = d[0]; // right of travel, for a lateral miss
      const tr = app.vehicles.park('truck', q.x - d[0] * back + rx * offset, q.z - d[2] * back + rz * offset, Math.atan2(-d[0], -d[2]), 0);
      if (!tr) return { error: 'no idle truck' };
      app.enterVehicle(tr);
      app.lastRam = null;
      const s0 = c.strokes;
      let t = 0, maxSp = 0;
      while (!app.lastRam && t < 10 && c.phase === 'plan') { app.driveTick(1, 0); game.step(DT); t += DT; maxSp = Math.max(maxSp, tr.speed); }
      const ram = app.lastRam as { x: number; y: number; z: number; speed: number; tag: number } | null;
      const at = { x: +tr.x.toFixed(2), y: +tr.y.toFixed(2), z: +tr.z.toFixed(2), speed: +tr.speed.toFixed(2) };
      let settle = 0;
      while ((c.phase === 'settle' || c.phase === 'firing') && settle++ < 2400) { app.driveTick(0, 0, true); game.step(DT); }
      app.exitVehicle();
      return { hole: n, k, t: +t.toFixed(2), maxSpeed: +maxSp.toFixed(2), truck: at, ram: ram && { x: +ram.x.toFixed(2), y: +ram.y.toFixed(2), z: +ram.z.toFixed(2), speed: +ram.speed.toFixed(2), tag: ram.tag }, aimed: [q.x, +q.y.toFixed(2), q.z], strokes: c.strokes - s0, phase: c.phase, standing: +(c.standingFrac * 100).toFixed(1), result: c.lastResult && { total: c.lastResult.total, label: c.lastResult.label, green: +(c.lastResult.greenFrac * 100).toFixed(1) } };
    },
    /** play the whole course with the caddie's first line, through the real state machine */
    autoplay(only?: number[]) {
      const c = app.course, out: unknown[] = [];
      if (app.mode !== 'course') app.action('start');
      for (let i = 0; i < island.holes.length; i++) {
        if (only && !only.includes(i + 1)) continue;
        c.travelTo(i, true);
        let guard = 0;
        while (c.phase !== 'intro' && guard++ < 30) { game.updateAim(); game.step(DT); }
        c.play();
        const line = caddieLines(island.holes[i], island.terrain)[0];
        const t0 = performance.now();
        const rams: unknown[] = [];
        let inRegion: boolean[] = [];
        if (line.charges.every((q) => q.club === 'ram')) {
          // ram lines are driven: the real truck, the real controller, one run per ram
          for (let k = 0; k < line.charges.length && c.phase === 'plan'; k++) rams.push((this as unknown as { ramRun(n: number, k: number): unknown }).ramRun(i + 1, k));
        } else {
          inRegion = line.charges.map((q) => c.canPlace(q.x, q.y, q.z));
          for (const q of line.charges) {
            const club = CLUBS.find((k) => k.id === q.club)!;
            const d = q.dir ?? [0, 0, -1];
            game.addCharge(q.x, q.y, q.z, 0, 1, 0, d[0], d[1], d[2], club);
          }
          game.fire();
        }
        guard = 0;
        while (c.phase !== 'result' && c.phase !== 'plan' && guard++ < 2400) game.step(DT);
        const leftInPlay = c.phase === 'plan';
        if (leftInPlay) c.pickUp();
        const r = c.lastResult;
        out.push({ hole: i + 1, notDown: leftInPlay, inRegion: inRegion.every(Boolean), rams: rams.length ? rams : undefined, strokes: c.strokes, total: r?.total, label: r?.label, green: r ? +(r.greenFrac * 100).toFixed(1) : null, pen: r?.penalties.map((p) => p.reason), wallMs: Math.round(performance.now() - t0) });
        if (c.phase === 'result') { app.ui.hideCards(); c.phase = 'result'; }
      }
      return out;
    },
    /** timed bot round: real controller, live state machine, game-time seconds (lower bound, no human time) */
    timedRound(sprint = true, from?: number, to?: number) {
      return timedRound(game, app.course, island, {
        sprint, from, to, start: () => { if (app.mode !== 'course') app.action('start'); },
        drive: { vehicles: app.vehicles, enter: (v) => app.enterVehicle(v), exit: () => app.exitVehicle(), tick: (f, s, b) => app.driveTick(f, s, b) },
      });
    },
    stats() { return { fps: Math.round(game.fpsSmoothed), frameMs: +app.frameMs.toFixed(1), bodies: game.destruction.physics.bodies.length, active: game.destruction.physics.activeCount, tris: game.renderer.stats.triangles, calls: game.renderer.stats.calls, ambient: game.ambient ? { chimneys: game.ambient.chimneyCount, smoking: game.ambient.smokingCount, puffs: game.ambient.puffCount, gullCalls: game.ambient.calls } : null, phase: app.course.phase, mode: app.mode, roundTime: +app.course.roundTime.toFixed(1) }; },
  };
}

boot();
