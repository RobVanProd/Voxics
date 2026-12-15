// Copy-round check: plays hole 1 in real time (Q held through the shot),
// then copies the round record and reads it back from the clipboard.
import { createRequire } from 'node:module';
const require = createRequire(import.meta.url);
const { chromium } = require(process.env.PLAYWRIGHT_PATH || '/opt/node-tools/node_modules/playwright');
const [,, file, shot] = process.argv;
const b = await chromium.launch();
const ctx = await b.newContext({ viewport: { width: 960, height: 540 } });
await ctx.grantPermissions(['clipboard-read', 'clipboard-write'], { origin: 'file://' }).catch(() => {});
const p = await ctx.newPage();
const errs = [];
p.on('pageerror', (e) => errs.push(String(e)));
p.on('console', (m) => { if (m.type() === 'error') errs.push(m.text()); });
await p.goto('file://' + file);
await p.waitForFunction(() => window.__vx && window.__vx.app, null, { timeout: 120000 });
await p.evaluate(() => { window.__vx.app.action('start'); window.__vx.app.course.travelTo(0, true); });
await p.waitForFunction(() => window.__vx.app.course.phase === 'intro', null, { timeout: 30000 });
await p.evaluate(() => {
  const vx = window.__vx, g = vx.app.game, c = vx.app.course;
  vx.app.ui.hideCards(); c.play(); g.clearCharges();
  for (const q of vx.caddie(1)[0].charges) vx.charge(['driver', 'iron', 'wedge', 'putter'].indexOf(q.club), q.x, q.y, q.z);
  vx.key('KeyQ', true); vx.fire();
});
const t0 = Date.now();
await p.waitForTimeout(4000);
await p.evaluate(() => window.__vx.key('KeyQ', false));
const qHeldS = (Date.now() - t0) / 1000;
await p.waitForFunction(() => window.__vx.app.course.phase === 'result', null, { timeout: 240000 });
// headless file:// pages cannot read the clipboard back, so capture what the button writes
await p.evaluate(() => { window.__copied = null; navigator.clipboard.writeText = (t) => { window.__copied = t; return Promise.resolve(); }; });
await p.evaluate(() => window.__vx.app.action('roundcopy'));
await p.waitForTimeout(500);
let rec = null;
try { rec = JSON.parse(await p.evaluate(() => window.__copied)); } catch (e) { rec = { parseError: String(e) }; }
const direct = await p.evaluate(() => ({ summary: window.__vx.app.playSummary(), roundTime: window.__vx.app.course.roundTime }));
await p.evaluate(() => { const a = window.__vx.app; a.ui.finished(a.course, a.playLog.all.stats(), a.playLog.slowS); });
await p.waitForTimeout(300);
const card = await p.evaluate(() => [...document.querySelectorAll('.best')].map((d) => d.innerText));
if (shot) await p.screenshot({ path: shot });
console.log(JSON.stringify({ qHeldS, rec: rec && (rec.play ? { roundTime: rec.roundTime, hole1: rec.holes[0], play: rec.play } : rec), directRoundTime: +direct.roundTime.toFixed(1), card, errors: errs }, null, 1));
await b.close();
