import { generateIsland } from '../../src/game/island';
import { VS } from '../../src/engine/world';
const isl = generateIsland();
for (const n of [7, 15]) {
  const h = isl.holes[n - 1], b = isl.tagBox.get(n)!;
  console.log(n, h.name, 'box m', [b[0], b[1], b[2], b[3], b[4], b[5]].map((v) => (v * VS).toFixed(1)).join(' '), 'green', JSON.stringify(h.green), 'region m', h.region.map((v) => (v * VS).toFixed(1)).join(' '), 'tee', h.tee, 'downAt', h.downAt, 'need', h.greenNeed);
}
