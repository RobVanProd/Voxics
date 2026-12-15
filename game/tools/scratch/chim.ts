// Where are the recorded chimney caps, and is each still standing and open?
import { generateIsland } from '../../src/game/island';
const isl = generateIsland(); const w = isl.world; const c = isl.chimneys;
for (let i = 0; i + 4 < c.length; i += 5) {
  const [x, y, z, x2, z2] = c.slice(i, i + 5);
  console.log(`${i / 5}: (${((x + x2) / 2 * 0.25).toFixed(1)}, ${(y * 0.25).toFixed(2)}, ${((z + z2) / 2 * 0.25).toFixed(1)}) cap ${w.get(x, y, z)} above ${w.get(x, y + 1, z)} tag ${w.getTag(x, y, z)}`);
}
