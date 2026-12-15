// Build Keystone Isle into one self-contained HTML file (dist/keystone-isle.html).
//   node build.mjs           production single file
//   node build.mjs --dev     unminified, with sourcemap, dist/dev/
//   node build.mjs --tests   headless test bundles dist/tests.mjs, dist/holes-check.mjs
import * as esbuild from 'esbuild';
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';

const args = new Set(process.argv.slice(2));
mkdirSync('dist', { recursive: true });

if (args.has('--tests')) {
  await esbuild.build({
    entryPoints: ['tests/run.ts'], bundle: true, platform: 'node', format: 'esm',
    outfile: 'dist/tests.mjs', target: 'node20', sourcemap: 'inline', logLevel: 'warning',
  });
  for (const t of ['holes-check', 'tee-check', 'cam-check']) {
    await esbuild.build({
      entryPoints: [`tools/${t}.ts`], bundle: true, platform: 'node', format: 'esm',
      outfile: `dist/${t}.mjs`, target: 'node20', sourcemap: 'inline', logLevel: 'warning',
    });
  }
  process.exit(0);
}

const dev = args.has('--dev');
const result = await esbuild.build({
  entryPoints: ['src/main.ts'], bundle: true, format: 'iife', target: 'es2022',
  minify: !dev, sourcemap: dev ? 'inline' : false, write: false, logLevel: 'warning',
  legalComments: 'none',
  define: { 'process.env.NODE_ENV': '"production"' },
});
const js = result.outputFiles[0].text;
const css = readFileSync('src/style.css', 'utf8');
let html = readFileSync('src/index.html', 'utf8');
html = html.replace('/*__CSS__*/', () => css).replace('/*__JS__*/', () => js.replace(/<\/script/g, '<\\/script'));
const out = dev ? 'dist/dev/keystone-isle.html' : 'dist/keystone-isle.html';
mkdirSync(dev ? 'dist/dev' : 'dist', { recursive: true });
writeFileSync(out, html);
console.log(`${out}  ${(html.length / 1024).toFixed(0)} KiB`);
