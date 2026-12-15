// @ts-nocheck
// Scratch: Keystroke-Level Model time for the human steps of a round a player
// who knows every answer would take (reading, deciding, aiming, clicking).
// M 1.35 s mental preparation, P 1.1 s point, K 0.28 s key (Card, Moran and
// Newell); reading at 230 words per minute.
import { generateIsland } from '../../src/game/island';
import { caddieLines } from '../../src/game/caddie';
const M = 1.35, P = 1.1, K = 0.28, WPM = 230;
const isl = generateIsland();
let words = 0, charges = 0, rams = 0, t = 0;
const per: string[] = [];
for (const h of isl.holes) {
  const line = caddieLines(h, isl.terrain)[0];
  const w = (h.name + ' ' + h.intro).split(/\s+/).length + 14; // intro card + result card (label, tally, score line)
  const nc = line.charges.filter((c) => c.club !== 'ram').length, nr = line.charges.length - nc;
  // read intro, M + K tee off; per charge M + P + K (decide, aim, click) plus K to pick the club;
  // fire: M + K once if charges; per ram: M (decide the run; the drive itself is bot-timed);
  // result card: M + K (Enter for the next hole)
  const ht = w / WPM * 60 + (M + K) + nc * (M + P + 2 * K) + (nc ? M + K : 0) + nr * M + (M + K);
  words += w; charges += nc; rams += nr; t += ht;
  per.push(`${h.n}:${ht.toFixed(1)}`);
}
console.log(`holes ${isl.holes.length} words ${words} charges ${charges} rams ${rams} KLM ${t.toFixed(1)} s`);
console.log(per.join(' '));
