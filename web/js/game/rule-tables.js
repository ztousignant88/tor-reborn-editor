import { isXlce, parseXlce, view } from '../lib/pakd.js';
import {scriptConditions} from './script-conditions.js';
import { skillRulePage } from './action-skill-rules.js';
import { STATUS_NAMES } from './aistatusnames.js';
import { ADD_SKILL_STATE, EFFECT_OPERATIONS, REMOVE_SKILL_STATE } from './legacyfields.js';
import { GAME_RULES } from './game-rule-catalog.js';

const number = (at, label, extras = {}) => ({ at, label, ...extras });
const toggle = (at, label) => number(at, label, { choices: [[0, 'No'], [1, 'Yes']] });
const names = values => values.map((v, i) => [i, v]).filter(([, v]) => v);
const townNames = ['', 'Brigantys', 'Port Asyton', 'Coritanae', 'Balmamusa', 'Phidoch Castle', 'Krysaro', 'Rhime', 'Almorica Castle', 'Golyat', 'Barnicia Castle', 'Oeram', 'Heim', 'Grimsby', 'Port Omish', '', 'Deneb’s Shop', 'Palace of the Dead shop 1', 'Palace of the Dead shop 2', 'Palace of the Dead shop 3'];
const ordinaryTowns = names(townNames).filter(([id]) => id <= 14);
const monsters = ['Cloud Dragon', 'Earth Dragon', 'Thunder Dragon', 'Flood Dragon', 'Flame Dragon', 'Frost Dragon', 'Arc Dragon', 'Dark Dragon', 'Hydra', 'Clay Golem', 'Stone Golem', 'Iron Golem', 'Baldur Golem', 'Gryphon', 'Cockatrice', 'Octopus', 'Cyclops'];
const weaponTypes = ['Fist', 'Dagger', 'Sword', 'Two-handed sword', 'Axe', '', 'Spear', 'Hammer', '', 'Katana', 'Two-handed katana', 'Cudgel', '', 'Whip', 'Spellbook', 'Instrument', 'Blowgun', 'Bow', 'Crossbow', 'Fusil', 'Thrown', 'Shield'];
const schools = ['Air', 'Earth', 'Lightning', 'Water', 'Fire', 'Ice', 'Light', 'Dark', 'Draconic magic', 'Necromancy', 'Ninjutsu', 'War dances', 'Songs'];
const objectiveKinds = names(['', 'Defeat all enemies (unused)', 'Single-hit damage threshold', 'Enemies knocked back (Likely)', 'Buff cards held (Likely)', 'Destroy all objects (experimental)', 'Perfect-accuracy hits (Likely)', 'Win without incapacitation', 'Multi-tile attacks (Likely)', 'Unused victory check (partial)', 'Win before counter threshold (Likely)', 'Win without a tagged action', 'Tagged class, action or skill state', 'Maximum Chariot uses', 'Story flag set']);
const skillStateName = (ed, id, row) => {
  const stockText = view(row).getUint16(0,true) - 3408;
  return ed.editText('SKILLSTATUSTEXT_LC_STATUS_' + String(stockText).padStart(3,'0') + '_NAME') || 'Action state ' + id;
};

// These rows lost their glyph assignments in Reborn. The PSP status table
// identifies the original glyphs, which still ship in Reborn's icon banks.
const LEGACY_STATUS_GLYPHS = new Map([
  [6, 88], [7, 89], [8, 90], [12, 14], [13, 15],
  [16, 18], [19, 21], [20, 22], [25, 27], [34, 36],
]);

export function statusGlyph(id, row) {
  return row[0x73] || LEGACY_STATUS_GLYPHS.get(id) || 0;
}

export function skillsByActiveState(tables) {
  const byState = new Map();
  const { skill, effect } = tables;
  for (let id = 1; id < skill.count; id++) {
    const effectId = view(skill.row(id)).getUint16(4, true);
    if (!effectId || effectId >= effect.count) continue;
    const row = effect.row(effectId);
    for (const offset of EFFECT_OPERATIONS) {
      if (row[offset] !== ADD_SKILL_STATE) continue;
      const state = view(row).getUint16(offset + 2, true);
      if (!state) continue;
      if (!byState.has(state)) byState.set(state, new Set());
      byState.get(state).add(id);
    }
  }
  return byState;
}

