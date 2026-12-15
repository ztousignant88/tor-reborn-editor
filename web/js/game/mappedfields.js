import { extendLegacyFields, EFFECT_OPERATIONS } from './legacyfields.js';
import { ConditionsData } from './battleconditions.js';

function field(key, label, offset, size, notes, extra = {}) {
  return { key, label, offset, size, type: 'uint', confidence: 'confirmed', notes, ...extra };
}

// Keep the base schemas generated from upstream intact. Apply these native mappings
// after loading them, for standalone skills and skills linked to an effect alike.
export function extendMappedSchemas(schemas) {
  const groups = schemas.effect.groups;
  for (const group of groups) group.fields = group.fields.filter(f => f.offset < 0x96 || f.offset > 0x9d);
  groups.push({ label: 'Bonus objectives', fields: Array.from({ length: 4 }, (_, i) =>
    field('objective_tag_' + (i + 1), 'Action objective ' + (i + 1), 0x96 + i * 2, 2,
      'Using this action counts toward the selected battle objective. Zero leaves the tag empty.',
      { ref: 'actionObjective' })) });
  schemas.skill.groups.push({ label: 'Skill behavior', fields: [
    field('equip_exclusion_group', 'Equip exclusion group', 13, 1, 'Equipping this skill removes another equipped skill in the same exclusion group.'),
    field('skill_type', 'Skill type', 2, 1, 'Selects the way the skill is made available to the unit.', {
      type: 'enum', options: [[0, 'None'], [1, 'Support'], [2, 'Action'], [3, 'Command (unused in stock)'], [4, 'Special'], [5, 'Automatic'], [6, 'Passive']],
    }),
    field('auto_skill_chance', 'Auto skill trigger chance (%)', 15, 1, 'Base activation chance for automatic skills.', { max: 100 }),
    field('skill_ai_rule', 'AI rule start row', 0x50, 2, 'First row in the AI action skill rules table. Rules are edited in AI editor → Action skill rules.', { ref: 'skillAiRule' }),
    field('skill_sort_order', 'Menu sort order', 0x52, 2, 'Sort key used when the game orders skills.'),
    field('weapon_xp', 'Weapon experience per use', 0x56, 2, 'Weapon proficiency experience earned per use. The stock rank threshold is 10,000.'),
    field('skill_family', 'Skill family', 0x58, 2, 'Skills in the same family, such as ranked versions of Parry, exclude each other when equipped.'),
  ] });
  const rename = (schema, offset, label, notes, confidence = 'confirmed') => {
    const f = schema.groups.flatMap(group => group.fields).find(f => f.offset === offset);
    if (f) Object.assign(f, { label, notes, confidence });
  };
  rename(schemas.class, 0x5a, 'Can be raised as a Living Corpse', 'Allows this class to be raised as a Living Corpse.');
  rename(schemas.class, 0x5d, 'Can be recruited and body-snatched', 'The recruitment and body-snatch checks both read this class flag.');
  rename(schemas.class, 0x5e, 'Comes back as a Ghost (Likely)', 'Associated with returning as a Ghost.', 'likely');
  rename(schemas.class, 0xc6, 'Snapdragon weapon bonus profile', 'Selects a row in battle table 57 for the weapon’s damage type and anti-tribe chances.');
  extendLegacyFields(schemas);
  rename(schemas.armament, 0x67, 'Hit sound set (Likely)', 'Selects a weapon impact sound set in battle table 42.', 'likely');
  const update = (kind, offset, values) => {
    const f = schemas[kind].groups.flatMap(group => group.fields).find(f => f.offset === offset);
    if (f) Object.assign(f, values, values.notes ? { researchHelp: true } : {});
  };
  update('class', 0x55, { type: 'enum', options: [[0, 'Unused'], [1, 'Normal'], [2, 'Large'], [3, 'Huge']] });
  update('class', 0x51, { label: 'Spell set', ref: 'spellSet' });
  update('class', 0x53, { label: 'Skill set', ref: 'skillSet' });
  update('effect', 0x12, { label: 'Action target selection', notes: 'Controls which targets may be selected for the whole action. Each operation also has a recipient filter.' });
  for (const offset of EFFECT_OPERATIONS) {
    update('effect', offset + 4, { label: 'Eligible recipients', notes: 'Filters which targets can receive this operation. The action’s target selection is entered separately.' });
    update('effect', offset + 9, { ref: 'operationFormula' });
  }
  update('effect', 0x7c, { label: 'Required class', notes: 'Limits use to the selected class. Any class clears this restriction.' });
  update('effect', 0xa6, { label: 'Use alternate target rule (Likely)', notes: 'This switches a target check to rule 26 in the traced path. Stock Sacrifice and Lingering Kiss use it.' });
  update('armament', 0x47, { size: 2, label: 'Granted skill (second slot)', notes: 'A second granted skill, checked alongside the first. It uses bytes 0x47-0x48, so it can hold any skill number (byte 0x48 is free in every stock item). The stock item page crashes when this slot is used, so applying a project that uses it turns on Second granted skill (Integrated mods > Equipment Mods), which also shows the skill beside the Battle Ability with its own F1 help point and status icon. Normally only Passive skills work here; turn on Equipment grants support and automatic skills to also use Support and Automatic skills.' });
  update('armament', 0x88, { label: 'Granted skill', notes: 'Grants the selected skill while this equipment is used. Normally only Passive skills work here; with Equipment grants support and automatic skills (Integrated mods > Equipment Mods) Support and Automatic skills also work. Skills with weapon or lore ranks are left out of the list. On Use Effect selects a separate action.' });
  update('armament', 0x67, { ref: 'weaponSound' });
  update('armament', 0x70, { ref: 'inventoryIcon' });
  update('commodity', 0x16, { ref: 'inventoryIcon' });
  update('commodity', 0x32, { ref: 'dropBattle', label: 'Drop requires cleared battle (Likely)' });
  update('template', 0x2f, { ref: 'storyCharacter' });
  update('template', 0x04, { ref: 'voice', label: 'Fall / retreat voice (Likely)', notes: 'Selects the voice set associated with falling and retreating reactions.' });
  update('template', 0x51, { ref: 'voice', label: 'Damage reaction voice' });
  update('shop', 0x02, { label: 'Required recipe book' });
  update('shop', 0x04, { label: 'Required recruited character', ref: 'storyCharacter' });
  for (const offset of [0x06, 0x08, 0x0a]) update('shop', offset, { label: 'Required story flag ' + (offset / 2 - 2) });
  for (const kind of ['armament', 'commodity']) {
    for (const f of schemas[kind].groups.flatMap(group => group.fields)) {
      if (f.key.startsWith('craft_ingriedient_')) f.label = 'Crafting ingredient ' + f.key.split('_').at(-1);
    }
  }
}

export function actionObjectiveOptions(editor, stored) {
  const data = new ConditionsData(editor.dat);
  const table = data.tables[69];
  const options = [{ id: 0, name: 'None' }];
  for (let id = 1; id < table.count; id++) {
    const row = table.row(id);
    const subtype = row[2] | (row[3] << 8);
    if ((row[0] === 12 && [4, 5, 6].includes(subtype)) || id === stored) {
      const name = data.conditionText(id, { get: key => editor.editText(key) });
      options.push({ id, name });
    }
  }
  if (stored && !options.some(option => option.id === stored))
    options.push({ id: stored, name: 'Stored objective #' + stored });
  return options;
}

