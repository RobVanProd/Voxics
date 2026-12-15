// Voxics web runtime: material table.
//
// Every voxel stores one byte: its material id. Structural numbers are game
// values tuned so ordinary buildings stand with margin and fail when their
// load paths are cut. They are not calibrated engineering data.

export type SoundKind = 'stone' | 'wood' | 'metal' | 'glass' | 'soil' | 'leaf';

export interface Material {
  id: number;
  name: string;
  /** sRGB 0..255 */
  color: [number, number, number];
  /** brightness jitter per voxel, 0..1 */
  jitter: number;
  /** kg per m^3 */
  density: number;
  /** terrain: never part of a falling structure */
  anchor: boolean;
  /** crushing capacity per voxel, newtons */
  compress: number;
  /** tensile capacity per voxel joint, newtons */
  tension: number;
  /** cantilever reach in voxels from a vertical load path */
  span: number;
  /** shatters as whole pane on any failure */
  brittle: boolean;
  transparent: boolean;
  emissive: boolean;
  /** impulse in N*s that breaks this voxel when struck */
  breakImpulse: number;
  sound: SoundKind;
  /** density relative to water < 1 floats */
  floats: boolean;
}

const mats: Material[] = [];

function def(name: string, color: [number, number, number], o: Partial<Material> = {}): number {
  const id = mats.length;
  mats.push({
    id, name, color,
    jitter: o.jitter ?? 0.06,
    density: o.density ?? 2000,
    anchor: o.anchor ?? false,
    compress: o.compress ?? 200e3,
    tension: o.tension ?? 3e3,
    span: o.span ?? 10,
    brittle: o.brittle ?? false,
    transparent: o.transparent ?? false,
    emissive: o.emissive ?? false,
    breakImpulse: o.breakImpulse ?? 400,
    sound: o.sound ?? 'stone',
    floats: o.floats ?? false,
  });
  return id;
}

const ground = { anchor: true, density: 1800, breakImpulse: 900, sound: 'soil' as SoundKind };

