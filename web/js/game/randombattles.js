// PSP random battles. Reborn kept the PSP's random-battle bank (event_data
// entries 10-12: one rule per place, rule order = task order) but removed
// the roll that starts it; the Steam loader module modules/random_encounters.c
// rolls it again. Stages 250, 486, 488 and 489 are empty in Reborn and are
// restored by that module at run time from the PSP rows.
// task: bank C task; place: world-map place; map: system_data map number;
// file: the stage's unit file; chance: the PSP chance (Reborn sets it to 0).

export const CARD_CONDITION = 2;
export const HIDDEN_CONDITIONS = [12, 15, 16, 70];

export const RANDOM_BATTLES = [
  {task: 1, place: 2, stage: 211, map: 74, file: 'entry_unit_559', chance: 25},
  {task: 2, place: 3, stage: 212, map: 72, file: 'entry_unit_562', chance: 25},
  {task: 3, place: 4, stage: 213, map: 66, file: 'entry_unit_565', chance: 20},
  {task: 4, place: 8, stage: 214, map: 124, file: 'entry_unit_568', chance: 20},
  {task: 5, place: 10, stage: 215, map: 64, file: 'entry_unit_571', chance: 20},
  {task: 6, place: 12, stage: 216, map: 73, file: 'entry_unit_574', chance: 15},
  {task: 7, place: 14, stage: 217, map: 70, file: 'entry_unit_577', chance: 20},
  {task: 8, place: 16, stage: 250, map: 126, file: 'entry_unit_686', chance: 20, restored: true},
  {task: 9, place: 17, stage: 218, map: 75, file: 'entry_unit_580', chance: 20},
  {task: 10, place: 18, stage: 219, map: 76, file: 'entry_unit_583', chance: 15},
  {task: 11, place: 19, stage: 220, map: 68, file: 'entry_unit_586', chance: 15},
  {task: 12, place: 22, stage: 221, map: 78, file: 'entry_unit_589', chance: 20},
  {task: 13, place: 24, stage: 222, map: 71, file: 'entry_unit_592', chance: 15},
  {task: 14, place: 29, stage: 223, map: 77, file: 'entry_unit_595', chance: 20},
  {task: 15, place: 34, stage: 489, map: 112, file: 'entry_unit_1403', chance: 20, restored: true},
  {task: 16, place: 40, stage: 224, map: 83, file: 'entry_unit_598', chance: 15},
  {task: 17, place: 41, stage: 225, map: 79, file: 'entry_unit_601', chance: 20},
  {task: 18, place: 46, stage: 488, map: 80, file: 'entry_unit_1400', chance: 20, restored: true,
    rule: 'Templars: offered instead of the normal battle late in the story, in heavy weather (level 4 or 5).'},
  {task: 19, place: 46, stage: 226, map: 80, file: 'entry_unit_604', chance: 20},
  {task: 20, place: 48, stage: 227, map: 81, file: 'entry_unit_607', chance: 20},
  {task: 21, place: 49, stage: 486, map: 82, file: 'entry_unit_1394', chance: 25, restored: true,
    rule: 'Kraken: offered instead of the normal battle late in the story, when the weather is level 1.'},
  {task: 22, place: 49, stage: 228, map: 82, file: 'entry_unit_610', chance: 25},
];

export const RANDOM_PLACES = [...new Set(RANDOM_BATTLES.map(battle => battle.place))];
export const RANDOM_STAGES = new Set(RANDOM_BATTLES.map(battle => battle.stage));
export const RESTORED_STAGES = new Set(RANDOM_BATTLES.filter(battle => battle.restored).map(battle => battle.stage));

export const randomBattleDefaults = () => ({
  pspChance: true, chance: 25, places: [...RANDOM_PLACES], partyLevel: true, levelBonus: 0,
  retreat: true, pspBattles: true, enemySkills: true, enemyElements: true, bonusObjectives: true,
  bonusCondition: 2, bonusReward: 80, fallbackCondition: 3, fallbackReward: 80,
  bonusExtra: [], bonusShown: 1, smartEncounters: false,
  fromStart: false, ignoreWeather: false, logOnly: false, crashLog: false,
});

/** A restored stage that is still empty in the battle data (no roster). */
export const restoredAndEmpty = (stage, row) =>
  RESTORED_STAGES.has(stage) && !(row[0x28] | (row[0x29] << 8));

/** True when two sets of random battle values differ (key order ignored, defaults filled in). */
export const randomBattleValuesChanged = (a, b) => {
  const left = {...randomBattleDefaults(), ...(a ?? {})}, right = {...randomBattleDefaults(), ...(b ?? {})};
  return Object.keys(randomBattleDefaults()).some(key => JSON.stringify(left[key]) !== JSON.stringify(right[key]));
};
