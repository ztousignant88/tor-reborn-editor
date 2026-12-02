import { isXlce, parseXlce, view } from '../lib/pakd.js';
import { buffCardArt } from './cardart.js';

const names = [
  'Physical Attack', 'Magic Attack', 'Critical Rate', 'Air Card', 'Earth Card',
  'Lightning Card', 'Water Card', 'Fire Card', 'Ice Card', 'Light Card', 'Dark Card',
  'HP Regen Card', 'MP Recovery', 'Reset Card', 'Auto Skill', 'Random Card',
];

// Battle records store 1-based IDs. The engine and localized texts use 0-based IDs.
export const BUFF_CARDS = names.map((name, index) => ({ id: index + 1, name, index }));
const stockStarting = new Set([1, 2, 3, 13, 15]);
const pickupOnly = new Set([14, 16]);

export function cardTextKey(card, suffix) {
  return `BUFFCARDTEXT_LC_BUFFCARD_${String(card.index).padStart(3, '0')}_${suffix}`;
}

export function cardOptions(text, scope, current = 0) {
  const options = BUFF_CARDS.filter(({ id }) => scope === 'starting'
    ? stockStarting.has(id) : scope === 'battle' ? !pickupOnly.has(id) || id === current : true);
  return [{ id: 0, name: 'None' }, ...options.map(card => ({
    id: card.id,
    name: text?.(cardTextKey(card, 'NAME')) || card.name,
    art: () => buffCardArt(card.id),
  }))];
}

// ParamData indices, traced from the native card counters and periodic drop routine.
const strength = {
  1: { index: 0xca, label: 'Physical damage bonus per card (%)', stock: 50, max: 100 },
  2: { index: 0xcb, label: 'Magic damage bonus per card (%)', stock: 50, max: 100 },
  3: { index: 0xd1, label: 'Critical chance bonus per card (percentage points)', stock: 33, max: 100 },
  12: { index: 0xcc, label: 'Base HP recovery per card (% of max HP)', stock: 10, max: 100 },
  13: { index: 0xcf, label: 'MP recovery rate bonus per card', stock: 2, max: 100 },
  15: { index: 0xd0, label: 'Auto skill trigger bonus per card (percentage points)', stock: 30, max: 100 },
};

export function strengthParameter(id) {
  if (id >= 4 && id <= 11) {
    return { index: 0xeb + id - 4, label: 'Elemental damage bonus per card (%)', stock: 20, max: 100 };
  }
  return strength[id] ?? null;
}

const DROP_FIRST = 0xd9;
const STOCK_DROPS = [20, 10, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10, 5, 40, 0];
const WEIGHT_LIMIT = 32767;

export function dropParameter(card) {
  return { index: DROP_FIRST + card.index, label: 'Battlefield spawn weight', stock: STOCK_DROPS[card.index], max: WEIGHT_LIMIT };
}

export function buffCardParameters(dat) {
  const data = dat.pakd.entries[52]?.data;
  if (!data || !isXlce(data)) throw new Error('The battle parameter table is unavailable.');
  const table = parseXlce(data);
  if (table.rowSize !== 4 || table.count <= 0xf2) throw new Error('The battle parameter table has an unsupported layout.');
  const read = index => view(table.row(index)).getInt32(0, true);
  return {
    read,
    write(parameter, value) {
      if (!Number.isInteger(value) || value < 0 || value > parameter.max) {
        throw new Error('Enter a whole number from 0 to ' + parameter.max + '.');
      }
      if (parameter.index >= DROP_FIRST && parameter.index < DROP_FIRST + BUFF_CARDS.length) {
        const total = BUFF_CARDS.reduce((sum, card) => {
          const index = DROP_FIRST + card.index;
          return sum + (index === parameter.index ? value : read(index));
        }, 0);
        if (total > WEIGHT_LIMIT) throw new Error('Combined spawn weights must fit in the game’s 15-bit random range.');
      }
      if (read(parameter.index) === value) return false;
      view(table.row(parameter.index)).setInt32(0, value, true);
      return true;
    },
  };
}
