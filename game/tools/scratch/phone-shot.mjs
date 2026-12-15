// Phone check: load the game on an emulated phone and screenshot each step.
// node tools/scratch/phone-shot.mjs <html> <outdir> [device] [landscape]
import { createRequire } from 'node:module';
import { mkdirSync } from 'node:fs';
const require = createRequire(import.meta.url);
const { chromium, devices } = require(process.env.PLAYWRIGHT_PATH || '/opt/node-tools/node_modules/playwright');
const [,, file, out, dev = 'iPhone 13', land = ''] = process.argv;
mkdirSync(out, { recursive: true });
const d = { ...devices[dev + (land ? ' landscape' : '')] };
const b = await chromium.launch();
const ctx = await b.newContext(d);
const p = await ctx.newPage();
const errs = [];
p.on('pageerror', (e) => errs.push(String(e)));
p.on('console', (m) => { if (m.type() === 'error') errs.push(m.text()); });
await p.goto('file://' + file);
await p.waitForFunction(() => window.__vx && window.__vx.app, null, { timeout: 180000 });
await p.waitForTimeout(800);
const tag = land ? 'land' : 'port';
await p.screenshot({ path: `${out}/${tag}-1-title.png` });
const steps = JSON.parse(process.env.STEPS || '[]');
let i = 2;
for (const s of steps) {
  if (s.js) console.log(s.name, JSON.stringify(await p.evaluate(s.js)));
  if (s.tap) await p.touchscreen.tap(s.tap[0], s.tap[1]);
  await p.waitForTimeout(s.wait ?? 800);
  await p.screenshot({ path: `${out}/${tag}-${i++}-${s.name}.png` });
}
console.log('viewport', JSON.stringify(d.viewport), 'errors', errs.length, errs.slice(0, 3));
await b.close();
