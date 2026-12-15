import { generateIsland } from '../../src/game/island';
import { caddieLines } from '../../src/game/caddie';
const isl = generateIsland();
for (const n of process.argv.slice(2).map(Number)) console.log(n, JSON.stringify(caddieLines(isl.holes[n - 1], isl.terrain)[0]));
