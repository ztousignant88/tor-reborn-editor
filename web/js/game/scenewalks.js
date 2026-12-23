// Can a unit walk from one tile to another in a cutscene? The same search as the game's own
// (exe 0x3249F0 -> 0x325E80, the walk commands 95 and 97): four directions, up to 2 height
// levels up or 3 down, and over a single tile the unit can't stand on when the ground beyond it
// is no higher. A tile outside the map counts as height 0, an object on a tile as 3 levels more.
// Tiles of record kind 3 (door and wall tops in the game's rooms, where its own scenes walk people
// in and out in spite of the height) count as open here, so a walk is never called impossible
// because of one. Without a route the game skips the walk. It follows a route for at most 24 tiles in one walk,
// waypoints included.
import { loadDat } from './datfile.js';
import { parseXlce } from '../lib/pakd.js';

export const WALK_LIMIT = 24;
const TERRAIN_ENTRY = 24; // battle_data_release.dat: terrain kinds x move types (cost, -1 = can't enter)
const DIRS = [[1, 0], [-1, 0], [0, 1], [0, -1]];

let terrain = null;
/** Terrain kind -> { closed: no walker can enter it, low: a drop } */
export function loadWalkTerrain() {
  terrain ??= loadDat('battle/battle_data_release.dat').then((dat) => {
    const table = parseXlce(dat.pakd.entries[TERRAIN_ENTRY].data);
    if (table.rowSize !== 34) throw new Error('unexpected terrain table');
    // a scene moves its cast as walkers (1), or waders (5) when the script asks for it
    return Array.from({ length: table.count }, (_, i) => { const row = table.row(i); return { closed: row[1] > 127 && row[5] > 127, low: row[15] !== 0 }; });
  }).catch((error) => { terrain = null; throw error; });
  return terrain;
}

/** The number of tiles walked from `from` to `to` ([x, y]), or null without a route. `kinds[tile.surface]` is the terrain kind. */
export function walkLength(grid, kinds, rules, from, to) {
  if (from[0] === to[0] && from[1] === to[1]) return 0;
  const at = (x, y) => {
    const tile = grid.tileAt(x, y);
    if (!tile) return { h: 0, gap: false };
    if (tile.kind === 3) return { h: tile.height, gap: false, open: true };
    if (tile.object !== null) return { h: tile.height + 3, gap: false };
    const rule = rules[kinds?.[tile.surface]];
    return rule?.closed ? { h: tile.height - (rule.low ? 1 : 0), gap: true } : { h: tile.height, gap: false };
  };
  const key = (x, y) => (x + 16) * 64 + y + 16, goal = key(...to);
  const seen = new Map([[key(...from), 0]]);
  for (let queue = [from]; queue.length;) {
    const next = [];
    for (const [cx, cy] of queue) {
      const { h: here, open } = at(cx, cy), steps = seen.get(key(cx, cy)) + 1;
      for (const [dx, dy] of DIRS) {
        let x = cx + dx, y = cy + dy;
        if (x < -16 || y < -16 || x >= 47 || y >= 47) continue;
        const near = at(x, y);
        if (near.gap) {
          x += dx; y += dy;
          const beyond = at(x, y).h;
          if (here <= near.h || beyond < near.h || here < beyond || beyond < here - 3) continue;
        } else if (!open && !near.open && (here > near.h ? here - near.h > 3 : near.h - here > 2)) continue;
        const k = key(x, y);
        if (seen.has(k)) continue;
        seen.set(k, steps);
        if (k === goal) return steps;
        next.push([x, y]);
      }
    }
    queue = next;
  }
  return null;
}
