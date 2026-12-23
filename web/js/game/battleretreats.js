import {speakerFor} from './unitspeakers.js';
import {parseXlce, view} from '../lib/pakd.js';
import {addEventPart, buildTimeline, COMMANDS, insertBefore} from './cutscene.js';
import {parseSceneTriggers} from './scenetriggers.js';
import {decodeForEdit, encodeFromEdit} from './textcodec.js';

export const STYLE_LINE = 'D_DIALOGUE_D_06_ESCAPE_C1_DIALOGUE';
export const DEFAULT_LINE = {
  'en-us': 'I cannot die here!', 'fr-fr': 'Je ne peux pas mourir ici !',
  'de-de': 'Ich darf hier nicht sterben!', 'es-es': '¡No puedo morir aquí!',
  'ja-jp': 'ここで死ぬわけにはいかない！', 'ko-kr': '여기서 죽을 수는 없다!',
  'zh-cn': '我不能死在这里！', 'zh-tw': '我不能死在這裡！',
};

/** Character sheet +0x36 selects a block of links to localized dialogue. */
export function storyRetreats(dat) {
  const entries = dat.pakd.entries;
  const links = parseXlce(entries[5].data), keys = parseXlce(entries[6].data);
  const triggers = parseSceneTriggers(entries[7].data).entries;
  return (sheet, actor, chapter) => {
    const start = view(sheet).getUint16(0x36, true), party = sheet[0x2f], found = [];
    if (!start || start >= links.count) return null;
    for (let i = start; i < links.count; i++) {
      const r = view(links.row(i));
      if (r.getUint16(0, true) !== (i === start ? start : 0)) break;
      const id = r.getUint16(4, true);
      if (r.getUint8(6) !== 0 || !id || id >= keys.count) continue;
      const rule = triggers.get(r.getUint16(2, true))?.find(t => t.group === 2 &&
        t.conditions.some(c => c.op === 0x30 && String(c.args) === String([470+party,0,1])) &&
        t.conditions.some(c => c.op === 0x31 && String(c.args) === String([30+party,0,1])) &&
        t.conditions.some(c => c.op === 0x38 && c.args[2] === actor));
      if (!rule) continue;
      const at = Number(view(keys.row(id)).getBigUint64(0, true));
      const bytes = entries[6].data, end = bytes.indexOf(0, at);
      if (at < 0 || end <= at) continue;
      found.push({key: new TextDecoder().decode(bytes.subarray(at, end)), chapter: r.getUint8(7),
        hp: rule.conditions.find(c => c.op === 0x38 && c.args[2] === actor).args[0]});
    }
    // The guest compiler extends an existing retreat to a newly authored join chapter.
    return found.find(r => r.chapter === chapter || !r.chapter) ?? found[0] ?? null;
  };
}

export function retreatKey(scene, record, name, template) {
  return `SCENARIO_${scene.chapter.prefix.toUpperCase()}_RETREAT_${record.stage}_${record.battleStage}_${name}_${template}_TEXT`;
}

export function existingRetreat(scene, record, name, template) {
  const chapter = scene.chapterFile, key = retreatKey(scene, record, name, template);
  const msg = chapter.rows.find(r => new TextDecoder().decode(r.key) === key)?.msg;
  if (msg === undefined) return null;
  // The authored line and activation rule must belong to the same part.
  // Earlier editor versions checked the name number (see eventrepair.js).
  const own = c => c.op === 0x38 && (c.args[2] === template || c.args[2] === name);
  for (const r of chapter.allRecords().filter(r => r.stage === record.stage)) {
    const t = chapter.triggers.entries.get(r.invk)?.find(t => t.group === 2 && t.conditions.some(own));
    if (!t) continue;
    const part = scene.parts.find(p => p.entryId === r.scene);
    if (part && partHasMessage(part, msg)) return {chapter, scene, key, msg, record:r, part, trigger:t, hp:t.conditions.find(own).args[0]};
  }
  return null;
}

function partHasMessage(part, msg) { return buildTimeline(part).some(s => s.kind === 'talk' && s.msg === msg); }

export async function createRetreat(scene, record, {name, template, hp=10, guestParty=0}, localize) {
  const chapter = scene.chapterFile;
  const key = retreatKey(scene, record, name, template);
  if (existingRetreat(scene, record, name, template)) throw new Error('This unit already has a retreat in this battle.');
  const prefix = `SCENARIO_${scene.chapter.prefix.toUpperCase()}_`;
  const style = localize.get(STYLE_LINE);
  if (!style) throw new Error('The battle dialogue text table is unavailable.');
  const bytes = encodeFromEdit(DEFAULT_LINE[localize.lang] ?? DEFAULT_LINE['en-us'], decodeForEdit(style).info);
  const ev = chapter.addBattleEvent(record, {group:2, character:template, hp, guestParty});
  let part, msg;
  try {
    const playback = chapter.allRecords().find(r => r.scene === ev.scene);
    part = await addEventPart(scene, {...playback, battleStage:record.battleStage});
    msg = chapter.addMessage(speakerFor(name), [key]);
    insertBefore(scene, part, null, [COMMANDS.talk(template, msg, 28), COMMANDS.closeDialogue(),
      {native:224,args:[template]}, COMMANDS.wait(30)]);
    if (!localize.has(key)) localize.add(key, bytes, prefix);
    scene.messages = chapter.messages();
    return {chapter, scene, record:playback, part, key, msg, hp};
  } catch (e) {
    if (part) {
      scene.parts = scene.parts.filter(p => p !== part);
      scene.entries = scene.entries.filter(entry => entry.id !== ev.scene && entry.id !== 0x8000 + ev.scene);
    }
    if (msg !== undefined) chapter.removeMessage(msg);
    chapter.removeBattleEvent(ev);
    throw e;
  }
}

/** Disabled rules require the same local flag to equal both zero and one. */
export function setRetreatHP(retreat, hp) {
  if (!Number.isInteger(hp) || hp < 0 || hp > 100) throw new Error('Enter a whole HP percentage from 0 to 100.');
  const {chapter, record} = retreat;
  const trigger = chapter.triggers.entries.get(record.invk).find(t => t.group === 2);
  const flag = trigger.conditions.find(c => c.op === 0x31 && c.args[2] === 0).args[0];
  const checks = trigger.conditions.filter(c => !(c.op === 0x31 && c.args[0] === flag && c.args[2] === 1))
    .map(c => c.op === 0x38 ? {...c, args:[hp, ...c.args.slice(1)]} : c);
  if (!hp) checks.push({op:0x31, args:[flag,0,1]});
  const commands = [{op:0x60, args:[checks.length]}, ...checks];
  chapter.invocationBank().replaceMirrors(record.invk, trigger, commands);
  chapter.refreshTriggers();
  retreat.hp = hp;
}
