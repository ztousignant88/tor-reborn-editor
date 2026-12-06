// These bytes survive in the Reborn tables. Their original PSP consumers do not.
export const PSP_GROUP = 'Used in PSP version';
export const PSP_HELP = 'Stock Reborn does not use these values. Mods restoring PSP behavior can read them here.';

export const EFFECT_OPERATIONS = [0x2a, 0x44, 0x5e];
export const ADD_SKILL_STATE = 20;
export const REMOVE_SKILL_STATE = 41;
const EFFECT_ARGUMENTS = EFFECT_OPERATIONS.map(offset => offset + 2);
const PSP_RESOURCE_PROCESSES = {
  9: 'Steal temporary beneficial statuses',
  10: 'Convert current MP to HP',
  11: 'Convert 25% max HP to MP',
};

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
  revise(schemas.template, 0x4e, {label: 'Low-HP Shiftstone dialogue', size: 2, ref: 'shiftstoneLine',
    notes: 'Selects the dialogue used for the low-HP Shiftstone action. Stock named character lines use IDs 1 through 40.'});
  schemas.template.groups.forEach(group => {
    group.fields = group.fields.filter(field => field.offset !== 0x4f);
  });
  for (const [offset, label] of [[0x26, 'Hide weather during action (likely)'], [0x28, 'Lobber check (partly understood)'],
    [0x88, 'Menu sort order'], [0xb2, 'Melee classification flag (partly understood)'], [0xa2, 'Spell kind (no known Reborn use)']])
    revise(schemas.effect, offset, {label, type: 'uint', notes: label});
  revise(schemas.effect, 0x92, {label: 'Knockback chance (%)', size: 2, max: 100, notes: 'Base chance before unit and height modifiers.'});
  for (const group of schemas.effect.groups) {
    group.fields = group.fields.filter(f => ![0x2d, 0x47, 0x61, 0x93].includes(f.offset));
    for (const f of group.fields) {
      if (EFFECT_ARGUMENTS.includes(f.offset)) {
        f.size = 2;
        if (f.type === 'uint') Object.assign(f, {label: 'Process argument', researchHelp:true, notes: 'Two-byte value interpreted by the process selected above.'});
      }
      if (EFFECT_OPERATIONS.includes(f.offset) && f.options) {
        f.options = f.options.map(([id, label]) => [id, id === ADD_SKILL_STATE ? 'Apply active skill state'
          : id === REMOVE_SKILL_STATE ? 'Remove active skill state' : label]);
      }
    }
  }
}

export function processField(field, row) {
  if (EFFECT_OPERATIONS.includes(field.offset) && field.options) {
    const process = row[field.offset];
    if (PSP_RESOURCE_PROCESSES[process] && row[field.offset+2] === 0x50 && row[field.offset+3] === 0x53)
      return {...field, options: field.options.map(([id, label]) => [id, id === process ? PSP_RESOURCE_PROCESSES[id] : label])};
  }
  if (!EFFECT_ARGUMENTS.includes(field.offset)) return field;
  const process = row[field.offset - 2];
  if (PSP_RESOURCE_PROCESSES[process] && row[field.offset] === 0x50 && row[field.offset+1] === 0x53)
    return field.type === 'uint' ? {...field, label: 'PSP resource operation ID',
      notes: 'Requires Restore PSP resource skills. Keep this value to use the selected operation.', researchHelp: true} : null;
  if (process === ADD_SKILL_STATE || process === REMOVE_SKILL_STATE) {
    if (field.type !== 'uint') return null;
    return { ...field, ref: 'skillState', label: 'Active skill state', researchHelp: true,
      notes: process === ADD_SKILL_STATE
        ? 'Applies this active skill state. Target Restrict controls who can receive it. Edit eligible actions and expiry in Stats & Values → Others → Active skill states.'
        : 'Removes this active skill state. Automatic selection uses the game’s built-in choice, as in Intimidate.' };
  }
  if (process === 18 || process === 19) {
    if (field.type !== 'uint') return null;
    return { ...field, ref: 'statusArgument', label: 'Status effect', researchHelp: true,
      notes: process === 18 ? 'Selects the status this operation applies.' : 'Selects the status this operation removes.' };
  }
  if (process === 65) {
    return field.key.startsWith('argument_statistic') ? { ...field, label: 'Statistic', ref: 'statistic',
      researchHelp: true, notes: 'Selects which statistic the Stat Boost operation changes.' } : null;
  }
  if (process !== 75) return field.type === 'uint' ? field : null;
  if (field.type !== 'uint') return null;
  return {...field, label: 'Ability cast on revived unit', ref: 'effect', researchHelp: true, notes: 'The revive process casts this ability on the revived unit at its next turn.'};
}

