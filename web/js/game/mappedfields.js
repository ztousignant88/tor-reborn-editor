import { extendLegacyFields } from './legacyfields.js';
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
    field('auto_skill_chance', 'Auto skill trigger chance (%)', 15, 1, 'Base activation chance for automatic skills.', { max: 100 }),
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

