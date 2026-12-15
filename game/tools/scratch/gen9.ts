import { generateIsland } from '../../src/game/island';
import { VS } from '../../src/engine/world';
const isl = generateIsland();
console.log('ms', JSON.stringify(isl.ms));
console.log('settle removed', isl.settle.removedPieces, isl.settle.removedVoxels);
for (const l of isl.settle.loose) console.log('loose', l.n, 'at', l.at.map((c) => (c * VS).toFixed(1)).join(','));
for (const h of isl.holes) {
  const b = isl.tagBox.get(h.targetTag);
  let n = 0;
  if (b) for (let y = b[1]; y <= b[4]; y++) for (let z = b[2]; z <= b[5]; z++) for (let x = b[0]; x <= b[3]; x++) if (isl.world.getTag(x, y, z) === h.targetTag && isl.world.get(x, y, z)) n++;
  console.log(`hole ${h.n} ${h.name.padEnd(18)} par ${h.par} target ${n} box ${b ? b.map((c) => (c * VS).toFixed(1)).join(',') : 'NONE'} prot ${h.protect.map((p) => p.name + ':' + (isl.tagBox.has(p.tag) ? 'ok' : 'MISSING')).join(' ')}`);
}