export const M = {
  AIR: def('air', [0, 0, 0], { density: 0 }),
  BEDROCK: def('bedrock', [62, 60, 64], { ...ground, breakImpulse: 1e9, sound: 'stone' }),
  ROCK: def('rock', [132, 128, 122], { ...ground, density: 2600, breakImpulse: 1600, sound: 'stone', jitter: 0.1 }),
  ROCK_DARK: def('dark rock', [98, 96, 98], { ...ground, density: 2700, breakImpulse: 1800, sound: 'stone', jitter: 0.1 }),
  CLIFF: def('sandstone', [176, 158, 128], { ...ground, density: 2300, breakImpulse: 1400, sound: 'stone', jitter: 0.09 }),
  DIRT: def('dirt', [124, 92, 62], { ...ground, jitter: 0.08 }),
  GRASS: def('grass', [102, 146, 68], { ...ground, jitter: 0.09 }),
  GRASS2: def('meadow', [124, 160, 76], { ...ground, jitter: 0.09 }),
  GRASS_DRY: def('dry grass', [160, 158, 92], { ...ground, jitter: 0.09 }),
  SAND: def('sand', [228, 208, 162], { ...ground, jitter: 0.05 }),
  SAND_WET: def('wet sand', [190, 170, 132], { ...ground, jitter: 0.05 }),
  GRAVEL: def('gravel', [152, 148, 140], { ...ground, jitter: 0.12 }),
  ASPHALT: def('asphalt', [70, 72, 76], { ...ground, jitter: 0.04 }),
  ROAD_LINE: def('road paint', [234, 228, 206], { ...ground, jitter: 0.03 }),
  COBBLE: def('cobbles', [150, 138, 124], { ...ground, jitter: 0.12 }),

  CONCRETE: def('concrete', [182, 178, 170], { density: 2400, compress: 520e3, tension: 40e3, span: 36, breakImpulse: 1100 }),
  CONCRETE_DARK: def('dark concrete', [136, 134, 130], { density: 2400, compress: 520e3, tension: 40e3, span: 36, breakImpulse: 1100 }),
  BRICK: def('brick', [168, 84, 62], { density: 1900, compress: 260e3, tension: 2e3, span: 12, breakImpulse: 700, jitter: 0.1 }),
  BRICK_DARK: def('dark brick', [126, 64, 50], { density: 1900, compress: 260e3, tension: 2e3, span: 12, breakImpulse: 700, jitter: 0.1 }),
  STONE: def('masonry', [196, 184, 160], { density: 2300, compress: 320e3, tension: 1.6e3, span: 9, breakImpulse: 900, jitter: 0.1 }),
  STONE_DARK: def('dark masonry', [150, 140, 124], { density: 2300, compress: 320e3, tension: 1.6e3, span: 9, breakImpulse: 900, jitter: 0.1 }),
  WOOD: def('timber', [152, 106, 66], { density: 560, compress: 70e3, tension: 9e3, span: 26, breakImpulse: 260, sound: 'wood', floats: true, jitter: 0.08 }),
  WOOD_DARK: def('dark timber', [98, 68, 46], { density: 600, compress: 80e3, tension: 10e3, span: 28, breakImpulse: 300, sound: 'wood', floats: true, jitter: 0.08 }),
  WOOD_PALE: def('pale boards', [204, 172, 126], { density: 520, compress: 60e3, tension: 8e3, span: 24, breakImpulse: 240, sound: 'wood', floats: true, jitter: 0.07 }),
  STEEL: def('steel', [90, 98, 110], { density: 3200, compress: 700e3, tension: 70e3, span: 60, breakImpulse: 2600, sound: 'metal', jitter: 0.04 }),
  RUST: def('rusted steel', [150, 86, 54], { density: 3200, compress: 500e3, tension: 40e3, span: 48, breakImpulse: 1800, sound: 'metal', jitter: 0.1 }),
  STEEL_YELLOW: def('crane yellow', [222, 172, 44], { density: 3200, compress: 700e3, tension: 70e3, span: 60, breakImpulse: 2600, sound: 'metal', jitter: 0.04 }),
  STEEL_RED: def('signal red', [178, 58, 48], { density: 3200, compress: 700e3, tension: 70e3, span: 60, breakImpulse: 2600, sound: 'metal', jitter: 0.04 }),
  GLASS: def('glass', [176, 220, 232], { density: 2500, compress: 40e3, tension: 1e3, span: 10, brittle: true, transparent: true, breakImpulse: 60, sound: 'glass', jitter: 0.0 }),
  TILE: def('roof tile', [188, 90, 60], { density: 1700, compress: 60e3, tension: 2.5e3, span: 16, breakImpulse: 300, jitter: 0.1 }),
  SLATE: def('slate', [74, 82, 98], { density: 1800, compress: 60e3, tension: 2.5e3, span: 16, breakImpulse: 320, jitter: 0.08 }),
  PLASTER_W: def('whitewash', [238, 232, 220], { density: 1900, compress: 240e3, tension: 3e3, span: 12, breakImpulse: 650, jitter: 0.04 }),
  PLASTER_PINK: def('pink plaster', [232, 168, 158], { density: 1900, compress: 240e3, tension: 3e3, span: 12, breakImpulse: 650, jitter: 0.04 }),
  PLASTER_YELLOW: def('yellow plaster', [238, 204, 124], { density: 1900, compress: 240e3, tension: 3e3, span: 12, breakImpulse: 650, jitter: 0.04 }),
  PLASTER_BLUE: def('blue plaster', [126, 170, 204], { density: 1900, compress: 240e3, tension: 3e3, span: 12, breakImpulse: 650, jitter: 0.04 }),
  PLASTER_MINT: def('mint plaster', [150, 206, 178], { density: 1900, compress: 240e3, tension: 3e3, span: 12, breakImpulse: 650, jitter: 0.04 }),
  PLASTER_OCHRE: def('ochre plaster', [214, 150, 88], { density: 1900, compress: 240e3, tension: 3e3, span: 12, breakImpulse: 650, jitter: 0.04 }),
  LEAVES: def('leaves', [72, 124, 56], { density: 60, compress: 20e3, tension: 2e3, span: 14, breakImpulse: 80, sound: 'leaf', floats: true, jitter: 0.14 }),
  LEAVES_DARK: def('pine needles', [46, 92, 52], { density: 60, compress: 20e3, tension: 2e3, span: 14, breakImpulse: 80, sound: 'leaf', floats: true, jitter: 0.14 }),
  PALM: def('palm frond', [100, 154, 58], { density: 60, compress: 20e3, tension: 2e3, span: 16, breakImpulse: 80, sound: 'leaf', floats: true, jitter: 0.12 }),
  HEDGE: def('hedge', [60, 106, 52], { density: 120, compress: 20e3, tension: 2e3, span: 10, breakImpulse: 90, sound: 'leaf', floats: true, jitter: 0.16 }),
  FLOWER_R: def('red flowers', [214, 66, 74], { density: 250, compress: 20e3, tension: 2e3, span: 6, breakImpulse: 60, sound: 'leaf', floats: true, jitter: 0.12 }),
  FLOWER_Y: def('yellow flowers', [242, 206, 74], { density: 250, compress: 20e3, tension: 2e3, span: 6, breakImpulse: 60, sound: 'leaf', floats: true, jitter: 0.12 }),
  LAMP: def('lamp', [255, 226, 160], { density: 1200, compress: 40e3, tension: 4e3, span: 8, emissive: true, breakImpulse: 120, sound: 'glass', jitter: 0 }),
  AWNING_R: def('red canvas', [200, 66, 58], { density: 400, compress: 10e3, tension: 4e3, span: 16, breakImpulse: 80, sound: 'wood', floats: true, jitter: 0.03 }),
  AWNING_B: def('blue canvas', [58, 108, 168], { density: 400, compress: 10e3, tension: 4e3, span: 16, breakImpulse: 80, sound: 'wood', floats: true, jitter: 0.03 }),
  SHEET: def('sheet metal', [150, 156, 162], { density: 900, compress: 60e3, tension: 14e3, span: 24, breakImpulse: 420, sound: 'metal', jitter: 0.05 }),
  SHEET_GREEN: def('green sheet', [86, 128, 104], { density: 900, compress: 60e3, tension: 14e3, span: 24, breakImpulse: 420, sound: 'metal', jitter: 0.05 }),
  PAINT_W: def('white paint', [242, 242, 238], { density: 2000, compress: 260e3, tension: 6e3, span: 20, breakImpulse: 700, jitter: 0.02 }),
  PAINT_R: def('red paint', [196, 52, 46], { density: 2000, compress: 260e3, tension: 6e3, span: 20, breakImpulse: 700, jitter: 0.02 }),
  BLACK: def('rubber', [34, 34, 38], { density: 1100, compress: 100e3, tension: 20e3, span: 20, breakImpulse: 800, jitter: 0.02 }),
  HULL_W: def('hull white', [236, 236, 230], { density: 500, compress: 100e3, tension: 20e3, span: 30, breakImpulse: 600, sound: 'wood', floats: true, jitter: 0.02 }),
  HULL_B: def('hull blue', [52, 96, 150], { density: 500, compress: 100e3, tension: 20e3, span: 30, breakImpulse: 600, sound: 'wood', floats: true, jitter: 0.03 }),
  HULL_R: def('hull red', [176, 60, 50], { density: 500, compress: 100e3, tension: 20e3, span: 30, breakImpulse: 600, sound: 'wood', floats: true, jitter: 0.03 }),
  CHARGE: def('charge', [220, 40, 40], { density: 1000, emissive: true, jitter: 0 }),
  TARGET_MARK: def('marker', [250, 200, 60], { density: 1000, emissive: true, jitter: 0 }),
  STONE_RED: def('red stone', [170, 104, 82], { density: 2300, compress: 320e3, tension: 1.6e3, span: 9, breakImpulse: 900, jitter: 0.1 }),
  WINDOW_DARK: def('window', [52, 66, 80], { density: 2500, compress: 40e3, tension: 1e3, span: 10, brittle: true, breakImpulse: 60, sound: 'glass', jitter: 0.06 }),
  COPPER: def('verdigris', [96, 166, 150], { density: 2500, compress: 200e3, tension: 20e3, span: 30, breakImpulse: 900, sound: 'metal', jitter: 0.06 }),
  POOL: def('pool water', [96, 196, 222], { ...ground, transparent: true, density: 1000, breakImpulse: 1e9, jitter: 0.02 }),
  WHEAT: def('wheat', [218, 184, 92], { ...ground, jitter: 0.12, sound: 'leaf' }),
  LAVENDER: def('lavender', [150, 120, 196], { ...ground, jitter: 0.14, sound: 'leaf' }),
  FIELD_LINE: def('field line', [240, 240, 232], { ...ground, jitter: 0.02 }),
  TILE_FLOOR: def('tiles', [214, 208, 196], { ...ground, jitter: 0.05 }),
  THATCH: def('thatch', [176, 150, 92], { density: 300, compress: 20e3, tension: 2e3, span: 14, breakImpulse: 80, sound: 'leaf', floats: true, jitter: 0.14 }),
  BRASS: def('brass', [206, 170, 80], { density: 3000, compress: 300e3, tension: 40e3, span: 30, breakImpulse: 1500, sound: 'metal', jitter: 0.04 }),
  STEEL_W: def('white steel', [234, 236, 238], { density: 3200, compress: 700e3, tension: 70e3, span: 60, breakImpulse: 2600, sound: 'metal', jitter: 0.03 }),
  CONCRETE_OLD: def('tired concrete', [200, 190, 172], { density: 2400, compress: 120e3, tension: 14e3, span: 30, breakImpulse: 800, jitter: 0.08 }),
};

