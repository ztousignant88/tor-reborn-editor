import { source } from './source.js';
import { decodeDat, encodeDat } from './datfile.js';
import { LocalizeFile } from './localize.js';
import { LANGUAGES } from './texts.js';
import { decodeForEdit, encodeFromEdit } from './textcodec.js';
import { CLASS_TEXT_ENTRY, CLASS_TEXT_PREFIX, classTextCount, linkClassText, missingClassTextLinks } from './classtext.js';
import { parseXlce, view } from '../lib/pakd.js';
import { rebuildPakd } from '../lib/artrebuild.js';
import { sha256 } from '../lib/artfiles.js';

const BATTLE = 'battle/battle_data_release.dat';
const MENU = 'menu/menu_data.dat';
const suffixes = ['MALE', 'FEMALE', 'HELP'];
const key = (id, suffix) => CLASS_TEXT_PREFIX + String(id).padStart(4, '0') + '_' + suffix;

// The stock blank row has no class data beyond its text IDs and these sentinels.
// A missing translation alone is insufficient: several usable records have none.
function vacant(row, id) {
  const blank = new Uint8Array(208);
  blank[0x51] = 63;
  blank.fill(255, 0x98, 0xa9);
  const v = view(blank);
  v.setUint16(0xb2, id, true);
  v.setUint16(0xb4, id, true);
  return row.length === blank.length && row.every((value, i) => value === blank[i]);
}