export const TABLE_PAGES = [
  { title: 'Status effects', entry: 26, width: 126, first: 1, art: 'status', name: (_, id) => STATUS_NAMES[id] || 'Status ' + id,
    about: 'These settings affect every source of the status. Statuses using the same timer slot share its timer.',
    fields: (id, row) => [
      number(0, 'Duration clock', { choices: names(['No timer', 'Unit turns', 'Elapsed battle time']) }),
      number(1, 'Shared timer slot', { max:26 }), number(6, 'Duration in selected clock units'),
      ...([15,33,86,87].includes(id) ? [number(4, 'Amount per tick (% of max HP)'), number(5, 'Random spread per tick'), number(2, 'Interval between ticks', { min:1 })] : []),
      ...(id===88 ? [number(4,'Levels lost')] : []),
      toggle(7, 'Clears on damage'), toggle(10, 'Beneficial status'), toggle(11, 'Harmful status'),
      toggle(12, 'Special unit immunity'), toggle(13, 'Enemy boss immunity'), toggle(16, 'Hide status icon'),
    ] },
  { title: 'Terrain rules', entry: 24, width: 34, first: 0,
    name: (ed,id,row) => ed.editText('PANELTEXT_LC_PANEL_' + String(view(row).getUint16(30,true)-3460).padStart(2,'0') + '_NAME') || 'Terrain ' + id,
    about: 'Movement cost 255 blocks entry. Teleport, Fly and Float share stored costs with the first three walking overrides. A zero walking override uses the base cost.',
    fields: () => [
      ...['Agile 2/3', 'Agile 3/4', 'Slow 1/2', 'Teleport / Blinkwalk', 'Fly / Windwalk', 'Float / Cloudwalk', 'Wade I', 'Wade II', 'Waterwalk', 'Lavawalk'].map((label, i) => number(i + 1, label + ' movement cost')),
      toggle(16, 'Bottomless tile'), toggle(17, 'Blocked terrain'), number(21, 'Melee accuracy (likely)'), number(22, 'Ranged accuracy (likely)'),
      ...['Aquatic accuracy', 'Aquatic evasion', 'Lava accuracy', 'Lava evasion'].map((label, i) => number(23+i, label, { signed: true })),
      number(29, 'Standing hazard', { choices: [[0, 'None'], [86, 'Mold'], [87, 'Lava']] }),
    ] },
  { title: 'Active skill states', entry: 39, width: 46, first: 1, art: 'skill-state', name: skillStateName,
    about: 'Each state sets which actions can benefit and when the effect expires.',
    fields: () => [
      ...weaponTypes.flatMap((name, i) => name ? [toggle(i+2, name)] : []),
      toggle(24, 'Natural melee attack'), toggle(25, 'Natural ranged attack'),
      ...schools.map((name,i) => toggle(26+i, name)), toggle(39, 'Finishing moves'), toggle(40, 'Special skills'),
      number(41, 'When the state expires', { choices: names(['','After a matching action','Start of next turn','After a weapon or special attack','On trigger (Likely)','Special handling (partial)','After moving','After a multi-strike attack (Likely)','On a successful hit (Likely)']) }),
      number(42, 'Starting amount'), number(43, 'Extra amount per additional rank'),
      number(44, 'Tribe checked by this state', { choices: [[0, 'None'], [2, 'Beast'], [4, 'Dragon'], [6, 'Umbra'], [9, 'Golem']],
        notes: 'Matches the opposing creature family in the game’s tribe-specific state check. The effect that grants this state has its own recipient restrictions.' }),
    ] },
  { title: 'Bonus objective definitions', entry: 69, width: 8, first: 1,
    name: (ed,id) => ed.panels.others.model().conditionText(id, { get: key => ed.editText(key) }),
    about: 'A definition is shared by every battle that selects it. Assign objectives and rewards in Battles → Pre-battle conditions. Objective text is selected separately from its check.',
    fields: (id,row) => [number(0,'Completion check',{size:2,choices:objectiveKinds}),number(2,({2:'Minimum damage',3:'Knockback count',4:'Card count',6:'Hit count',8:'Action count',13:'Maximum Chariot uses',14:'Story flag'})[row[0]] || 'Check parameter', {size:2}),number(4,'Additional check parameter',{size:2})] },
  { title: 'Experience by level', entry: 49, width: 4, first: 0, name: (_,id) => 'Level ' + (id+2),
    about: 'Cumulative experience required to reach this level. Thresholds ascend from one level to the next.',
    fields: () => [number(0,'Total experience required',{size:4,max:2147483647})],
    validate(table,id,values) {
      const xp=values[0]; if (id && xp<=view(table.row(id-1)).getUint32(0,true) || id+1<table.count && xp>=view(table.row(id+1)).getUint32(0,true)) throw new Error('Experience must fall between the adjacent level thresholds.');
    } },
  { title: 'Seasonal weather', entry: 54, width: 2, first: 0, end: 4, name: (_,id) => 'Season ' + (id+1),
    about: 'At a weather update the intensity can move one step in either direction. Rule #6 sets the interval.',
    fields: () => [number(0,'Chance to weaken (%)',{max:100}),number(1,'Chance to strengthen (%)',{max:100})],
    validate(table,id,values) { if (values[0]+values[1]>100) throw new Error('The two weather chances cannot exceed 100% in total.'); } },
  { title: 'Auction rewards', file: 'menu', entry: 29, width: 22, first: 2, art: 'item',
    name: (ed,id,row) => ed.ctx.tables().itemName(view(row).getUint16(0,true)) || 'Auction item ' + id,
    about: 'Each quantity is added to shop stock when that monster is auctioned. Zero excludes the reward for that monster.',
    fields: () => monsters.map((label,i) => number(3+i,label,{max:99})) },
  { title: 'Recruit clan chances', file:'menu',entry:30,width:22,first:1,end:20,
    ids: () => names(townNames).map(([id])=>id), name: (_,id) => townNames[id],
    about: 'Clan distribution for new hires at this shop. Set the seven percentages to a total of 100.',
    fields: id => ['Walister','Galgastan','Bakram','Xenobia','Lodis','Bolmocca','Balboede'].map((name,i)=>number(id+2,name+' (%)',{row:i+1,max:100})),
    validate(table,id,values) { if(values.reduce((a,b)=>a+b,0)!==100) throw new Error('Clan chances must add up to 100%.'); } },
  { title: 'Deneb’s shop route', file:'menu',entry:33,width:2,first:1,
    name: (_,id,row) => 'Day ' + row[0], about: 'Town visited on this day of the month, once Deneb’s shop is available.',
    fields: () => [number(1,'Town',{choices:ordinaryTowns})] },
  skillRulePage,
  { title: 'Victory experience by level', entry: 79, width: 48, first: 1,
    name: (_,id) => 'Level '+id,
    about: 'Victory experience in hundreds for battles using mode 1, selected by level and unit count. The link to random encounters is likely.',
    fields: () => Array.from({length:12},(_,i)=>number(4*i,(i+1)+' unit'+(i?'s':'')+' (hundreds of EXP)',{size:4,max:21474836})) },
  scriptConditions,
];

