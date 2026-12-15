// Slow-motion check: node tools/scratch/slowmo-check.mjs <html> [w h]
// Plays hole 1's first caddie line through the real frame loop on two fresh
// pages, once at normal speed and once with Q held for the whole shot, and
// compares the state captured at the instant the course judges the shot
// (V1). The slow run also measures sim/real rate (V2) and how often a moving
// body's drawn position changes per frame (V3). Console errors: V4.
import { createRequire } from 'node:module';
const require = createRequire(import.meta.url);
const { chromium } = require(process.env.PLAYWRIGHT_PATH || '/opt/node-tools/node_modules/playwright');
const [,, file, w = '640', h = '360'] = process.argv;
const IDS = ['driver', 'iron', 'wedge', 'putter'];

async function run(slow) {
  const b = await chromium.launch();
  const p = await b.newPage({ viewport: { width: +w, height: +h } });
  const errs = [];
  p.on('pageerror', (e) => errs.push(String(e)));
  p.on('console', (m) => { if (m.type() === 'error') errs.push(m.text()); });
  await p.goto('file://' + file);
  await p.waitForFunction(() => window.__vx && window.__vx.app, null, { timeout: 120000 });
  await p.evaluate(() => {
    const vx = window.__vx, app = vx.app, game = app.game, c = app.course, isl = vx.island;
    const fnv = (bytes, hh = 2166136261) => { for (let i = 0; i < bytes.length; i++) { hh ^= bytes[i]; hh = Math.imul(hh, 16777619) >>> 0; } return hh; };
    window.__steps = 0; window.__fired = false;
    const st = game.step.bind(game);
    game.step = (dt) => { if (window.__fired) window.__steps++; st(dt); };
    const judge = c.judge.bind(c);
    c.judge = (pu) => {
      judge(pu);
      const s = game.world.snapshot(...isl.holes[0].region);
      const bodies = game.destruction.physics.bodies;
      const f = new Float64Array(bodies.length * 7);
      bodies.forEach((bd, i) => f.set([bd.px, bd.py, bd.pz, bd.qx, bd.qy, bd.qz, bd.qw], i * 7));
      const ch = game.destruction.chips;
      const r = c.lastResult;
      window.__cap = {
        stepsFireToJudge: window.__steps, regionMat: fnv(s.mat), regionTag: fnv(s.tag), nBodies: bodies.length,
        bodyPoseHash: fnv(new Uint8Array(f.buffer)), chips: ch.n, chipPosHash: fnv(new Uint8Array(ch.pos.buffer, 0, ch.n * 12)),
        result: r && { total: r.total, label: r.label, green: r.greenFrac, standing: r.standingFrac },
      };
    };
    app.action('start');
    c.travelTo(0, true);
  });
  await p.waitForFunction(() => window.__vx.app.course.phase === 'intro', null, { timeout: 30000 });
  const placed = await p.evaluate((ids) => {
    const vx = window.__vx, game = vx.app.game, c = vx.app.course;
    vx.app.ui.hideCards(); c.play();
    game.clearCharges();
    const line = vx.caddie(1)[0];
    for (const q of line.charges) {
      vx.charge(ids.indexOf(q.club), q.x, q.y, q.z);
      const ch = game.charges[game.charges.length - 1];
      const d = q.dir ?? [0, 0, -1];
      ch.dx = d[0]; ch.dy = d[1]; ch.dz = d[2];
    }
    return { phase: c.phase, clubs: line.charges.map((q) => q.club), charges: game.charges.length };
  }, IDS);
  if (slow) await p.evaluate(() => window.__vx.key('KeyQ', true));
  await p.evaluate(() => { window.__fired = true; window.__vx.fire(); });
  let rate = null, smooth = null;
  if (slow) {
    await p.waitForTimeout(1500);
    // V2: sim seconds per real second over 3 s
    rate = await p.evaluate(async () => {
      const g = window.__vx.app.game; const t0 = g.time, w0 = performance.now();
      await new Promise((r) => setTimeout(r, 3000));
      return { sim: g.time - t0, real: (performance.now() - w0) / 1000, phase: window.__vx.app.course.phase };
    });
    // V3: per rAF frame, did the fastest moving body's drawn position change, and did physics step?
    smooth = await p.evaluate(async () => {
      const g = window.__vx.app.game;
      const objs = g.bodies.objs;
      let best = null, sp = 0;
      for (const bd of g.destruction.physics.bodies) { const v = Math.hypot(bd.vx, bd.vy, bd.vz); if (!bd.sleeping && v > sp && objs.get(bd)) { sp = v; best = bd; } }
      if (!best) return { body: null };
      const o = objs.get(best).obj;
      let last = null, lastT = g.time, frames = 0, moved = 0, stepped = 0;
      const t0 = performance.now();
      await new Promise((res) => {
        const f = () => {
          const e = o.matrix.elements, cur = e[12] + ',' + e[13] + ',' + e[14];
          if (last !== null) { frames++; if (cur !== last) moved++; if (g.time !== lastT) stepped++; }
          last = cur; lastT = g.time;
          if (frames < 60 && !best.sleeping) requestAnimationFrame(f); else res();
        };
        requestAnimationFrame(f);
      });
      return { body: best.id, speed: +sp.toFixed(2), frames, moved, stepped, fps: +(frames / ((performance.now() - t0) / 1000)).toFixed(1) };
    });
  }
  await p.waitForFunction(() => window.__cap, null, { timeout: 240000 });
  if (slow) await p.evaluate(() => window.__vx.key('KeyQ', false));
  const cap = await p.evaluate(() => window.__cap);
  await b.close();
  return { slow, placed, cap, rate, smooth, errors: errs };
}

