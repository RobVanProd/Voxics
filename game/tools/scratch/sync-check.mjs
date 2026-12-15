// Round records to the artifact database, against a mock window.claude.use('db').
// node tools/scratch/sync-check.mjs <html>
//   D1 a full bot round leaves a record with phase 'finished', 18 holes whose totals sum to the
//      round score, and roundTime equal to the course's
//   D2 per hole: a hole played through frames saves once at its result; unticking the pause
//      switch stops the next hole's save; ticking it again saves
//   D3 no console errors
import { createRequire } from 'node:module';
const require = createRequire(import.meta.url);
const { chromium } = require(process.env.PLAYWRIGHT_PATH || '/opt/node-tools/node_modules/playwright');
const [,, file] = process.argv;
const b = await chromium.launch();
const p = await b.newPage({ viewport: { width: 1280, height: 720 } });
const errs = [];
p.on('pageerror', (e) => errs.push(String(e)));
p.on('console', (m) => { if (m.type() === 'error') errs.push(m.text()); });
await p.addInitScript(() => {
  const store = {}; const log = [];
  window.__store = store; window.__writes = log;
  const db = { doc: (path) => ({ set: async (v) => { await new Promise((r) => setTimeout(r, 30)); store[path] = JSON.parse(JSON.stringify(v)); log.push([path, v.phase, (v.holes || []).filter((h) => h.total !== null).length]); } }) };
  window.claude = { use: async (n) => (n === 'db' ? db : null) };
});
await p.goto('file://' + file);
await p.waitForFunction(() => window.__vx && window.__vx.app, null, { timeout: 180000 });
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const res = {};
res.available = await p.evaluate(() => window.__vx.app.sync.available);
// D2: hole 1 through frames
async function playHole(i) {
  await p.evaluate((i) => { const a = window.__vx.app; a.course.travelTo(i, true); }, i);
  await p.waitForFunction(() => window.__vx.app.course.phase === 'intro', null, { timeout: 60000 });
  await p.evaluate((i) => {
    const vx = window.__vx, a = vx.app; a.action('play');
    for (const q of vx.caddie(i + 1)[0].charges) vx.charge(['driver', 'iron', 'wedge', 'putter'].indexOf(q.club), q.x, q.y, q.z);
    vx.fire();
  }, i);
  await p.waitForFunction(() => window.__vx.app.course.phase === 'result', null, { timeout: 600000 });
  await sleep(1500);
}
await p.evaluate(() => window.__vx.app.action('start'));
await sleep(500);
await playHole(0);
const w1 = await p.evaluate(() => window.__writes.length);
// untick the switch in the pause card
await p.evaluate(() => { const a = window.__vx.app; a.ui.hideCards(); a.pause(); });
await sleep(300);
const box = p.locator('input[data-s="sync"]');
res.switchShown = await box.count();
if (res.switchShown) await box.uncheck();
await p.evaluate(() => window.__vx.app.ui.hideCards());
await p.evaluate(() => window.__vx.app.action('next'));
await playHole(1);
const w2 = await p.evaluate(() => window.__writes.length);
await p.evaluate(() => { const a = window.__vx.app; a.ui.hideCards(); a.pause(); });
await sleep(300);
if (res.switchShown) await p.locator('input[data-s="sync"]').check();
await sleep(500);
const w3 = await p.evaluate(() => window.__writes.length);
res.D2 = { afterHole1: w1, afterHole2Off: w2, afterReEnable: w3, last: await p.evaluate(() => window.__writes.at(-1)), pass: w1 === 1 && w2 === 1 && w3 === 2 };
await p.evaluate(() => window.__vx.app.ui.hideCards());
// quitting saves the partial round
const firstId = await p.evaluate(() => window.__vx.app.roundKey);
await p.evaluate(() => window.__vx.app.toTitle());
await sleep(500);
res.quitSave = await p.evaluate((id) => { const r = window.__store['rounds/' + id]; return r && { phase: r.phase, played: r.holes.filter((h) => h.total !== null).length }; }, firstId);
// D1: a full bot round (a new round id), then let frames run so the finish is noticed
const tr = await p.evaluate(() => { const r = window.__vx.timedRound(true); return { totalS: +r.totalS.toFixed(1), strokes: r.holes.reduce((s, h) => s + h.total, 0) }; });
await sleep(2500);
const fin = await p.evaluate(() => {
  const a = window.__vx.app, id = a.roundKey, rec = window.__store['rounds/' + id];
  return { id, phase: rec && rec.phase, holes: rec && rec.holes.length, sum: rec && rec.holes.reduce((s, h) => s + (h.total || 0), 0), roundTime: rec && rec.roundTime, course: +a.course.roundTime.toFixed(1), touch: rec && rec.device.touch, frames: !!(rec && rec.play && rec.play.frames), docs: Object.keys(window.__store).length, bytes: rec ? JSON.stringify(rec).length : 0 };
});
res.D1 = { ...fin, bot: tr, pass: fin.phase === 'finished' && fin.holes === 18 && fin.sum === tr.strokes && fin.roundTime === fin.course };
res.D3 = { errors: errs.length, first: errs.slice(0, 3) };
console.log(JSON.stringify(res, null, 1));
await b.close();