export const MATERIALS: readonly Material[] = mats;
export const MATERIAL_COUNT = mats.length;

/** g/m^3 -> kg per voxel for a 0.25 m voxel */
export const VOXEL_VOLUME = 0.25 * 0.25 * 0.25;

/** per-id fast tables */
export const massOf = new Float32Array(256);
export const isAnchor = new Uint8Array(256);
export const isTransparent = new Uint8Array(256);
export const isBrittle = new Uint8Array(256);
export const compressOf = new Float32Array(256);
export const tensionOf = new Float32Array(256);
export const spanOf = new Uint8Array(256);
export const breakImpulseOf = new Float32Array(256);
export const floatsOf = new Uint8Array(256);

for (const m of mats) {
  massOf[m.id] = m.density * VOXEL_VOLUME;
  isAnchor[m.id] = m.anchor ? 1 : 0;
  isTransparent[m.id] = m.transparent ? 1 : 0;
  isBrittle[m.id] = m.brittle ? 1 : 0;
  compressOf[m.id] = m.compress;
  tensionOf[m.id] = m.tension;
  spanOf[m.id] = Math.min(255, m.span);
  breakImpulseOf[m.id] = m.breakImpulse;
  floatsOf[m.id] = m.floats ? 1 : 0;
}

/** sRGB bytes plus jitter byte, decoded to linear in the shaders */
export const paletteRGBJ = new Uint8Array(256 * 4);
for (const m of mats) {
  paletteRGBJ[m.id * 4 + 0] = m.color[0];
  paletteRGBJ[m.id * 4 + 1] = m.color[1];
  paletteRGBJ[m.id * 4 + 2] = m.color[2];
  paletteRGBJ[m.id * 4 + 3] = Math.round(m.jitter * 255);
}

export function materialName(id: number): string {
  return mats[id]?.name ?? 'unknown';
}
