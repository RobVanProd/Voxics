// Several screenshots from one page load: node tools/shots.mjs <html> <outdir> <shots.json> [w] [h]
// shots.json: [{ "name": "harbour", "js": "__vx.cam(...)" }, ...]
import { createRequire } from 'node:module';
import { readFileSync, mkdirSync } from 'node:fs';
const require = createRequire(import.meta.url);
const { chromium } = require(process.env.PLAYWRIGHT_PATH || '/opt/node-tools/node_modules/playwright');
const [,, file, outdir, list, w = '1280', h = '720'] = process.argv;
const shots = JSON.parse(readFileSync(list, 'utf8'));
mkdirSync(outdir, { recursive: true });
const browser = await chromium.launch({ args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'] });
const page = await browser.newPage({ viewport: { width: +w, height: +h }, deviceScaleFactor: 1 });
page.on('console', (m) => { if (m.type() !== 'warning') console.log(`[${m.type()}] ${m.text()}`); });
page.on('pageerror', (e) => console.log(`[pageerror] ${e.message}`));
const t0 = Date.now();
await page.goto('file://' + new URL(file, 'file://' + process.cwd() + '/').pathname, { waitUntil: 'load', timeout: 180000 });
await page.waitForFunction(() => window.__vx !== undefined || window.__vxError !== undefined, null, { timeout: 180000 });
for (const s of shots) {
  const res = await page.evaluate(s.js);
  if (res !== undefined && res !== null) console.log(`[${s.name}]`, JSON.stringify(res));
  await page.screenshot({ path: `${outdir}/${s.name}.png` });
}
console.log('elapsed', Date.now() - t0, 'ms');
await browser.close();
