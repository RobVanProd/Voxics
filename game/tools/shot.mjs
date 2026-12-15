// Headless screenshot helper: node tools/shot.mjs <html> <out.png> [js-to-eval-after-load] [w] [h]
import { createRequire } from 'node:module';
const require = createRequire(import.meta.url);
const { chromium } = require(process.env.PLAYWRIGHT_PATH || '/opt/node-tools/node_modules/playwright');
const [,, file, out, script = '', w = '1280', h = '720'] = process.argv;
const browser = await chromium.launch({ args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'] });
const page = await browser.newPage({ viewport: { width: +w, height: +h }, deviceScaleFactor: 1 });
const logs = [];
page.on('console', (m) => logs.push(`[${m.type()}] ${m.text()}`));
page.on('pageerror', (e) => logs.push(`[pageerror] ${e.message}`));
const t0 = Date.now();
await page.goto('file://' + new URL(file, 'file://' + process.cwd() + '/').pathname, { waitUntil: 'load', timeout: 180000 });
await page.waitForFunction(() => window.__vx !== undefined || window.__vxError !== undefined, null, { timeout: 180000 });
if (script) {
  const res = await page.evaluate(script);
  if (res !== undefined) logs.push('[eval] ' + JSON.stringify(res));
}
await page.screenshot({ path: out });
console.log(logs.join('\n'));
console.log('elapsed', Date.now() - t0, 'ms');
await browser.close();
