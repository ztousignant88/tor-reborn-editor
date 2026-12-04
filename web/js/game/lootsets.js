import { isXlce, parseXlce, view } from '../lib/pakd.js';
import { gameRulesModel } from './gamerules.js';
import { treasureFields } from './stagefields.js';

function tableAt(dat, index, stride) {
  const bytes = dat.pakd.entries[index]?.data;
  if (!bytes || !isXlce(bytes)) return null;
  const table = parseXlce(bytes);
  const header = view(bytes).getUint32(8, true);
  return table.rowSize === stride && header >= 16 && header + stride * table.count <= bytes.length ? table : null;
}

function luckBands(dat) {
  const bands = ['Low Luck', 'Middle Luck', 'High Luck'];
  try {
    const rules = gameRulesModel(dat);
    const middle = rules.read(162), high = rules.read(161);
    if (middle > 0 && middle < high) return ['Luck 0–' + (middle - 1), 'Luck ' + middle + '–' + (high - 1), 'Luck ' + high + '+'];
  } catch { /* The loot archive can also be inspected without a supported Game Rules table. */ }
  return bands;
}

export function lootSetModel(dat, tables) {
  const loot = tableAt(dat, 44, 24);
  if (!loot?.count) return null;
  const count = Math.min(256, loot.count);
  const bands = luckBands(dat);
  const stages = tableAt(dat, 17, 230);
  const uses = new Uint32Array(256);
  if (stages) {
    for (let stage = 1; stage < stages.count; stage++) {
      const row = stages.row(stage);
      for (const fields of treasureFields) uses[row[fields[3].at]]++;
    }
  }
  const itemName = id => id ? tables.itemName(id) || 'Item #' + id : 'No item';
  function describe(id) {
    if (!Number.isInteger(id) || id <= 0 || id >= count) return null;
    const row = view(loot.row(id));
    const items = Array.from({length: 12}, (_, i) => row.getUint16(i * 2, true));
    const spots = stages ? uses[id] : null;
    const tags = [spots === 0 && 'Unused', !items.some(Boolean) && 'Empty'].filter(Boolean);
    const name = ['Set ' + id, ...tags].join(' · ');
    const preview = bands.map((band, i) => band + ' · ' + items.slice(i * 4, i * 4 + 4).map(itemName).join(', ')).join('\n');
    return { id, name, preview, items, spots };
  }
  function write(id, slot, item) {
    if (!Number.isInteger(id) || id <= 0 || id >= count || !Number.isInteger(slot) || slot < 0 || slot >= 12 ||
        !Number.isInteger(item) || item < 0 || item > 65535) throw new Error('Invalid loot set, reward slot or item.');
    const row = view(loot.row(id));
    if (row.getUint16(2 * slot, true) === item) return false;
    row.setUint16(2 * slot, item, true);
    return true;
  }
  const options = () => Array.from({length: count - 1}, (_, i) => describe(i + 1));
  return { count, bands, describe, options, write, itemName };
}