export const ACTIVE_SKILL_STATES = TABLE_PAGES.find(page => page.entry === 39);

const STATE_DAMAGE_RULES = new Map([
  [17, 39], // Mighty Strike
  [22, 70], // Empower Dragon
  [31, 71], // Empower Beast
  [34, 72], // Empower Golem
].map(([state, ruleId]) => [state, GAME_RULES.find(rule => rule.id === ruleId)]));

export function activeSkillStateOptions(ed, process) {
  const table = mappedTable(ed, ACTIVE_SKILL_STATES);
  return [
    { id: 0, name: process === REMOVE_SKILL_STATE ? 'Automatic selection' : 'None' },
    ...recordIds(ACTIVE_SKILL_STATES, table).map(id => {
      const rule = process === ADD_SKILL_STATE ? STATE_DAMAGE_RULES.get(id) : null;
      return {
        id, name: skillStateName(ed, id, table.row(id)),
        help: rule && `Edit the damage multiplier in Stats & Values → Others → Game Rules → Damage. Look for “${rule.name}” (rule #${rule.id}, stock ${rule.stock}%).`,
      };
    }),
  ];
}

export function mappedTable(ed, page) {
  const archive = page.file === 'menu' ? ed.menu : ed.dat;
  const bytes = archive?.pakd.entries[page.entry]?.data;
  if (!bytes || !isXlce(bytes)) throw new Error('The selected table is unavailable.');
  const table = parseXlce(bytes);
  if (table.rowSize !== page.width || view(bytes).getUint32(8,true) + table.count * page.width > bytes.length)
    throw new Error('Unsupported layout for ' + page.title + '.');
  return table;
}
export function recordIds(page, table) {
  if (page.ids) return table.count >= 8 ? page.ids() : [];
  const end = Math.min(page.end ?? table.count, table.count);
  return Array.from({length:Math.max(0, end-page.first)}, (_,i)=>i+page.first);
}
export function mappedValue(table,id,f) {
  const v = view(table.row(f.row ?? id));
  if (f.size===4) return v.getUint32(f.at,true);
  if (f.size===2) return f.signed ? v.getInt16(f.at,true) : v.getUint16(f.at,true);
  return f.signed ? v.getInt8(f.at) : v.getUint8(f.at);
}
export function changeMappedRow(ed,page,id,fields,values,initial) {
  const table=mappedTable(ed,page);
  if (!recordIds(page,table).includes(id) || fields.length!==values.length) throw new Error('Invalid record.');
  for (let i=0;i<fields.length;i++) {
    const f=fields[i], value=values[i], before=mappedValue(table,id,f);
    if (before!==initial[i]) throw new Error('This row has changed. Reopen it before applying edits.');
    if (value===before) continue;
    if (!Number.isInteger(value) || value<(f.min ?? (f.signed ? f.size===2 ? -32768 : -128 : 0)) || value>(f.max ?? (f.size===2?(f.signed?32767:65535):f.signed?127:255)) || f.choices && !f.choices.some(([key])=>key===value))
      throw new Error('Invalid value for ' + f.label + '.');
  }
  if (values.every((n,i)=>n===initial[i])) return false;
  page.validate?.(table,id,values,initial);
  fields.forEach((f,i)=>{
    if (values[i]===initial[i]) return;
    const v=view(table.row(f.row ?? id));
    if (f.size===4) v.setUint32(f.at,values[i],true);
    else if (f.size===2 && f.signed) v.setInt16(f.at,values[i],true);
    else if (f.size===2) v.setUint16(f.at,values[i],true);
    else if (f.signed) v.setInt8(f.at,values[i]);
    else v.setUint8(f.at,values[i]);
  });
  return true;
}

