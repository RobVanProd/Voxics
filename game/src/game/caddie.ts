// The caddie's book: reference lines per hole (the first is the verified par
// line the in-game caddie shows), used by the headless
// solvability check and offered in game as a hint. Positions are blast
// centres in world metres; heights are relative to the local ground.

import { HoleSpec } from './island/holes';
import { Terrain } from './island/terrain';
import { SEA } from './island/plan';

export interface PlannedCharge { club: 'driver' | 'iron' | 'wedge' | 'putter'; x: number; y: number; z: number; dir?: [number, number, number] }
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
      const g1 = g(182.25, 40), g2 = g(190.25, 40);
      return [{ name: 'belt, two trestles', charges: [
        { club: 'iron', x: 177.4, y: 18.4, z: 40.0 }, { club: 'iron', x: 182.25, y: g1 + 0.6, z: 40.0 }, { club: 'iron', x: 190.25, y: g2 + 0.6, z: 40.0 }] }];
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
  }
  return [];
}
