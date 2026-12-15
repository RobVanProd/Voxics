// @ts-nocheck
// Scratch: top-down PNG of the island with a 10 m grid (labels every 20 m).
import { generateIsland } from '../../src/game/island';
import { INV_VS } from '../../src/engine/world';
import { SEA } from '../../src/game/island/plan';
import { deflateSync } from 'node:zlib';
import { writeFileSync } from 'node:fs';

const isl = generateIsland();
const w = isl.world;
const S = 3; // px per metre
const W = 240 * S, H = 216 * S;
const px = new Uint8Array(W * H * 3);
const top: number[] = [];
for (let pz = 0; pz < H; pz++) for (let pxx = 0; pxx < W; pxx++) {
  const x = (pxx + 0.5) / S, z = (pz + 0.5) / S;
  const vx = Math.floor(x * INV_VS), vz = Math.floor(z * INV_VS);
  let y = w.ny - 1; while (y > 0 && w.get(vx, y, vz) === 0) y--;
  const m = w.get(vx, y, vz), tag = w.getTag(vx, y, vz) & 0x7f;
  const h = (y + 1) / INV_VS;
  const th = isl.terrain.heightAt(x, z);
  let r = 0, g = 0, b = 0;
  if (h <= SEA + 0.01 && th < SEA) { const d = Math.min(1, (SEA - th) / 8); r = 40 - 20 * d; g = 120 - 50 * d; b = 170 - 30 * d; }
  else if (h > th + 0.6) { const k = Math.min(1, (h - th) / 20); r = 120 + 100 * k; g = 70 + 60 * k; b = 60 + 40 * k; if (tag >= 1 && tag <= 19) { r = 255; g = 60; b = 60; } else if (tag >= 21 && tag < 50) { r = 255; g = 160; b = 40; } }
  else { const k = Math.max(0, Math.min(1, (h - SEA) / 18)); r = 60 + 120 * k; g = 140 + 60 * k; b = 60 + 50 * k; }
  if ((Math.floor(x) % 10 === 0 && pxx % S === 0) || (Math.floor(z) % 10 === 0 && pz % S === 0)) { r = r * 0.6; g = g * 0.6; b = b * 0.6; }
  if ((Math.floor(x) % 50 === 0 && pxx % S === 0) || (Math.floor(z) % 50 === 0 && pz % S === 0)) { r = 0; g = 0; b = 0; }
  const i = (pz * W + pxx) * 3; px[i] = r; px[i + 1] = g; px[i + 2] = b;
}
// tees in white
for (const hh of isl.holes) { const [tx, tz] = hh.tee; for (let dz = -4; dz <= 4; dz++) for (let dx = -4; dx <= 4; dx++) { const i = ((Math.round(tz * S) + dz) * W + Math.round(tx * S) + dx) * 3; if (i >= 0 && i < px.length) { px[i] = 255; px[i + 1] = 255; px[i + 2] = 255; } } }
function png(file: string) {
  const raw = Buffer.alloc((W * 3 + 1) * H);
  for (let y = 0; y < H; y++) { raw[y * (W * 3 + 1)] = 0; Buffer.from(px.buffer, y * W * 3, W * 3).copy(raw, y * (W * 3 + 1) + 1); }
  const crcT: number[] = []; for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; crcT[n] = c >>> 0; }
  const crc = (b: Buffer) => { let c = 0xffffffff; for (const x of b) c = crcT[(c ^ x) & 0xff] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
  const chunk = (t: string, d: Buffer) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(t), d]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([l, td, c]); };
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(W, 0); ihdr.writeUInt32BE(H, 4); ihdr[8] = 8; ihdr[9] = 2;
  writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr), chunk('IDAT', deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
}
png(process.argv[2] || 'topmap.png');
console.log('ok');
