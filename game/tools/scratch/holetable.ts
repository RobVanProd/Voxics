// @ts-nocheck
// Scratch: the course table for docs (name, district, par, green label, ram)
import { generateIsland } from '../../src/game/island';
const isl = generateIsland();
for (const h of isl.holes) console.log(`| ${h.n} | ${h.name} | ${h.district} | ${h.par} | ${h.green.label}${h.ram ? ' (ram hole)' : ''} |`);
console.log('par', isl.holes.reduce((a, h) => a + h.par, 0));