async function synthetic() {
  const b = await chromium.launch();
  const p = await b.newPage({ viewport: { width: +w, height: +h } });
  const errs = [];
  p.on('pageerror', (e) => errs.push(String(e)));
  p.on('console', (m) => { if (m.type() === 'error') errs.push(m.text()); });
  await p.goto('file://' + file);
  await p.waitForFunction(() => window.__vx && window.__vx.app, null, { timeout: 120000 });
  await p.evaluate(() => { const c = window.__vx.app.course; window.__vx.app.action('start'); c.travelTo(0, true); });
  await p.waitForFunction(() => window.__vx.app.course.phase === 'intro', null, { timeout: 30000 });
  await p.evaluate((ids) => {
    const vx = window.__vx, game = vx.app.game, c = vx.app.course;
    vx.app.ui.hideCards(); c.play(); game.clearCharges();
    for (const q of vx.caddie(1)[0].charges) {
      vx.charge(ids.indexOf(q.club), q.x, q.y, q.z);
      const ch = game.charges[game.charges.length - 1]; const d = q.dir ?? [0, 0, -1]; ch.dx = d[0]; ch.dy = d[1]; ch.dz = d[2];
    }
    window.requestAnimationFrame = () => 0; // stop the real loop; frames are driven below
  }, IDS);
  await p.waitForTimeout(500);
  const out = await p.evaluate(() => {
    const vx = window.__vx, app = vx.app, g = app.game, c = app.course;
    let T = performance.now() + 1000;
    const frame = (ms) => { T += ms; app.frame(T); };
    frame(1000 / 60); frame(1000 / 60);
    vx.key('KeyQ', true);
    g.fire();
    let steps = 0; const st = g.step.bind(g); g.step = (dt) => { steps++; st(dt); };
    for (let i = 0; i < 40; i++) frame(1000 / 60); // fire, ramp into slow motion
    const t0 = g.time;
    let last = null, lastT = g.time, moved = 0, stepped = 0, frames = 0, body = null, speed = 0, back = 0;
    const objs = g.bodies.objs;
    for (let i = 0; i < 120; i++) {
      if (!body || body.sleeping) { body = null; speed = 0; for (const bd of g.destruction.physics.bodies) { const v = Math.hypot(bd.vx, bd.vy, bd.vz); if (!bd.sleeping && v > speed && objs.get(bd)) { speed = v; body = bd; } } last = null; }
      frame(1000 / 60);
      if (!body) continue;
      const e = objs.get(body)?.obj.matrix.elements; if (!e) continue;
      const cur = e[12] + ',' + e[13] + ',' + e[14];
      if (last !== null) {
        frames++; if (cur !== last) moved++; if (g.time !== lastT) stepped++;
        const [lx, ly, lz] = last.split(',').map(Number);
        const dx = e[12] - lx, dy = e[13] - ly, dz = e[14] - lz, dl = Math.hypot(dx, dy, dz);
        window.__dl = (window.__dl || []); window.__dl.push(+dl.toFixed(4));
        if (dx * body.vx + dy * body.vy + dz * body.vz < -1e-9) back++;
      }
      last = cur; lastT = g.time;
    }
    const rate = (g.time - t0) / 2;
    const slow = app.slow;
    vx.key('KeyQ', false);
    let guard = 0;
    while (c.phase !== 'result' && guard++ < 3000) frame(4000 / 60);
    const dls = window.__dl.slice(0, 24);
    return { rate: +rate.toFixed(4), slowFactor: slow, frames, moved, stepped, back, perFrameMove: dls, steps, phase: c.phase, label: c.lastResult?.label, standing: c.lastResult?.standingFrac };
  });
  await b.close();
  return { out, errors: errs };
}

if (process.env.SYNTH) { const r = await synthetic(); console.log(JSON.stringify(r)); process.exit(0); }
const a = await run(false);
const s = await run(true);
console.log(JSON.stringify(a));
console.log(JSON.stringify(s));
const same = JSON.stringify(a.cap) === JSON.stringify(s.cap);
console.log('V1 identical at judge:', same);
if (s.rate) console.log('V2 rate:', (s.rate.sim / s.rate.real).toFixed(3), s.rate.phase);
if (s.smooth) console.log('V3 drawn-changed frames:', s.smooth.moved + '/' + s.smooth.frames, 'physics-stepped frames:', s.smooth.stepped + '/' + s.smooth.frames, 'fps', s.smooth.fps);
console.log('V4 errors:', a.errors.length + s.errors.length);
