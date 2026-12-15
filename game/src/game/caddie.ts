// The caddie's book: reference lines per hole (the first is the verified par
// line the in-game caddie shows), used by the headless
// solvability check and offered in game as a hint. Positions are blast
// centres in world metres; heights are relative to the local ground.

import { HoleSpec } from './island/holes';
import { Terrain } from './island/terrain';
import { SEA } from './island/plan';
import { BACK } from './island/backnine';

/** A charge, or on a ram hole a run with the works truck ('ram'): the truck's
 *  blast at the impact point for `speed` m/s heading along `dir` (vehicles.ts
 *  ramBlast, the same function the game uses). */
export interface PlannedCharge { club: 'driver' | 'iron' | 'wedge' | 'putter' | 'ram'; x: number; y: number; z: number; dir?: [number, number, number]; speed?: number }
export interface Line { name: string; charges: PlannedCharge[] }

export function caddieLines(h: HoleSpec, t: Terrain): Line[] {
  const g = (x: number, z: number) => Math.round(t.heightAt(x, z) * 4) / 4;
  const gmax = (pts: [number, number][]) => Math.max(...pts.map(([x, z]) => g(x, z)));
  switch (h.n) {
    case 1: return [
      { name: 'south stilts + middle', charges: [
        { club: 'iron', x: 99.25, y: SEA + 0.6, z: 173.75 }, { club: 'iron', x: 104.75, y: SEA + 0.6, z: 173.75 }, { club: 'iron', x: 99.25, y: SEA + 0.6, z: 170.0 }] },
      { name: 'west stilts', charges: [
        { club: 'iron', x: 99.25, y: SEA + 0.6, z: 166.25 }, { club: 'iron', x: 99.25, y: SEA + 0.6, z: 170.0 }, { club: 'iron', x: 99.25, y: SEA + 0.6, z: 173.75 }] },
    ];
    case 2: {
      const b = g(18, 196);
      return [
        { name: 'two drivers west', charges: [{ club: 'driver', x: 16.9, y: b + 0.6, z: 195.1 }, { club: 'driver', x: 16.9, y: b + 0.6, z: 196.9 }] },
        { name: 'driver + iron west', charges: [{ club: 'driver', x: 16.8, y: b + 0.6, z: 196 }, { club: 'iron', x: 17.6, y: b + 0.5, z: 194.6 }] },
      ];
    }
    case 3: {
      const b = gmax([[88, 98], [92, 98], [88, 102], [92, 102]]);
      return [{ name: 'east legs', charges: [{ club: 'iron', x: 91.75, y: b + 0.6, z: 98.25 }, { club: 'iron', x: 91.75, y: b + 0.6, z: 101.75 }] }];
    }
    case 4: {
      const b = gmax([[40.5, 25.0], [43.5, 28.0], [40.5, 28.0], [43.5, 25.0]]);
      return [{ name: 'north legs', charges: [{ club: 'iron', x: 40.75, y: b + 0.6, z: 25.25 }, { club: 'iron', x: 43.25, y: b + 0.6, z: 25.25 }] }];
    }
    case 5: {
      const b = g(118, 63);
      const ring = (deg: number) => { const a = (deg * Math.PI) / 180; return { x: 118 + 2.35 * Math.sin(a), z: 63 - 2.35 * Math.cos(a) }; };
      const at = (deg: number) => ({ club: 'driver' as const, ...ring(deg), y: b + 0.8 });
      return [
        { name: 'drivers -60, 0, 60', charges: [at(-60), at(0), at(60)] },
        { name: 'drivers -66, 0, 66', charges: [at(-66), at(0), at(66)] },
        { name: 'drivers NW, NE', charges: [at(-45), at(45)] },
      ];
    }
    case 6: {
      const b = g(156, 44);
      return [
        { name: 'two drivers north', charges: [{ club: 'driver', x: 155.1, y: b + 2.0, z: 42.5 }, { club: 'driver', x: 156.9, y: b + 2.0, z: 42.5 }] },
        { name: 'one driver north', charges: [{ club: 'driver', x: 156, y: b + 2.0, z: 42.4 }] },
      ];
    }
    case 7: {
      const z = 37.5, g1 = g(182.25, z), g2 = g(190.25, z);
      return [{ name: 'belt, two trestles', charges: [
        { club: 'iron', x: 177.4, y: 18.4, z }, { club: 'iron', x: 182.25, y: g1 + 0.6, z }, { club: 'iron', x: 190.25, y: g2 + 0.6, z }] }];
    }
    case 8: {
      const b = gmax([[188, 105], [204, 115], [188, 115], [204, 105]]);
      return [
        { name: 'three inner columns', charges: [
          { club: 'driver', x: 192.25, y: b + 1.0, z: 110.0 }, { club: 'driver', x: 196.0, y: b + 1.0, z: 110.0 }, { club: 'driver', x: 200.0, y: b + 1.0, z: 110.0 }] },
      ];
    }
    case 9: return [
      // low on the leg bases: par on 10/10 destruction seeds (holes-check SEEDS=10, 2026-12-15);
      // the old mid-height line (y 10.3) made par on 7/10
      { name: 'south crane legs, low', charges: [
        { club: 'iron', x: 169.25, y: 9.8, z: 169.75 }, { club: 'iron', x: 172.75, y: 9.8, z: 169.75 }] },
      { name: 'south crane legs, high', charges: [
        { club: 'iron', x: 169.25, y: 11.3, z: 169.75 }, { club: 'iron', x: 172.75, y: 11.3, z: 169.75 }] },
    ];
    // ------------------------------------------------------------ back nine
    case 10: return [
      // a round tower goes over only once more than half its ring is gone:
      // one driver on the south face, one on the west (6/6 seeds, 2026-12-15)
      { name: 'south and west faces', charges: [
        { club: 'driver', x: 168.0, y: 10.4, z: 199.65 }, { club: 'driver', x: 166.35, y: 10.4, z: 198.0 }] },
      { name: 'south-east and west faces', charges: [
        { club: 'driver', x: 168.26, y: 10.4, z: 199.63 }, { club: 'driver', x: 166.37, y: 10.4, z: 197.74 }] },
    ];
    case 11: return [
      // the two steel gunwales across the crack slot (deck - 1 .. deck)
      { name: 'both gunwales', charges: [
        { club: 'iron', x: 70.25, y: 9.25, z: 203.5 }, { club: 'iron', x: 70.25, y: 9.25, z: 206.5 }] },
    ];
    case 12: {
      const b = gmax([[64, 167], [72, 167], [64, 171], [72, 171]]);
      // the south portal's two posts, at the foot (pad top b, posts from b + 0.25)
      return [
        { name: 'both south posts', charges: [{ club: 'iron', x: 66.5, y: b + 0.85, z: 170.75 }, { club: 'iron', x: 69.5, y: b + 0.85, z: 170.75 }] },
        { name: 'one driver between', charges: [{ club: 'driver', x: 68.0, y: b + 0.85, z: 170.75 }] },
      ];
    }
    case 13: return [
      { name: 'three stilts', charges: [104.5, 110.0, 115.25].map((z) => ({ club: 'iron' as const, x: BACK.garden.x0 + 3.25, y: g(BACK.garden.x0 + 3.25, z) + 0.6, z })) },
    ];
    case 14: {
      const b = g(124, 93);
      return [
        { name: 'two south legs', charges: [{ club: 'iron', x: 122.1, y: b + 0.6, z: 94.9 }, { club: 'iron', x: 125.9, y: b + 0.6, z: 94.9 }] },
      ];
    }
    case 15: {
      // rams: the truck's blast where a real drive meets each steel back leg
      // (__vx.ramRun: contact 0.63 m above the gravel apron, 0.27 m inboard
      // of the truck's centre line), northbound at 8 m/s. The ram radius is
      // full from 7.5 m/s; a 16 m run-up gives 9.2 m/s, a 9 m one only 6.8,
      // and at 6.8 this line made par in 2 of 10 seeds (full radius: 10/10)
      const xc = Math.round(BACK.hopper[0] * 4), zc = Math.round(BACK.hopper[1] * 4);
      let ay = 1e9;
      for (const dx of [-12, 9]) for (let a = 0; a < 3; a++) for (let c = 0; c < 3; c++) ay = Math.min(ay, t.topY(xc + dx + a, zc + 10 + c));
      const y = (ay + 1) / 4 + 0.63;
      return [
        { name: 'ram both back legs, northbound', charges: [BACK.hopper[0] - 2.87, BACK.hopper[0] + 2.38].map((x) => ({ club: 'ram' as const, x, y, z: BACK.hopper[1] + 3.125, dir: [0, 0, -1] as [number, number, number], speed: 8 })) },
      ];
    }
    case 16: {
      const b = gmax([[140, 63], [152, 63], [140, 73], [152, 73]]);
      return [
        { name: 'ram the south posts, northbound', charges: [140.25, 146.0, 151.75].map((x) => ({ club: 'ram' as const, x, y: b + 0.7, z: 72.875, dir: [0, 0, -1] as [number, number, number], speed: 8 })) },
      ];
    }
    case 17: return [
      // cut at the waterline: cut higher and the pavilion comes down on the
      // stumps and breaks there (fracture case F3, held-out seeds 11-20)
      { name: 'two north piles, waterline', charges: [{ club: 'iron', x: 228.75, y: 8.5, z: 98.0 }, { club: 'iron', x: 236.25, y: 8.5, z: 98.0 }] },
    ];
    case 18: {
      const pts: [number, number][] = [];
      for (let z = 148; z <= 156; z++) for (let x = 95; x <= 104; x++) pts.push([x, z]);
      const y = gmax(pts) + 1.25;
      return [
        { name: 'the four west piers', charges: [[95.375, 148.875], [97.875, 148.875], [95.375, 155.125], [97.875, 155.125]].map(([x, z]) => ({ club: 'iron' as const, x, y, z })) },
        { name: 'two drivers between', charges: [{ club: 'driver', x: 96.625, y, z: 148.875 }, { club: 'driver', x: 96.625, y, z: 155.125 }] },
      ];
    }
  }
  return [];
}