export async function newClassPlan({ name, female, description, donor, donorName, character,
  makeAppearance, shareMark, read = path => source.read(path).then(r => r.bytes), progress = () => {}, previewSprite }) {
  name = name.trim(); female = female.trim() || name; description = description.trim();
  if (!name || !description || name.length > 80 || female.length > 80 || description.length > 1000 ||
      [name, female, description].some(s => /[\0\uF8FF]/u.test(s))) {
    throw new Error('Enter a class name (up to 80 characters) and a description (up to 1,000 characters).');
  }
  const art = makeAppearance ? await makeAppearance() : null;
  if (art) character = art.characters[0];
  const files = art?.files ?? [];
  const battleFile = files.find(f => f.path === BATTLE);
  const original = await read(BATTLE);
  const battleHash = await sha256(original);
  if (battleFile && battleFile.expectedSHA256 !== battleHash) throw new Error('The class table changed during preview. Build it again.');
  const battle = await decodeDat(BATTLE, { bytes: battleFile?.bytes ?? original });
  const data = battle.pakd.entries[14].data.slice(), classes = parseXlce(data);
  const index = battle.pakd.entries[CLASS_TEXT_ENTRY].data, indexCount = classTextCount(index);
  if (classes.rowSize !== 208 || !Number.isInteger(donor) || donor < 1 || donor >= classes.count || vacant(classes.row(donor), donor)) {
    throw new Error('Choose a populated base class.');
  }
  const menuSource = await read(MENU), menu = await decodeDat(MENU, { bytes: menuSource });
  const marksData = menu.pakd.entries[35].data.slice(), marks = parseXlce(marksData);
  if (marks.rowSize !== 2) throw new Error('This class-mark table layout is unsupported.');
  const mark = id => id < marks.count ? view(marks.row(id)).getUint16(0, true) : 0;
  let candidates = [];
  const readers = new Map();
  for (let i = 0; i < classes.count; i++) {
    const r = view(classes.row(i));
    for (const id of new Set([r.getUint16(0xb2, true), r.getUint16(0xb4, true)])) readers.set(id, (readers.get(id) ?? 0) + 1);
  }
  for (let i = 1; i < Math.min(255, classes.count, indexCount); i++) {
    if (i !== donor && vacant(classes.row(i), i) && readers.get(i) === 1 && !mark(i)) candidates.push(i);
  }
  // Keep the compressed sources for the second pass. Only one decoded language
  // needs to be resident at a time, even on installations with large text mods.
  const languages = [];
  for (const lang of LANGUAGES) {
    progress('Checking available class text in ' + lang + '…');
    const path = 'localize/LocalizeText_' + lang + '.dat', bytes = await read(path);
    const text = new LocalizeFile(await decodeDat(path, { bytes }), lang);
    candidates = candidates.filter(id => suffixes.every(s => !text.has(key(id, s))));
    languages.push({ lang, path, bytes });
  }
  const id = candidates[0];
  if (id === undefined) throw new Error('No unused class row with private text slots is available in this project.');
  const base = classes.row(donor), row = classes.row(id);
  row.set(base);
  const v = view(row);
  v.setUint16(0xb2, id, true); v.setUint16(0xb4, id, true);
  if (character) {
    for (const at of [0x90, 0x92]) v.setUint16(at, character.actor, true);
    for (let at = 0x68; at < 0x84; at += 2) v.setUint16(at, character.appearance, true);
    row[0x94] = character.palette;
    if (art) character.classId = id;
  } else if (!view(row).getUint16(0x90, true) && !view(row).getUint16(0x92, true)) {
    throw new Error('This base class relies on a named character for its sprite. Choose a project appearance or import body artwork.');
  }
  const values = [name, female, description], keys = suffixes.map(s => key(id, s));
  const links = missingClassTextLinks(index, classes, k => keys.includes(k));
  const linked = linkClassText(index, links);
  // Refuse a nonstandard placeholder whose pointers belong to another class.
  const pointers = view(linked), record = pointers.getUint32(8, true) + id * 40;
  if (pointers.getBigUint64(record, true) === 15n) pointers.setBigUint64(record, 0n, true);
  for (const [i, k] of keys.entries()) {
    const at = Number(pointers.getBigUint64(record + 8 + i * 8, true));
    if (at <= 0 || at + k.length >= linked.length || linked[at + k.length] !== 0 ||
        new TextDecoder().decode(linked.subarray(at, at + k.length)) !== k) throw new Error('The unused class has an unexpected native text link.');
  }
  const bytes = await encodeDat(rebuildPakd(battle.pack, new Map([[14, data], [CLASS_TEXT_ENTRY, linked]])), battle.entryName);
  if (battleFile) battleFile.bytes = bytes;
  else files.push({ path: BATTLE, bytes, expectedSHA256: battleHash });
  for (const { lang, path, bytes } of languages) {
    progress('Writing class name and description in ' + lang + '…');
    const text = new LocalizeFile(await decodeDat(path, { bytes }), lang);
    suffixes.forEach((suffix, i) => {
      const donorId = view(base).getUint16(i === 2 ? 0xb4 : 0xb2, true);
      const format = decodeForEdit(text.get(key(donorId, suffix)) ?? new Uint8Array()).info;
      text.add(keys[i], encodeFromEdit(values[i], format), CLASS_TEXT_PREFIX);
    });
    files.push({ path, bytes: await text.encode(), expectedSHA256: await sha256(bytes) });
  }
  const inheritedMark = shareMark && id < marks.count ? mark(donor) : 0;
  if (inheritedMark) {
    view(marks.row(id)).setUint16(0, inheritedMark, true);
    files.push({ path: MENU, bytes: await encodeDat(rebuildPakd(menu.pack, new Map([[35, marksData]])), menu.entryName), expectedSHA256: await sha256(menuSource) });
  }
  const actor = character?.actor || v.getUint16(0x90, true) || v.getUint16(0x92, true);
  const classPreview = !art && previewSprite ? await previewSprite(actor, row[0x94]) : null;
  return { ...art, files, classId: id, classPreview, classPicture: character ? { classId: id, template: character.template } : undefined,
    title: 'New class · ' + name, summary: 'Class #' + id + ' copies ' + donorName + ' (#' + donor + ').',
    notes: [description, 'Class names: ' + name + ' / ' + female + '. Your text is supplied in all eight game languages.',
      character ? 'Both class sprites and all clan portraits use ' + character.name + '. A private class-list picture is generated from its standing pose when saved.' : 'Uses the original class sprites, portraits and class-list pictures.',
      'Copies the base stats, growth, class-change groups, equipment permissions, spell set and skill set. Shared sets can be edited separately in Stats & Values.',
      inheritedMark ? 'Uses the base class mark (item #' + inheritedMark + ').' : 'No class mark is assigned. You can select the class directly for a battle unit.',
      'After saving, open Stats & Values → Classes to edit the new class.'] };
}
