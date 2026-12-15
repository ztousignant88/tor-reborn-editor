// Card objective fallback, as the loader applies it in game
// (loader-source/steam/modules/card_objectives.c). With buff card spawns off and
// "Replace buff card objectives" on, each "Obtain a buff card." pairing gets the
// first listed objective that no battle showing that pairing already lists. Only
// the objective changes: the reward and the pairing (the save's completion bit) stay.
import {view} from '../lib/pakd.js';
import {CARD_CONDITION} from './randombattles.js';

export const CARD_REPLACEMENTS_DEFAULT = [3, 9];
export const CARD_REPLACEMENTS_MAX = 4;

/** The replacement list in force for a Menu controls value, or null when nothing is replaced. */
export function cardReplacementList(value) {
  if (!value?.disableBuffCardSpawns || !value.cardObjectiveReplace) return null;
  const list = Array.isArray(value.cardObjectiveReplacements) ? value.cardObjectiveReplacements : CARD_REPLACEMENTS_DEFAULT;
  return list.length ? list : null;
}

/** Pairing id -> replacement condition (null: every listed objective is already shown there).
 * data is a ConditionsData. Follows the loader: pools count only when a stage uses them,
 * and pairings are taken in order, each seeing the replacements made before it. */
export function cardReplacements(data, list) {
  const [stages, pools, pairs, conditions] = [17, 67, 68, 69].map((n) => data.tables[n]);
  const used = new Set();
  for (let stage = 0; stage < stages.count; stage++) {
    const v = view(stages.row(stage));
    for (let k = 0; k < 5; k++) {
      const pool = v.getUint16(0x30 + 2 * k, true);
      if (pool && pool < pools.count) used.add(pool);
    }
  }
  const members = [...used].map((pool) => {
    const v = view(pools.row(pool));
    return Array.from({length: 10}, (_, i) => v.getUint16(2 + 2 * i, true)).filter((id) => id && id < pairs.count);
  });
  const now = new Map();
  const condition = (id) => now.get(id) ?? pairs.row(id)[0];
  const result = new Map();
  for (let pair = 1; pair < pairs.count; pair++) {
    if (pairs.row(pair)[0] !== CARD_CONDITION) continue;
    const shown = new Set();
    for (const ids of members) if (ids.includes(pair)) for (const other of ids) if (other !== pair) shown.add(condition(other));
    const pick = list.find((c) => c < conditions.count && !shown.has(c)) ?? null;
    result.set(pair, pick);
    if (pick !== null) now.set(pair, pick);
  }
  return result;
}

/** How many card objectives become each listed objective, and how many stay. */
export function cardReplacementCounts(data, list) {
  const counts = new Map(list.map((c) => [c, 0]));
  let kept = 0;
  for (const pick of cardReplacements(data, list).values()) {
    if (pick === null) kept++;
    else counts.set(pick, counts.get(pick) + 1);
  }
  return {counts, kept};
}
