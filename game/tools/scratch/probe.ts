import { generateIsland } from '../../src/game/island';
import { INV_VS, VS } from '../../src/engine/world';
const isl = generateIsland();
const w = isl.world;
const pts: [number, number][] = JSON.parse(process.argv[2]);
for (const [x, z] of pts) {
  const vx = Math.floor(x * INV_VS), vz = Math.floor(z * INV_VS);
  let y = w.ny - 1; while (y > 0 && w.get(vx, y, vz) === 0) y--;
  console.log(`(${x}, ${z}) terrain ${isl.terrain.heightAt(x, z).toFixed(2)} top ${((y + 1) * VS).toFixed(2)} mat ${w.get(vx, y, vz)} tag ${w.getTag(vx, y, vz)}`);
}
