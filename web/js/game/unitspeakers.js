// Editor-made unit names use slots 155-222. Their own character-name numbers
// belong to unrelated people, so dialogue needs the speaker rows Apply adds
// for these names (backend/character_names.py).
export const isCustomUnitName = id => id >= 155 && id <= 222;
export const unitSpeaker = id => isCustomUnitName(id) ? id + 107 : null;
export const speakerUnitName = speaker => isCustomUnitName(speaker - 107) ? speaker - 107 : null;
/** The speaker number of a line said by the unit with name number `name`. */
export const speakerFor = name => unitSpeaker(name) ?? name;
