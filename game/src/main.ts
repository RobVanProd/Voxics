// Keystone Isle: boot, modes and input routing.

import * as THREE from 'three';
import { generateIslandAsync, Island } from './game/island';
import { Game } from './game/game';
import { CLUBS } from './game/clubs';
import { Course, CourseUI } from './game/course';
import { UI, MapMarker, showLoading, clearLoading } from './game/ui';
import { Vehicles } from './game/vehicles';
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
  readonly audio = new Audio();
  readonly scan = new LoadScan();
  private quietUnlock = false;
  private prevCard: string | null = null;
  private titleAngle = 0.6;
  private last = performance.now();
  private acc = 0;
  private mapTimer = 0;
  frameMs = 0;

  constructor(readonly game: Game, readonly island: Island) {
    this.ui = new UI(island);
    const courseUI: CourseUI = {
      toast: (t, k) => this.ui.toast(t, k),
      intro: (h, b) => { this.unlockQuiet(); this.ui.intro(h, b); },
      result: (h, r, p) => { this.unlockQuiet(); this.scan.clear(); this.ui.result(h, r, p, this.course); },
      finished: () => { this.unlockQuiet(); this.ui.finished(this.course); },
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
        canRam: (tag) => this.mode === 'free' || !((tag >= 1 && tag <= 9) || tag >= 21),
        toast: (m, k) => this.ui.toast(m, k),
        thud: (s) => { this.audio.thud(s); this.game.shake = Math.max(this.game.shake, Math.min(0.5, s * 0.04)); },
        ram: (_x, _y, _z, s) => { this.game.shake = Math.max(this.game.shake, Math.min(0.7, s * 0.05)); },
      });
    r.scene.add(this.vehicles.group, this.scan.group);
    game.leaveVehicle = () => this.exitVehicle();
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
    ev.impact = (e) => this.audio.debris(e.x, e.y, e.z, e.speed, MATERIALS[e.wmat]?.sound ?? 'stone');
    ev.shatter = (x, y, z, n) => this.audio.glass(x, y, z, n);
    ev.splash = (x, y, z, s) => this.audio.splash(x, y, z, s);
    this.ui.onAction = (a, n) => this.action(a, n);
    this.loadSettings();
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
    } catch { /* ignore */ }
  }

  private saveSettings(): void {
    try { localStorage.setItem(SETTINGS, JSON.stringify({ sens: this.game.sensitivity, vol: this.audio.volume })); } catch { /* ignore */ }
  }

  unlockQuiet(): void {
    if (this.game.input.locked) { this.quietUnlock = true; this.game.input.unlock(); }
  }

  // ---------------------------------------------------------------- modes

  toTitle(): void {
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

  private pause(): void {
    this.prevCard = 'pause';
    this.ui.pause(this.course, this.game.sensitivity, this.audio.volume, this.mode === 'course');
  }

  action(a: string, n?: number): void {
    this.audio.start();
    this.audio.ui('click');
    switch (a) {
      case 'start':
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
      case 'help': this.prevCard = this.ui.cardKind; this.ui.help(); break;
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
    }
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
        const map: Record<string, string> = { title: 'start', intro: 'play', result: 'next', finished: 'free', scorecard: 'close', help: 'back', pause: 'resume' };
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
      if (inp.clicked(0)) { if (!inp.locked && !inp.lockFailed) inp.lock(); else g.placeCharge(); }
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
    if (this.mode === 'course' && this.ui.cardKind !== 'pause' && this.ui.cardKind !== 'help') this.course.clock(wall);
    this.acc += dt;
    let steps = 0;
    while (this.acc >= DT && steps < 4) {
      if (this.mode !== 'title') {
        this.keys();
        const c = this.course;
        const frozen = this.ui.cardOpen || this.ui.bigMapOpen || c.phase === 'intro' || c.phase === 'firing' || c.phase === 'settle' || c.phase === 'result' || c.phase === 'finished';
        if (this.vehicles.active && !frozen) {
          const f = (inp.key('KeyW') || inp.key('ArrowUp') ? 1 : 0) - (inp.key('KeyS') || inp.key('ArrowDown') ? 1 : 0);
          const s = (inp.key('KeyA') || inp.key('ArrowLeft') ? 1 : 0) - (inp.key('KeyD') || inp.key('ArrowRight') ? 1 : 0);
          this.vehicles.drive(DT, f, s, inp.key('Space'), inp.looking ? inp.mouseDX : 0);
          const v = this.vehicles.active;
          g.player.x = v.x; g.player.z = v.z; g.player.y = v.y + 0.3;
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
    if (!g.input.locked && !this.ui.cardOpen && !this.vehicles.active) prompt = prompt || (g.input.lockFailed ? 'Hold the right mouse button to look around' : 'Click to look around');
    let pen = 0;
    for (const pr of c.prot) if (pr.out) pen += 2;
    this.ui.updateHud({
      phase: c.phase, hole: h, strokes: c.strokes, charges: g.charges.length, club: g.clubIndex, toPar: c.toPar(),
      standing: c.standingFrac, dist: Math.hypot(dx, dz), bearing, driving: this.vehicles.active?.spec.name ?? null,
      speed: this.vehicles.active?.speed ?? 0, prompt, free: this.mode === 'free', freeShots: c.freeShots, penalties: pen, scan: this.scan.visible, inReach: !!g.aim,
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
  const total = island.world.dirty.size;
  game.renderer.camera.position.set(122 + Math.sin(0.6) * 150, 72, 106 + Math.cos(0.6) * 150);
  while (island.world.dirty.size) {
    game.renderer.updateChunks(45);
    showLoading('Meshing the island', 0.7 + 0.3 * (1 - island.world.dirty.size / total));
    await nextFrame();
  }
  const app = new App(game, island);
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
        const inRegion = line.charges.map((q) => c.canPlace(q.x, q.y, q.z));
        for (const q of line.charges) {
          const club = CLUBS.find((k) => k.id === q.club)!;
          const d = q.dir ?? [0, 0, -1];
          game.addCharge(q.x, q.y, q.z, 0, 1, 0, d[0], d[1], d[2], club);
        }
        game.fire();
        const t0 = performance.now();
        guard = 0;
        while (c.phase !== 'result' && c.phase !== 'plan' && guard++ < 2400) game.step(DT);
        const leftInPlay = c.phase === 'plan';
        if (leftInPlay) c.pickUp();
        const r = c.lastResult;
        out.push({ hole: i + 1, notDown: leftInPlay, inRegion: inRegion.every(Boolean), strokes: c.strokes, total: r?.total, label: r?.label, green: r ? +(r.greenFrac * 100).toFixed(1) : null, pen: r?.penalties.map((p) => p.reason), wallMs: Math.round(performance.now() - t0) });
        if (c.phase === 'result') { app.ui.hideCards(); c.phase = 'result'; }
      }
      return out;
    },
    /** timed bot round: real controller, live state machine, game-time seconds (lower bound, no human time) */
    timedRound(sprint = true) { return timedRound(game, app.course, island, { sprint, start: () => { if (app.mode !== 'course') app.action('start'); } }); },
    stats() { return { fps: Math.round(game.fpsSmoothed), frameMs: +app.frameMs.toFixed(1), bodies: game.destruction.physics.bodies.length, active: game.destruction.physics.activeCount, tris: game.renderer.stats.triangles, phase: app.course.phase, mode: app.mode, roundTime: +app.course.roundTime.toFixed(1) }; },
  };
}

boot();
