import { generateIsland } from '../../src/game/island';
import { Destruction } from '../../src/engine/destruction';
import { CLUBS } from '../../src/game/clubs';
import { caddieLines } from '../../src/game/caddie';
import { SEA } from '../../src/game/island/plan';
import { VS } from '../../src/engine/world';
const isl = generateIsland(); const w = isl.world; const d = new Destruction(w, SEA);
const h = isl.holes[6]; const line = caddieLines(h, isl.terrain)[0];
const dump = (label: string) => {
  console.log(label);
  for (let x = 703; x <= 716; x++) {
    let row = `x ${(x * VS).toFixed(2)} `;
    for (let y = 69; y <= 77; y++) { let s = ''; for (let z = 144; z <= 164; z++) { const t = w.getTag(x, y, z) & 0x7f; s += !w.get(x, y, z) ? '.' : t === 7 ? '#' : t === 27 ? 'C' : 'o'; } row += s + ' '; }
    console.log(row);
  }
};
dump('before (rows x, blocks y 69..77, chars z 144..164 = 36.0..41.0 m)');
for (const c of line.charges) { const club = CLUBS.find((k) => k.id === c.club)!; d.blast(c.x, c.y, c.z, club.radius, club.power, {}); }
d.flush();
dump('right after the blasts');
