// Touch-control check on an emulated phone: node tools/scratch/touch-check.mjs <html> <outdir> [device]
// Drives real touch events (CDP Input.dispatchTouchEvent, so the page sees
// pointer events from a finger) and checks the game's own state:
//   T1 stick forward 1.5 s moves the player > 3 m
//   T2 a look drag on the right changes yaw
//   T3 a 60 ms tap (explicit event times) on the projected screen point of a caddie charge spot places a charge within 0.75 m of it
//   T4 a tap on a club selects it
//   T5 the Fire button fires; holding Slow motion slows time (app.slow < 0.5)
//   T6 Menu opens the pause card; Map toggles the big map
//   T7 no console errors
//   T8 the result card's primary button is fully on screen without scrolling, and tapping it moves on
//   L1 no two visible HUD boxes overlap (> 4 px^2) at the travel, placed and slow-motion shots
import { createRequire } from 'node:module';
import { mkdirSync } from 'node:fs';
const require = createRequire(import.meta.url);
const { chromium, devices } = require(process.env.PLAYWRIGHT_PATH || '/opt/node-tools/node_modules/playwright');
const [,, file, out, dev = 'iPhone 13 landscape'] = process.argv;
mkdirSync(out, { recursive: true });
const b = await chromium.launch();
const ctx = await b.newContext({ ...devices[dev] });
const p = await ctx.newPage();
const errs = [];
p.on('pageerror', (e) => errs.push(String(e)));
p.on('console', (m) => { if (m.type() === 'error') errs.push(m.text()); });
const cdp = await ctx.newCDPSession(p);
// each CDP call blocks for a whole (slow, software-GL) frame, so taps carry explicit event times:
// a tap is a 60 ms finger press however long the page takes to handle it
const touch = (type, pts, ts) => cdp.send('Input.dispatchTouchEvent', { type, ...(ts ? { timestamp: ts } : {}), touchPoints: pts.map(([x, y, id]) => ({ x, y, id, radiusX: 4, radiusY: 4, force: 1 })) });
async function tapAt(x, y, id) { const t0 = Date.now() / 1000; await touch('touchStart', [[x, y, id]], t0); await touch('touchEnd', [], t0 + 0.06); }
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function drag(id, x0, y0, x1, y1, ms, steps = 12, hold = 0) {
  await touch('touchStart', [[x0, y0, id]]);
  for (let i = 1; i <= steps; i++) { await touch('touchMove', [[x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps, id]]); await sleep(ms / steps); }
  if (hold) await sleep(hold);
  await touch('touchEnd', []);
}
async function tapEl(sel) {
  const bb = await p.locator(sel).first().boundingBox();
  if (!bb) throw new Error('no element ' + sel);
  await tapAt(bb.x + bb.width / 2, bb.y + bb.height / 2, 1);
}
const shot = (n) => p.screenshot({ path: `${out}/${n}.png` });
const res = {};
res.L1 = {};
async function layout(tag) {
  res.L1[tag] = await p.evaluate(() => {
    const sels = ['.hole-panel', '.objective', '.mini-wrap', '.t-top', '.toasts > *', '.clubs', '.charge-info', '.t-pad .t-btn', '.prompt', '.speedo'];
    const boxes = [];
    for (const sel of sels) for (const el of document.querySelectorAll(sel)) {
      const cs = getComputedStyle(el);
      if (cs.display === 'none' || cs.visibility === 'hidden' || +cs.opacity === 0 || el.closest('[hidden]')) continue;
      if (!el.textContent.trim() && !el.querySelector('canvas')) continue;
      const r = el.getBoundingClientRect();
      if (r.width < 1 || r.height < 1) continue;
      boxes.push({ sel, r });
    }
    const hits = [];
    for (let i = 0; i < boxes.length; i++) for (let j = i + 1; j < boxes.length; j++) {
      const a = boxes[i].r, b = boxes[j].r;
      const w = Math.min(a.right, b.right) - Math.max(a.left, b.left), h = Math.min(a.bottom, b.bottom) - Math.max(a.top, b.top);
      if (w > 0 && h > 0 && w * h > 4) hits.push(`${boxes[i].sel} x ${boxes[j].sel}: ${Math.round(w)}x${Math.round(h)}`);
    }
    const off = boxes.filter((b) => b.r.left < -1 || b.r.top < -1 || b.r.right > innerWidth + 1 || b.r.bottom > innerHeight + 1).map((b) => b.sel);
    return { n: boxes.length, overlaps: hits, offscreen: off };
  });
}
await p.goto('file://' + file);
await p.waitForFunction(() => window.__vx && window.__vx.app, null, { timeout: 180000 });
const vp = p.viewportSize();
res.touchMode = await p.evaluate(() => ({ touch: window.__vx.app.game.input.touch, quality: window.__vx.app.game.renderer.quality, bodyClass: document.body.className }));
await tapEl('button[data-a="start"]');
await sleep(1500);
await shot('01-travel');
await layout('travel');
// T2 look first (walking forward from the spawn reaches hole 1's tee, which opens its card)
const yaw0 = await p.evaluate(() => window.__vx.app.game.player.yaw);
await drag(2, vp.width * 0.7, vp.height * 0.5, vp.width * 0.7 - 120, vp.height * 0.5, 300, 12);
await sleep(200);
const yaw2 = await p.evaluate(() => window.__vx.app.game.player.yaw);
res.T2 = { dYaw: +(yaw2 - yaw0).toFixed(3) };
// T1 walk: stick forward from the ghost position
const before = await p.evaluate(() => { const pl = window.__vx.app.game.player; return [pl.x, pl.z]; });
await drag(1, 92, vp.height - 92, 92, vp.height - 160, 150, 6, 1500);
const after = await p.evaluate(() => { const pl = window.__vx.app.game.player; return [pl.x, pl.z]; });
res.T1 = { moved: +Math.hypot(after[0] - before[0], after[1] - before[1]).toFixed(2), phase: await p.evaluate(() => window.__vx.app.course.phase) };
await shot('02-walked');
// to hole 1, tee off by tapping the card button
await p.evaluate(() => window.__vx.app.course.travelTo(0, true));
await p.waitForFunction(() => window.__vx.app.course.phase === 'intro', null, { timeout: 30000 });
await sleep(500);
await shot('03-intro');
await tapEl('button[data-a="play"]');
await sleep(800);
// T3: stand 4 m from the first caddie spot, facing it; tap its screen point
const target = await p.evaluate(() => {
  const vx = window.__vx, g = vx.app.game;
  const q = vx.caddie(1)[0].charges[0];
  const pl = g.player;
  // back off 4 m along -x/-z from the spot at eye height, then face it
  const ang = Math.atan2(q.x - 98, q.z - 195); // from the hole's firing camera side
  const ex = q.x - Math.sin(ang) * 4, ez = q.z - Math.cos(ang) * 4;
  pl.noclip = true; // hold still in the air for the tap
  pl.x = ex; pl.z = ez; pl.y = q.y - 1.6 + 0.3; pl.vx = pl.vy = pl.vz = 0;
  const dy = q.y - pl.eyeY();
  pl.yaw = Math.atan2(-(q.x - ex), -(q.z - ez)); pl.pitch = Math.atan2(dy, 4);
  return { q: [q.x, q.y, q.z], club: q.club };
});
await sleep(600);
const sp = await p.evaluate((q) => {
  const g = window.__vx.app.game, cam = g.renderer.camera;
  const v = new cam.position.constructor(q[0], q[1], q[2]).project(cam);
  const r = g.canvas.getBoundingClientRect();
  return { x: r.left + (v.x + 1) / 2 * r.width, y: r.top + (1 - v.y) / 2 * r.height, z: v.z };
}, target.q);
await shot('04-plan');
// T4 club: tap the Iron (index 1) then check
await tapEl('.club:nth-child(2)');
await sleep(200);
res.T4 = await p.evaluate(() => window.__vx.app.game.clubIndex);
res.T3pre = await p.evaluate(([x, y]) => { const e = document.elementFromPoint(x, y); return { at: e && (e.className || e.tagName) + '', card: window.__vx.app.ui.cardKind, phase: window.__vx.app.course.phase }; }, [sp.x, sp.y]);
await p.evaluate(() => { window.__tapLog = []; const inp = window.__vx.app.game.input; const t = inp.tap.bind(inp); inp.tap = (x, y) => { window.__tapLog.push([x, y]); t(x, y); }; });
await tapAt(sp.x, sp.y, 3);
await sleep(400);
res.T3 = await p.evaluate((q) => {
  const g = window.__vx.app.game;
  const c = g.charges[g.charges.length - 1];
  return { charges: g.charges.length, dist: c ? +Math.hypot(c.x - q[0], c.y - q[1], c.z - q[2]).toFixed(3) : null, screen: null };
}, target.q);
res.T3.screen = [Math.round(sp.x), Math.round(sp.y)];
res.T3.diag = await p.evaluate(() => ({ taps: window.__tapLog, toasts: [...document.querySelectorAll('.toast')].map((t) => t.textContent) }));
res.T3.diag.pre = res.T3pre; delete res.T3pre;
await p.evaluate(() => { window.__vx.app.game.player.noclip = false; });
await shot('05-placed');
await layout('placed');
// T6 map and menu
await tapEl('.t-btn:has-text("Map")');
await sleep(300);
const mapOpen = await p.evaluate(() => window.__vx.app.ui.bigMapOpen);
await shot('06-map');
await tapAt(vp.width / 2, vp.height / 2, 4);
await sleep(300);
const mapClosed = !(await p.evaluate(() => window.__vx.app.ui.bigMapOpen));
await tapEl('.t-btn:has-text("Menu")');
await sleep(400);
const paused = await p.evaluate(() => window.__vx.app.ui.cardKind);
await shot('07-menu');
await tapEl('button[data-a="resume"]');
await sleep(300);
res.T6 = { mapOpen, mapClosed, paused };
// T5 fire and slow motion: add the rest of the caddie line, then tap Fire and hold Slow motion
await p.evaluate(() => { const vx = window.__vx; const line = vx.caddie(1)[0]; for (const q of line.charges.slice(1)) vx.charge(['driver', 'iron', 'wedge', 'putter'].indexOf(q.club), q.x, q.y, q.z); });
await sleep(400);
await shot('07b-prefire');
res.preFire = await p.evaluate(() => {
  const g = window.__vx.app.game, f = document.querySelector('.t-btn.fire');
  const r = f && !f.hidden ? f.getBoundingClientRect() : null;
  const at = r && document.elementFromPoint(r.left + r.width / 2, r.top + r.height / 2);
  const pl = g.player;
  return { charges: g.charges.length, phase: window.__vx.app.course.phase, fireBox: r && [Math.round(r.left), Math.round(r.top), Math.round(r.width), Math.round(r.height)], hit: at && at.textContent, player: [+pl.x.toFixed(1), +pl.y.toFixed(1), +pl.z.toFixed(1)] };
});
await tapEl('.t-btn.fire');
await sleep(300);
const fired = await p.evaluate(() => window.__vx.app.course.phase);
await p.locator('.t-btn.slow').waitFor({ state: 'visible', timeout: 8000 }).catch(() => {});
const sb = await p.locator('.t-btn.slow').boundingBox();
let slowMin = 1;
if (sb) {
  await touch('touchStart', [[sb.x + sb.width / 2, sb.y + sb.height / 2, 5]]);
  for (let i = 0; i < 10; i++) { await sleep(150); slowMin = Math.min(slowMin, await p.evaluate(() => window.__vx.app.slow)); }
  await shot('08-slowmo');
  await layout('slowmo');
  await touch('touchEnd', []);
}
res.T5 = { phase: fired, slowButton: !!sb, slowMin: +slowMin.toFixed(3) };
try { await p.waitForFunction(() => window.__vx.app.course.phase === 'result', null, { timeout: 240000 }); } catch (e) { res.resultWait = String(e).slice(0, 80); res.stuck = await p.evaluate(() => ({ phase: window.__vx.app.course.phase, charges: window.__vx.app.game.charges.length, card: window.__vx.app.ui.cardKind, strokes: window.__vx.app.course.strokes })); }
await sleep(500);
await shot('09-result');
res.result = await p.evaluate(() => { const r = window.__vx.app.course.lastResult; return r && { label: r.label, total: r.total }; });
const nb = await p.locator('button[data-a="next"]').boundingBox({ timeout: 3000 }).catch(() => null);
const inView = !!nb && nb.x >= 0 && nb.y >= 0 && nb.x + nb.width <= vp.width && nb.y + nb.height <= vp.height;
const hitTop = nb && await p.evaluate(([x, y]) => { const e = document.elementFromPoint(x, y); return !!e && !!e.closest('button[data-a="next"]'); }, [nb.x + nb.width / 2, nb.y + nb.height / 2]);
if (nb) await tapAt(nb.x + nb.width / 2, nb.y + nb.height / 2, 6);
await sleep(800);
res.T8 = { box: nb && [Math.round(nb.x), Math.round(nb.y), Math.round(nb.width), Math.round(nb.height)], inView, onTop: hitTop, after: await p.evaluate(() => ({ phase: window.__vx.app.course.phase, hole: window.__vx.app.course.holeIdx })) };
await shot('10-next');
res.T7 = { errors: errs.length, first: errs.slice(0, 3) };
console.log(JSON.stringify(res, null, 1));
await b.close();
