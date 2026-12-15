// Scripted play-through in headless Chromium: node tools/play.mjs <html> <outdir> <steps.json> [w] [h]
// steps.json: [{ "name": "title", "js": "...", "wait": 500, "shot": true }, ...]
// js is evaluated in the page (window.__vx is the debug API); wait is in ms of
// real time after the step; shot saves <outdir>/<name>.png.
import { createRequire } from 'node:module';
import { readFileSync, mkdirSync } from 'node:fs';
const require = createRequire(import.meta.url);
const { chromium } = require(process.env.PLAYWRIGHT_PATH || '/opt/node-tools/node_modules/playwright');
const [,, file, outdir, list, w = '1280', h = '720'] = process.argv;
const steps = JSON.parse(readFileSync(list, 'utf8'));
mkdirSync(outdir, { recursive: true });
const browser = await chromium.launch({ args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist', '--autoplay-policy=no-user-gesture-required'] });
const page = await browser.newPage({ viewport: { width: +w, height: +h }, deviceScaleFactor: 1 });
let errors = 0;
page.on('console', (m) => { if (m.type() === 'error') errors++; if (m.type() !== 'warning') console.log(`[${m.type()}] ${m.text()}`); });
page.on('pageerror', (e) => { errors++; console.log(`[pageerror] ${e.message}`); });
const t0 = Date.now();
await page.goto('file://' + new URL(file, 'file://' + process.cwd() + '/').pathname, { waitUntil: 'load', timeout: 180000 });
await page.waitForFunction(() => window.__vx !== undefined, null, { timeout: 240000 });
console.log('ready after', Date.now() - t0, 'ms');
for (const s of steps) {
  if (s.js) {
    const res = await page.evaluate(s.js);
    if (res !== undefined && res !== null) console.log(`[${s.name}]`, JSON.stringify(res));
  }
  if (s.wait) await page.waitForTimeout(s.wait);
  if (s.shot) await page.screenshot({ path: `${outdir}/${s.name}.png` });
}
console.log('elapsed', Date.now() - t0, 'ms', 'errors', errors);
await browser.close();
