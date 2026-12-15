// S1: a finger drag scrolls a long card (How to play) on a phone; the card's last button becomes reachable.
// node tools/scratch/scroll-check.mjs <html> [device]
import { createRequire } from 'node:module';
const require = createRequire(import.meta.url);
const { chromium, devices } = require(process.env.PLAYWRIGHT_PATH || '/opt/node-tools/node_modules/playwright');
const [,, file, dev = 'iPhone 13'] = process.argv;
const b = await chromium.launch();
const ctx = await b.newContext({ ...devices[dev] });
const p = await ctx.newPage();
const cdp = await ctx.newCDPSession(p);
const touch = (type, pts) => cdp.send('Input.dispatchTouchEvent', { type, touchPoints: pts.map(([x, y, id]) => ({ x, y, id, radiusX: 4, radiusY: 4, force: 1 })) });
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
await p.goto('file://' + file);
await p.waitForFunction(() => window.__vx && window.__vx.app, null, { timeout: 180000 });
await p.evaluate(() => window.__vx.app.ui.help(true));
await sleep(500);
const card = await p.locator('.card').boundingBox();
const before = await p.evaluate(() => { const c = document.querySelector('.card'); return { top: c.scrollTop, max: c.scrollHeight - c.clientHeight }; });
const x = card.x + card.width / 2, y0 = card.y + card.height * 0.75;
await touch('touchStart', [[x, y0, 1]]);
for (let i = 1; i <= 10; i++) { await touch('touchMove', [[x, y0 - 25 * i, 1]]); await sleep(16); }
await touch('touchEnd', []);
await sleep(600);
const after = await p.evaluate(() => document.querySelector('.card').scrollTop);
const bb = await p.locator('button[data-a="back"]').boundingBox();
const vp = p.viewportSize();
console.log(JSON.stringify({ dev, viewport: vp, scrollMax: before.max, scrollBefore: before.top, scrollAfter: after, backInView: !!bb && bb.y >= 0 && bb.y + bb.height <= vp.height }));
await b.close();
