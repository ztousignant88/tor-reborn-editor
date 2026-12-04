// These bytes survive in the Reborn tables. Their original PSP consumers do not.
export const PSP_GROUP = 'Used in PSP version';
export const PSP_HELP = 'Stock Reborn does not use these values. Mods restoring PSP behavior can read them here.';

export function extendLegacyFields(schemas) {
  function moveFields(schema, entries) {
    if (!schema) return;
    const fields = [];
    for (const [offset, label, notes] of entries) {
      const group = schema.groups.find(g => g.fields.some(f => f.offset === offset));
      if (!group) continue;
      const at = group.fields.findIndex(f => f.offset === offset);
      const [f] = group.fields.splice(at, 1);
      fields.push({ ...f, type: 'uint', label, notes: [PSP_HELP, notes].filter(Boolean).join(' '), confidence: 'historical', max: 255 });
    }
    if (fields.length) schema.groups.push({ label: PSP_GROUP, help: PSP_HELP, fields });
  }
  moveFields(schemas.effect, [
    [0x19, 'Spell kind (likely)', '1 aimed shot, 2 area attack, 3 summon, 4 status effect.'],
    [0x22, 'Elemental shot follow-up flag'],
    [0x23, 'Revive and sacrifice flag (partly understood)', 'Also set on some undead summons and Flee.'],
    [0x58, 'Second effect targeting preview (likely)', '0 damage and hit chance, 1 status and hit chance.'],
    [0x72, 'Third effect targeting preview (likely)', '0 damage and hit chance, 1 status and hit chance.'],
    [0x7f, 'Spell family'], [0x80, 'Position in spell family'], [0x81, 'Spell tier'],
  ]);
  moveFields(schemas.class, [[0x96, 'Class list page'], [0x97, 'Position on class list page']]);
  moveFields(schemas.template, Array.from({length: 5}, (_, i) =>
    [12 + i, 'Character flag +' + (12 + i).toString(16).toUpperCase().padStart(2, '0'), 'PSP on/off flag. Its individual purpose is unresolved.']));
  function revise(schema, offset, updates) {
    const f = schema?.groups.flatMap(g => g.fields).find(f => f.offset === offset);
    if (f) Object.assign(f, updates, {researchHelp:true});
  }
  for (const [schema, at, label] of [[schemas.class, 91, 'Weapon picture offset · male class sprite'],
    [schemas.class, 92, 'Weapon picture offset · female class sprite'], [schemas.template, 18, 'Weapon picture offset · personal sprite']]) {
    revise(schema, at, {label, type: 'int', notes: 'Displaces the weapon picture in pixels.'});
  }
  revise(schemas.template, 78, {label: 'Low-HP Shiftstone dialogue (likely)', notes: 'Stock named character lines use IDs 1 through 40.'});
  for (const [offset, label] of [[0x26, 'Hide weather during action (likely)'], [0x28, 'Lobber check (partly understood)'],
    [0x88, 'Menu sort order'], [0xb2, 'Melee classification flag (partly understood)'], [0xa2, 'Spell kind (no known Reborn use)']])
    revise(schemas.effect, offset, {label, type: 'uint', notes: label});
  revise(schemas.effect, 0x92, {label: 'Knockback chance (%)', size: 2, max: 100, notes: 'Base chance before unit and height modifiers.'});
  for (const group of schemas.effect.groups) {
    group.fields = group.fields.filter(f => ![0x2d, 0x47, 0x61, 0x93].includes(f.offset));
    for (const f of group.fields) if ([0x2c,0x46,0x60].includes(f.offset)) {
      f.size = 2;
      if (f.type === 'uint') Object.assign(f, {label: 'Process argument', researchHelp:true, notes: 'Two-byte value interpreted by the process selected above.'});
    }
  }
}

export function processField(field, row) {
  if (![0x2c,0x46,0x60].includes(field.offset) || row[field.offset - 2] !== 75) return field;
  if (field.type !== 'uint') return null;
  return {...field, label: 'Ability cast on revived unit', ref: 'effect', researchHelp: true, notes: 'The revive process casts this ability on the revived unit at its next turn.'};
}

