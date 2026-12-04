import { isXlce, parseXlce, view } from '../lib/pakd.js';
import { GAME_RULES } from './game-rule-catalog.js';
import { BUFF_CARDS, dropParameter, strengthParameter } from './buffcards.js';

export { GAME_RULES };
const byId = new Map(GAME_RULES.map(rule => [rule.id, rule]));
export const cardOwner = new Map();
for (const card of BUFF_CARDS) {
  for (const param of [strengthParameter(card.id), dropParameter(card)].filter(Boolean)) {
    cardOwner.set(param.index, card.id);
  }
}

export function searchRules(query) {
  const term = query.trim().toLowerCase();
  if (/^#?\d+$/.test(term)) {
    const rule = byId.get(Number(term.replace('#', '')));
    return rule ? [rule] : [];
  }
  const words = term.split(/\s+/);
  return GAME_RULES.filter(rule => {
    const text = [rule.topic, rule.name, rule.confidence, '#' + rule.id].join(' ').toLowerCase();
    return words.every(word => text.includes(word));
  });
}

// Percent damage multipliers can exceed 100. Probability fields cannot.
// Values stored in narrower runtime counters use their consumer's width.
function limits(rule) {
  const id = rule.id;
  if (rule.topic === 'Used in PSP version') return [-2147483648, 2147483647];
  if (id === 259 || id === 258) return null;
  if (id === 260) return [1, 99];
  if (id === 263 || id === 170 || id === 171) return [-32768, 32767];
  if ([262,264,23].includes(id) || id >= 13 && id <= 22) return [0, 32767];
  if (rule.confidence !== 'Mapped' || cardOwner.has(id)) return null;
  if ([7, 24, 93, 94, 124, 125, 126, 127, 165, 172, 173, 174, 182, 183, 212, 213, 214, 234, 300].includes(id) ||
      (id >= 153 && id <= 160) || (id >= 280 && id <= 287)) return [0, 100];
  if (id >= 243 && id <= 246) return [1, 8];
  if (id === 301) return [1, 255];
  if (id === 302) return [1, 32767];
  if ([6, 26, 28, 29, 30, 31, 32, 163, 206].includes(id)) return [1, 32767];
  if (id === 25) return null; // Rank storage and equipment have their own limits.
  if (id >= 267 && id <= 274) return [id === 267 || id === 269 ? 1 : 0, 32767];
  if ([198,199,200,201,195,193,196,130,131,161,162].includes(id)) return [0, 255];
  if ([43, 80, 98, 99, 100, 101, 175, 176, 187, 192].includes(id)) return [-100, 100];
  if (id === 265) return [1, 99];
  if (id >= 288 && id <= 299) return [0, 255];
  if ([41, 42, 58, 59, 184, 185, 186, 188, 189, 190, 191].includes(id)) return [0, 32];
  if (id >= 107 && id <= 123 || id >= 275 && id <= 278 ||
      ['Damage', 'Defense', 'HP and MP'].includes(rule.topic) || [44, 316, 317].includes(id)) return [0, 32767];
  if ([36, 37, 62, 233, 215, 216].includes(id)) return [0, 32767];
  return null;
}

export function gameRulesModel(dat) {
  const bytes = dat.pakd.entries[52]?.data;
  if (!bytes || !isXlce(bytes)) throw new Error('Game Rules table is missing.');
  const table = parseXlce(bytes);
  const header = view(bytes).getUint32(8, true);
  if (table.rowSize !== 4 || table.count < 318 || header + table.count * 4 > bytes.length)
    throw new Error('Unsupported Game Rules table layout.');
  const read = id => view(table.row(id)).getInt32(0, true);
  function experimental(id) {
    return byId.has(id) && id !== 259 && !cardOwner.has(id) && limits(byId.get(id)) === null;
  }
  function bounds(id) {
    if (!byId.has(id) || id === 259 || cardOwner.has(id)) return null;
    return limits(byId.get(id)) ?? [-2147483648, 2147483647];
  }
  function write(id, value) {
    const range = bounds(id);
    if (!range) throw new Error('This rule is for reference here.');
    if (!Number.isInteger(value) || value < range[0] || value > range[1])
      throw new Error('Enter a whole number between ' + range.join(' and ') + '.');
    if (id === 306 && value >= read(308) || id === 308 && value <= read(306))
      throw new Error('The upper damage threshold must exceed the lower damage threshold.');
    if (id === 316 && value > read(317) || id === 317 && value < read(316))
      throw new Error('Velocity Shift minimum must be at most its maximum.');
    if (value === read(id)) return false;
    view(table.row(id)).setInt32(0, value, true);
    return true;
  }
  return { read, bounds, write, experimental };
}

