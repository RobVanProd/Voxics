// Demolition "clubs": the charges a player chooses between. Each placed and
// fired charge is one stroke.

export interface Club {
  id: string;
  name: string;
  key: string;
  radius: number; // metres
  power: number; // impulse scale for nearby debris
  push: number; // directional kick along the aim (wedge)
  blurb: string;
  color: number;
}

export const CLUBS: Club[] = [
  { id: 'driver', name: 'Driver', key: '1', radius: 1.45, power: 26000, push: 0, blurb: 'Big blast. Clears a column or a wall bay.', color: 0xff5a3c },
  { id: 'iron', name: 'Iron', key: '2', radius: 0.85, power: 12000, push: 0, blurb: 'Medium charge for a pier, a leg or a corner.', color: 0xffa23c },
  { id: 'wedge', name: 'Wedge', key: '3', radius: 0.55, power: 6000, push: 34000, blurb: 'Small cut plus a hard shove away from you.', color: 0x6ad0ff },
  { id: 'putter', name: 'Putter', key: '4', radius: 0.36, power: 2500, push: 0, blurb: 'Precise nick for beams, cables and glass.', color: 0xb8ff6a },
];
