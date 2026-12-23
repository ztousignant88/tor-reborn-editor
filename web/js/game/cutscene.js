// Cutscenes: Data/event/scene/<Chapter>_ST_<n>.dat (pakd, IDs sorted). Parts used here:
//   script entries (magic 0x8000000C): one per scene part, each a main
//     script plus helper scripts;
//   the cast table (xlce, 12-byte rows: u16 character id, u16 portrait,
//     u16 default animation resource, u16 sprite set, then 4 bytes: ?, start x,
//     start y, start facing);
//   each named character's portrait (id 0x11000 + portrait, ashg) and sprite
//     set (id 0x50000 + sprite, pakd), bundled in the same file;
//   copies of the battle files the story steps after the scene add characters
//     from (id 0xD000 + file number): joins read these (unitcopies.js).
// Scripts name a named character by its character id (Deneb is actor 13
// wherever she stands in the cast); generic soldiers, which share ids, by
// cast row + 1. Actors with no cast row are party or battle units.
// Dialogue: talk(actor, msg) -> the chapter file's message table (chapter.js)
// -> LocalizeText key -> text.

import { buildPakdWithIds, isXlce, parseXlce, view } from '../lib/pakd.js';
import { ChapterFile } from './chapter.js';
import { decodeDat, encodeDat, loadDat } from './datfile.js';
import { NATIVES } from './natives.js';
import { compactScript, encodeCall, functionOps, isScript, parseScriptFile, spliceCode, blankScriptFromTemplate } from './script.js';
import {projectCharacters,customCastLook} from './customcharacters.js';
import { source } from './source.js';
import { movementFacing } from './actorposes.js';
import { sceneActionResources } from './sceneanimations.js';
import { bodyActionDurations,effectBodyActions,weaponActionDurations } from './battleactions.js';
import {loadSpellEffects,loadEffectPlan} from './spelleffects.js';
import { copyId } from './unitcopies.js';

const CAST_ROW = 12;
export const PORTRAIT_BASE = 0x11000;
export const SPRITE_BASE = 0x50000;

export const CHAPTERS = [
  { prefix: 'C1', file: 'chapter_1', label: 'Chapter 1' },
  { prefix: 'C2a', file: 'chapter_2a', label: 'Chapter 2 (Chaos)' },
  { prefix: 'C2b', file: 'chapter_2b', label: 'Chapter 2 (Law)' },
  { prefix: 'C3a', file: 'chapter_3a', label: 'Chapter 3 (Neutral)' },
  { prefix: 'C3b', file: 'chapter_3b', label: 'Chapter 3 (Chaos)' },
  { prefix: 'C3c', file: 'chapter_3c', label: 'Chapter 3 (Law)' },
  { prefix: 'C4', file: 'chapter_4', label: 'Chapter 4' },
  { prefix: 'EP', file: 'chapter_ep', label: 'Epilogue' },
  { prefix: 'DLC', file: 'chapter_dlc', label: 'DLC' },
];

export const chapterOf = (fileName) => CHAPTERS.find((c) => fileName.toLowerCase().startsWith(`${c.prefix.toLowerCase()}_`)) || null;

export async function listSceneFiles() {
  const files = (await source.list('event/scene')).filter((f) => /\.dat$/i.test(f.name));
  return files.map((f) => ({ ...f, id: f.name.replace(/\.dat$/i, ''), chapter: chapterOf(f.name) }));
}

const chapters = new Map();

/** The chapter file (messages and story steps), loaded once and shared. */
export function loadChapter(chapter) {
  if (!chapters.has(chapter.file)) chapters.set(chapter.file, ChapterFile.load(chapter));
  return chapters.get(chapter.file);
}

/** Forget a chapter after saving, so the next load reads it from disk. */
export function forgetChapter(chapter) { chapters.delete(chapter.file); }

/** msg id -> [text keys (pages)] for a chapter. */
export async function loadMessageTable(chapter) {
  return (await loadChapter(chapter)).messages();
}

// ---- cast ------------------------------------------------------------------

function readCastRow(row) {
  const r = view(row);
  return {
    character: r.getUint16(0, true), portrait: r.getUint16(2, true), generic: r.getUint16(4, true), animation: r.getUint16(4, true), sprite: r.getUint16(6, true),
    palette:row[8],start: { x: row[9], y: row[10], dir: row[11] },
  };
}

const isNamed = (c) => c && c.character > 0 && c.portrait > 0 && c.sprite > 0;

/** Cast row index for a script actor number (-1 if the actor isn't in the cast). */
export function actorSlot(scene, actor) {
  const byId = scene.cast.findIndex((c) => isNamed(c) && c.character === actor);
  if (byId >= 0) return byId;
  return scene.cast[actor - 1]&&!isNamed(scene.cast[actor-1]) ? actor - 1 : -1;
}

/** Script actor number for a cast row. */
export const slotActor = (scene, slot) => (isNamed(scene.cast[slot]) ? scene.cast[slot].character : slot + 1);

/** Where each cast member stands when the scene starts (from the cast rows). */
export function castStarts(scene) {
  const out = new Map();
  scene.cast.forEach((c, slot) => {
    const visible = !!(c.character && (c.start.x || c.start.y));
    const resource = c.animation ? scene.animations?.get(c.animation) : null;
    if (!visible && !resource) return;
    const start = { x: c.start.x, y: c.start.y, dir: c.start.dir&3 };
    if (!visible) start.visible = false; // retain a prop's default artwork for a later placement
    if (resource) {
      start.animation = { index: null, key: `cast:${slot}`, start: 0, resource };
      if (!c.sprite) start.defaultAnimation = start.animation;
    }
    out.set(slotActor(scene, slot), start);
  });
  return out;
}

/** Characters seen in any cutscene cast, with a scene that bundles their portrait and sprites. */
let castIndex = null;
export function loadCastIndex() {
  castIndex ??= Promise.all([fetch('data/cast_index.json').then(r=>r.ok?r.json():{looks:[]}),projectCharacters()]).then(([j,characters])=>[...j.looks,...characters.map(customCastLook)]);
  return castIndex;
}

/**
 * What a scene file holds before the project's changes: its cast rows, entry ids and
 * script parts. Cast rows after the game's own are characters the editor added, in this
 * session or in an earlier one.
 */
function describeGameScene(entries) {
  const cast = entries.find((e) => !isScript(e.data) && isXlce(e.data) && parseXlce(e.data).rowSize === CAST_ROW);
  const table = cast ? parseXlce(cast.data) : null;
  return {
    castRows: table ? Array.from({ length: table.count }, (_, i) => table.row(i).slice()) : [],
    ids: new Set(entries.map((e) => e.id)),
    parts: new Map(entries.filter((e) => isScript(e.data)).map((e) => [e.id, e.data.slice()])),
  };
}

/** The game's own version of a scene (parts and cast, to compare with), in the shape of a loaded one. */
export function gameScene(scene) {
  const parts = [...scene.game.parts].map(([entryId, data]) => {
    const file = parseScriptFile(data), like = scene.parts.find((p) => p.entryId === entryId) ?? scene.parts[0];
    return { entryId, data, file, name: file.scripts[0]?.name ?? `entry ${entryId}`, bodyDurations: like?.bodyDurations, castActions: like?.castActions, weaponDurations: like?.weaponDurations };
  });
  const own = { fileName: scene.fileName, chapter: scene.chapter, chapterFile: scene.chapterFile, parts, castEntry: scene.castEntry,
    castRows: scene.game.castRows, cast: scene.game.castRows.map(readCastRow), animations: scene.animations, game: scene.game };
  for (const part of parts) part.castActors = own.cast.map((_, i) => slotActor(own, i));
  return own;
}

async function gameEntries(path) {
  const bytes = await source.readBase(path);
  if (!bytes) return null;
  try { return (await decodeDat(path, { bytes })).pakd.entries; } catch { return null; }
}

export async function loadCutscene(fileName) {
  const path = `event/scene/${fileName}`;
  const [dat, before] = await Promise.all([loadDat(path), gameEntries(path)]);
  const entries = dat.pakd.entries.map((e) => ({ id: e.id, data: e.data, offset: e.offset }));
  const parts = [];
  let castEntry = null;
  for (const e of entries) {
    if (isScript(e.data)) {
      const file = parseScriptFile(e.data);
      const main = file.scripts[0];
      parts.push({ entryId: e.id, data: e.data, offset: e.offset, origLength: e.data.length, file, name: main?.name ?? `entry ${e.id}`, helpers: file.scripts.slice(1).map((s) => s.name) });
    } else if (!castEntry && isXlce(e.data) && parseXlce(e.data).rowSize === CAST_ROW) {
      castEntry = e;
    }
  }
  const scene = {
    fileName, chapter: chapterOf(fileName), dat, parts, castEntry, entries,
    originalPack: dat.pack.slice(),
    added: new Set(), // entry ids copied in from other scenes since the scene was loaded
    released: new Set(), // portrait and sprite ids of characters taken out since then
    ends: new Map(), // added character -> part id -> where that part leaves them (carryAddedActor)
    game: describeGameScene(before ?? entries),
    compared: !!before, // false: the file is the game's own version already, or only the project has it
    copyOriginals: new Map(), // unit file copies changed (unitcopies.js): entry id -> data as loaded, null if added
  };
  readCast(scene);
  scene.animations = sceneActionResources(scene);
  const [durations,casts,weapons]=await Promise.all([bodyActionDurations(),effectBodyActions(),weaponActionDurations()]);
  for(const part of parts){part.bodyDurations=durations;part.castActions=casts;part.weaponDurations=weapons;}
  // Native 258 waits for the whole ability. A body's final sprite frame is
  // not the end of its particles; share the effect viewer's compiled lifetime.
  await refreshEffectDurations(scene);
  scene.original = scene.castRows.map((r) => r.slice());
  if (scene.game.castRows.length > scene.castRows.length) scene.game.castRows = scene.original.map((r) => r.slice());
  trackEnds(scene);
  return scene;
}

export async function refreshEffectDurations(scene){
  const parts=scene.parts,effectDurations=scene.effectDurations??=new Map();
  for(const part of parts)part.effectDurations=effectDurations;
  const effectIds=[...new Set(parts.flatMap(part=>buildTimeline(part).filter(s=>s.kind==='cast'&&Number.isInteger(s.effect)&&!effectDurations.has(s.effect)).map(s=>s.effect)))];
  if(effectIds.length){
    try{
      const bank=await loadSpellEffects();
      await Promise.all(effectIds.map(async id=>{if(id>=0&&id<bank.effects.count)effectDurations.set(id,(await loadEffectPlan(bank,id)).duration);}));
    }catch(error){scene.effectPreviewError=error.message;}
  }
}

function readCast(scene) {
  const table = scene.castEntry ? parseXlce(scene.castEntry.data) : null;
  scene.castRows = table ? Array.from({ length: table.count }, (_, i) => table.row(i)) : [];
  scene.cast = scene.castRows.map(readCastRow);
  for(const part of scene.parts)part.castActors=scene.cast.map((_,i)=>slotActor(scene,i));
}

export const hasEntry = (scene, id) => scene.entries.some((e) => e.id === id);
const sameBytes = (a, b) => !!a && !!b && a.length === b.length && a.every((x, i) => x === b[i]);
/** A cast row the editor added (in this session or before the scene was last saved). */
export const isAddedSlot = (scene, slot) => slot >= scene.game.castRows.length;
/** A cast row that differs from the game's own scene: Remove or Revert applies to it. */
export const castEdited = (scene, slot) => isAddedSlot(scene, slot) || !sameBytes(scene.game.castRows[slot], scene.castRows[slot]);
/** A cast row changed since the scene was loaded: there is something to save. */
export const castChanged = (scene, slot) => !sameBytes(scene.original[slot], scene.castRows[slot]);
export const partChanged = (scene, part) => !!part.isNew || part.data.length !== part.origLength
  || part.data.some((b, i) => b !== scene.originalPack[part.offset + i]);
export const sceneDirty = (scene) => scene.added.size > 0 || !!scene.artUpdated || scene.castRows.length !== scene.original.length || !!scene.partsRemoved
  || scene.castRows.some((_, i) => castChanged(scene, i)) || scene.parts.some((p) => partChanged(scene, p)) || copiesChanged(scene);

// ---- battle file copies (what joins read: see unitcopies.js) ----------------

/** The scene's copy of battle file `file`'s unit table, or null. */
export const unitCopy = (scene, file) => scene.entries.find((e) => e.id === copyId(file))?.data ?? null;

/** Replace (or add) the scene's copy of battle file `file`. */
export function setUnitCopy(scene, file, data) {
  const id = copyId(file);
  const e = scene.entries.find((x) => x.id === id);
  if (!scene.copyOriginals.has(id)) scene.copyOriginals.set(id, e ? e.data : null);
  if (e) e.data = data;
  else {
    scene.entries.push({ id, data });
    scene.entries.sort((a, b) => a.id - b.id);
  }
}

/** Put the copy back as loaded (an added one goes). */
export function revertUnitCopy(scene, file) {
  const id = copyId(file);
  if (!scene.copyOriginals.has(id)) return;
  const original = scene.copyOriginals.get(id);
  if (original) scene.entries.find((x) => x.id === id).data = original;
  else scene.entries.splice(scene.entries.findIndex((x) => x.id === id), 1);
  scene.copyOriginals.delete(id);
}

/** True when the copy was added or changed since the scene was loaded. */
export const copyTouched = (scene, file) => scene.copyOriginals.has(copyId(file));

function copiesChanged(scene) {
  for (const [id, original] of scene.copyOriginals) {
    const now = scene.entries.find((x) => x.id === id)?.data ?? null;
    if (!original || !now || original.length !== now.length || original.some((b, i) => b !== now[i])) return true;
  }
  return false;
}

/** Copy a character's portrait and sprite set in from a donor scene if this file lacks them. */
async function ensureResources(scene, look) {
  const need = [PORTRAIT_BASE + look.portrait, SPRITE_BASE + look.sprite].filter((id) => !hasEntry(scene, id));
  if(look.custom&&need.length){
    const object=await loadDat(`object/${look.custom.stem}00.dat`);
    for(const [id,sourceId]of [[PORTRAIT_BASE+look.portrait,0x10000+look.portrait],[SPRITE_BASE+look.sprite,look.sprite]])if(need.includes(id)){
      const entry=object.pakd.entries.find(e=>e.id===sourceId);if(!entry)throw new Error('Project character art is incomplete');
      scene.entries.push({id,data:entry.data.slice()});scene.added.add(id);need.splice(need.indexOf(id),1);
    }
  }
  for (const donorName of need.length ? look.donors : []) {
    const donor = await loadDat(`event/scene/${donorName}`);
    for (const id of [...need]) {
      const e = donor.pakd.entries.find((x) => x.id === id);
      if (!e) continue;
      scene.entries.push({ id, data: e.data.slice() });
      scene.added.add(id);
      need.splice(need.indexOf(id), 1);
    }
    if (!need.length) break;
  }
  if (need.length) throw new Error(`couldn't find resources ${need.map((n) => `0x${n.toString(16)}`).join(', ')} in the donor scenes`);
  scene.entries.sort((a, b) => a.id - b.id);
}

// ---- created characters' pictures --------------------------------------------
// A scene carries its own copy of each cast member's portrait and sprites, made when they were
// added. After their art is changed, the scenes that already have them need the new pictures.
const characterArt = new Map(); // object file -> its entries (the page reloads after an art import)

/** Created characters in this cast whose pictures differ from their art now: [{ name, slot, entries, palette }]. */
export async function outdatedArt(scene) {
  const out = [];
  for (const character of await projectCharacters()) {
    const slot = scene.cast.findIndex((c) => c.character === character.template && c.portrait === character.appearance && c.sprite === character.actor);
    if (slot < 0) continue;
    const path = `object/${character.stem}00.dat`;
    if (!characterArt.has(path)) characterArt.set(path, loadDat(path).then((dat) => dat.pakd.entries).catch(() => null));
    const art = await characterArt.get(path);
    if (!art) { characterArt.delete(path); continue; }
    const entries = [[PORTRAIT_BASE + character.appearance, 0x10000 + character.appearance], [SPRITE_BASE + character.actor, character.actor]]
      .map(([id, from]) => ({ id, data: art.find((e) => e.id === from)?.data }))
      .filter((e) => e.data && !sameBytes(e.data, scene.entries.find((x) => x.id === e.id)?.data));
    const palette = Number.isInteger(character.palette) && scene.castRows[slot][8] !== character.palette ? character.palette : null;
    if (entries.length || palette !== null) out.push({ name: character.name, slot, entries, palette });
  }
  return out;
}

/** Put the pictures outdatedArt() found into the scene. */
export function updateArt(scene, outdated) {
  for (const { slot, entries, palette } of outdated) {
    for (const { id, data } of entries) {
      const entry = scene.entries.find((x) => x.id === id);
      if (entry) entry.data = data.slice();
      else { scene.entries.push({ id, data: data.slice() }); scene.entries.sort((a, b) => a.id - b.id); }
    }
    if (palette !== null) { scene.castRows[slot][8] = palette; scene.cast[slot] = readCastRow(scene.castRows[slot]); }
  }
  if (outdated.length) scene.artUpdated = true;
}

async function lookPalette(look){
  if(Number.isInteger(look.palette))return look.palette;
  for(const name of look.donors??[]){
    const donor=await loadDat(`event/scene/${name}`);
    for(const e of donor.pakd.entries){
      if(!isXlce(e.data))continue;
      const table=parseXlce(e.data);if(table.rowSize!==CAST_ROW)continue;
      for(let i=0;i<table.count;i++){
        const r=table.row(i),c=readCastRow(r);
        if(c.character===look.character&&c.sprite===look.sprite)return r[8];
      }
    }
  }
  return 0;
}

// Natives whose first argument is an actor (besides the step kinds the
// timeline decodes): numbered actor_* natives, binds, talk, and a few
// unnamed ones seen with actor numbers.
const ACTOR_FIRST = new Set([105, 106, 161, 165, 175, 125]);
const takesActor = (native, name) => ACTOR_FIRST.has(native) || name.startsWith('actor_')
  || (native >= 27 && native <= 32) || (native >= 288 && native <= 293);

/** Actors the game's own version of this scene commands. */
function gameActors(scene) {
  if (scene.game.actors) return scene.game.actors;
  const out = new Set();
  for (const data of scene.game.parts.values()) {
    const file = parseScriptFile(data);
    for (const s of file.scripts) for (const fn of s.functions) for (const op of functionOps(file, s, fn)) {
      if (op.type === 'call' && takesActor(op.native, op.name) && typeof op.args[0]?.value === 'number') out.add(op.args[0].value);
    }
  }
  return scene.game.actors = out;
}

/** Every immediate actor argument equal to `actor`, across all parts. */
function actorRefs(scene, actor) {
  const out = [];
  for (const part of scene.parts) {
    for (const s of part.file.scripts) {
      for (const fn of s.functions) {
        for (const op of functionOps(part.file, s, fn)) {
          const a = op.type === 'call' && takesActor(op.native, op.name) ? op.args[0] : null;
          if (a?.kind === 'imm' && a.value === actor) out.push({ part, at: a.at });
        }
      }
    }
  }
  return [...new Map(out.map((r) => [`${r.part.entryId}:${r.at}`, r])).values()];
}

/**
 * Give cast slot `slot` (0-based) another character's look. Their portrait
 * and sprite set are copied in from a donor scene when needed. A named
 * character is addressed by id, so the scripts' references to the old
 * character are renamed too (and put back by revertCastSlot).
 */
export async function setCastLook(scene, slot, look) {
  if (scene.cast.some((c, i) => i !== slot && isNamed(c) && c.character === look.character)) {
    throw new Error('that character is already in this scene’s cast');
  }
  const palette = await lookPalette(look);
  await ensureResources(scene, look);
  const own = scene.game.castRows[slot], ownLook = own && readCastRow(own);
  if (ownLook && ownLook.character === look.character && ownLook.portrait === look.portrait && ownLook.sprite === look.sprite) {
    replaceCastRow(scene, slot, own);
    return;
  }
  const row = scene.castRows[slot].slice(), r = view(row);
  r.setUint16(0, look.character, true);
  r.setUint16(2, look.portrait, true);
  r.setUint16(4, 0, true);
  r.setUint16(6, look.sprite, true);
  row[8] = palette;
  replaceCastRow(scene, slot, row);
}

/** Change a cast row, and what the scripts call that slot: its character id, or row + 1 for a generic unit. */
function replaceCastRow(scene, slot, row) {
  const shared = () => !isNamed(scene.cast[slot]) && scene.cast.some((c) => isNamed(c) && c.character === slot + 1);
  const from = slotActor(scene, slot), wasShared = shared();
  releaseLook(scene, slot);
  scene.castRows[slot].set(row);
  scene.cast[slot] = readCastRow(scene.castRows[slot]);
  const to = slotActor(scene, slot);
  // A generic unit whose row number is also a named cast member's id shares that number: leave it.
  if (from !== to && !wasShared && !shared()) {
    for (const ref of actorRefs(scene, from)) view(ref.part.data).setInt16(ref.at + 1, to, true);
    reparse(scene);
  }
  for(const part of scene.parts)part.castActors=scene.cast.map((_,i)=>slotActor(scene,i));
  trackEnds(scene);
}

/** Put a cast row back to the game's own character, or take an added character out. */
export function revertCastSlot(scene, slot, options) {
  if (isAddedSlot(scene, slot)) removeAddedActor(scene, slotActor(scene, slot), options);
  else replaceCastRow(scene, slot, scene.game.castRows[slot]);
}

/** The portrait and sprites of this slot may no longer be needed: encodeScene drops them if nothing uses them. */
function releaseLook(scene, slot) {
  const c = scene.cast[slot];
  if (c?.portrait) scene.released.add(PORTRAIT_BASE + c.portrait);
  if (c?.sprite) scene.released.add(SPRITE_BASE + c.sprite);
}

function writeCastTable(scene, rows) {
  const head = scene.castEntry.data.subarray(0, 16);
  const out = new Uint8Array((16 + rows.length * CAST_ROW + 1 + 15) & ~15); // align16(len + 1)
  out.set(head, 0);
  view(out).setUint32(4, rows.length, true);
  rows.forEach((r, i) => out.set(r, 16 + i * CAST_ROW));
  scene.castEntry.data = out;
  readCast(scene);
}

/** Add a character to the cast; returns their script actor number. */
export async function addCastRow(scene, look, start = { x: 0, y: 0, dir: 0 }) {
  if (!scene.castEntry) throw new Error('this scene has no cast table');
  if (scene.cast.some((c) => isNamed(c) && c.character === look.character)) throw new Error('that character is already in this scene’s cast');
  await ensureResources(scene, look);
  const row = new Uint8Array(CAST_ROW);
  const v = view(row);
  v.setUint16(0, look.character, true);
  v.setUint16(2, look.portrait, true);
  v.setUint16(6, look.sprite, true);
  row.set([await lookPalette(look), start.x, start.y, start.dir], 8);
  writeCastTable(scene, [...scene.castRows.map((r) => r.slice()), row]);
  return look.character;
}

/** Set an added character's start position bytes (the game's rows match each character's first placement). */
export function setCastStart(scene, slot, start) {
  scene.castRows[slot].set([start.x, start.y, start.dir], 9);
  scene.cast[slot] = readCastRow(scene.castRows[slot]);
}

export function removeCastRow(scene, slot) {
  if (!isAddedSlot(scene, slot)) throw new Error('only added cast rows can be removed');
  releaseLook(scene, slot);
  writeCastTable(scene, scene.castRows.filter((_, i) => i !== slot).map((r) => r.slice()));
}

// ---- commands --------------------------------------------------------------

function reparse(scene) {
  for (const part of scene.parts) part.file = parseScriptFile(part.data);
}

function setPartData(scene, part, data) {
  part.data = data;
  part.file = parseScriptFile(data);
  const e = scene.entries.find((x) => x.id === part.entryId);
  e.data = data;
}

/** Instruction range [start, count] of a step's command: its argument pushes and the call. */
export function stepRange(part, step) {
  const code = part.file.scripts[step.script].code;
  const call = code.findIndex((c) => c.at === step.at);
  if (call < 0) throw new Error('command not found in its script');
  let start = call;
  const pushed = (step.refs ?? []).filter((r) => r.at !== null && r.at !== undefined).length;
  for (let k = 0; k < pushed && start > 0; k++) {
    const op = code[start - 1].op;
    if (!(op === 79 || op === 78 || op === 80 || op === 72 || (op >= 62 && op <= 65))) break;
    start--;
  }
  return [start, call - start + 1];
}

/**
 * Insert commands ([{native, args}]) into script `si` of a part before
 * instruction `index`. Positions after the edit move with the code.
 */
export function insertCommands(scene, part, si, index, commands) {
  const bytes = commands.map((c) => encodeCall(c.native, c.args));
  const all = new Uint8Array(bytes.reduce((n, b) => n + b.length, 0));
  let o = 0;
  for (const b of bytes) { all.set(b, o); o += b.length; }
  setPartData(scene, part, spliceCode(part.data, si, index, 0, all));
}

/** Unscripted battle records in this archive, including alternate encounter variants. */
export function battleDraftRecords(scene) {
  const stage=Number(/_ST_(\d+)/i.exec(scene?.fileName??'')?.[1]);
  return (scene?.chapterFile?.allRecords()??[]).filter(r=>r.stage===stage&&r.battleStage&&!scene.entries.some(e=>e.id===r.scene));
}

/** Resolve the displayed existing part or selected battle draft to its chapter record. */
export function sceneRecord(scene,part,draftIndex=null) {
  const stage=Number(/_ST_(\d+)/i.exec(scene?.fileName??'')?.[1]);
  const records=scene?.chapterFile?.allRecords().filter(r=>r.stage===stage)??[];
  if(part)return records.find(r=>r.scene===part.entryId)??null;
  const drafts=battleDraftRecords(scene);
  return drafts.find(r=>r.i===draftIndex)??drafts[0]??(records.length===1?records[0]:null);
}

/** Create the scene resource expected by a linked, previously scriptless chapter record. */
export async function addBattleScenePart(scene,record,{opening=false}={}) {
  if(!record?.battleStage||!record.scene||record.stage!==Number(/_ST_(\d+)/i.exec(scene.fileName)?.[1]))throw new Error('A new cutscene needs an unambiguous battle-linked story record.');
  if(scene.entries.some(e=>e.id===record.scene))throw new Error('That scene resource ID is already occupied.');
  const template=await loadCutscene('C1_ST_010.dat'),donor=template.parts[0];
  const data=blankScriptFromTemplate(donor.data),file=parseScriptFile(data);
  const part={entryId:record.scene,data,file,offset:-1,origLength:0,isNew:true,name:file.scripts[0].name,helpers:[],animations:[],castActors:[],
    bodyDurations:donor.bodyDurations,castActions:donor.castActions,weaponDurations:donor.weaponDurations};
  scene.entries.push({id:part.entryId,data});scene.entries.sort((a,b)=>a.id-b.id);scene.parts.push(part);
  if (opening) finishBattleOpening(scene, part);
  return part;
}

const EMPTY_INDEX = new Uint8Array([0x49, 0x44, 0x58, 0x30, 0, 0, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0]); // 'IDX0', no resources (as C1_ST_020 entry 0x8006)

function addEmptyIndex(scene, part) {
  const id = 0x8000 + part.entryId;
  if (scene.entries.some(entry => entry.id === id)) return;
  scene.entries.push({ id, data: EMPTY_INDEX.slice() });
  scene.entries.sort((a, b) => a.id - b.id);
  part.addedIndex = true;
}

// Start with the same screen transition as stock battle openings. Formation
// leaves the field hidden until the scene runs this transition.
export function finishBattleOpening(scene, part) {
  addEmptyIndex(scene, part);
  const main = part.file.scripts[0];
  const fn = main.functions[main.events[0] >= 0 ? main.events[0] : 0];
  const ops = functionOps(part.file, main, fn);
  if (!ops.some(op => op.native === 2)) {
    insertBefore(scene, part, null, [{ native: 2, args: [30] }, { native: 6, args: [] }]);
  }
  if (!ops.some(op => op.native === 1)) {
    insertAtEnd(scene, part, [{ native: 1, args: [] }]);
  }
}

/** A new, empty part for an in-battle event (chapter.js addBattleEvent), with the empty resource index stock parts have. */
export async function addEventPart(scene, record) {
  const part = await addBattleScenePart(scene, record);
  addEmptyIndex(scene, part);
  part.addedEvent = true;
  // Stock in-battle parts end with native 1 before their return (the smallest,
  // C1_ST_020 cut_scene_1_120, is just a tutorial call, native 1, return).
  const main = part.file.scripts[0];
  insertCommands(scene, part, 0, main.functions[main.events[0] >= 0 ? main.events[0] : 0].start, [{ native: 1, args: [] }]);
  return part;
}

/** Insert before a step's command (or at the start of the main function with no step). */
export function insertBefore(scene, part, step, commands) {
  if (step) {
    const [start] = stepRange(part, step);
    insertCommands(scene, part, step.script, start, commands);
  } else {
    const main = part.file.scripts[0];
    const fn = main.functions[main.events[0] >= 0 ? main.events[0] : 0];
    insertCommands(scene, part, 0, fn.start, commands);
  }
}

/** Insert at the end of the part's main script: before its closing command (native 1) where it has one. */
export function insertAtEnd(scene, part, commands) {
  const main = buildTimeline(part).filter((s) => s.script === 0);
  const close = main.filter((s) => s.native === 1).at(-1);
  if (close) insertBefore(scene, part, close, commands);
  else if (main.length) insertAfter(scene, part, main.at(-1), commands);
  else insertBefore(scene, part, null, commands);
}

/** Insert right after a step's command. */
export function insertAfter(scene, part, step, commands) {
  const [start, count] = stepRange(part, step);
  insertCommands(scene, part, step.script, start + count, commands);
}

export function deleteStep(scene, part, step) {
  const [start, count] = fadeCommands(part, step)?.range ?? stepRange(part, step);
  setPartData(scene, part, spliceCode(part.data, step.script, start, count));
}

const FADE_PAIR = new Map([[163, 159], [159, 163]]);

/** One script's commands in code order: { native, args, at, start, count }. */
function scriptCalls(part, si) {
  const script = part.file.scripts[si];
  return script.functions.flatMap((fn) => functionOps(part.file, script, fn)).filter((op) => op.type === 'call')
    .map((op) => { const [start, count] = stepRange(part, { script: si, at: op.at, refs: op.args }); return { ...op, start, count }; })
    .sort((a, b) => a.start - b.start);
}

/**
 * The commands of one fade: the game fades a character with 163 and 159 together, and 122
 * waits for the fades before it. `range` covers the pair, and the wait when no other fade
 * shares it; `pair` is the other command of the two. Null when the step is not a fade.
 */
function fadeCommands(part, step) {
  if (!FADE_PAIR.has(step.native)) return null;
  const calls = scriptCalls(part, step.script), k = calls.findIndex((c) => c.at === step.at);
  if (k < 0) return null;
  const follows = (i) => i > 0 && i < calls.length && calls[i - 1].start + calls[i - 1].count === calls[i].start;
  const isPair = (c) => c?.native === FADE_PAIR.get(step.native) && c.args[0]?.value === calls[k].args[0]?.value && c.args[1]?.value === calls[k].args[1]?.value;
  let first = k, last = k, pair = null;
  if (follows(k + 1) && isPair(calls[k + 1])) { pair = calls[k + 1]; last = k + 1; }
  else if (follows(k) && isPair(calls[k - 1])) { pair = calls[k - 1]; first = k - 1; }
  const shared = follows(first) && FADE_PAIR.has(calls[first - 1].native);
  if (follows(last + 1) && calls[last + 1].native === 122 && !shared) last++;
  return { pair, range: [calls[first].start, calls[last].start + calls[last].count - calls[first].start] };
}

// ---- pieces of a step, and undo -------------------------------------------------
// A walk's via points are separate commands (103, or 117 in a helper script
// that walks its own bound actor) queued before the walk command.

/** Add a via point to walk step `move` before its via point `index` (default: last, right before the walk). */
export function addWaypoint(scene, part, move, x, y, index = null) {
  const bound = move.refs?.[0]?.kind === 'bound';
  if (!bound && typeof move.actor !== 'number') throw new Error('this walk’s character is worked out while the scene runs, so a via point can’t be added');
  const before = move.waypoints?.[index ?? Infinity] ?? move;
  const command = bound ? { native: 117, args: [x, y] } : COMMANDS.walkVia(move.actor, x, y);
  const [start] = stepRange(part, before);
  insertCommands(scene, part, before.script, start, [command]);
}

/** Remove one via point (a waypoint step) from its walk. */
export function removeWaypoint(scene, part, waypoint) { deleteStep(scene, part, waypoint); }

const isLook = (id) => (id >= PORTRAIT_BASE && id < PORTRAIT_BASE + 0x1000) || (id >= SPRITE_BASE && id < SPRITE_BASE + 0x10000);

/** Every part's script bytes, the cast and its portraits and sprites, to put back with restoreScripts (undo). */
export function snapshotScripts(scene) {
  return {
    parts: scene.parts.map((p) => ({ id: p.entryId, data: p.data.slice() })),
    cast: scene.castEntry?.data.slice() ?? null,
    looks: scene.entries.filter((e) => isLook(e.id)).map((e) => ({ id: e.id, data: e.data })),
    added: new Set(scene.added), released: new Set(scene.released),
  };
}

/** Put back a snapshotScripts() state. Returns false when the scene gained or lost a part since. */
export function restoreScripts(scene, snap) {
  if (snap.parts.length !== scene.parts.length || snap.parts.some((s, i) => scene.parts[i].entryId !== s.id)) return false;
  snap.parts.forEach((s, i) => setPartData(scene, scene.parts[i], s.data.slice()));
  if (scene.castEntry) scene.castEntry.data = snap.cast.slice();
  scene.entries = [...scene.entries.filter((e) => !isLook(e.id)), ...snap.looks.map((e) => ({ ...e }))].sort((a, b) => a.id - b.id);
  scene.added = new Set(snap.added);
  scene.released = new Set(snap.released);
  readCast(scene);
  trackEnds(scene);
  return true;
}

/** True when the scripts and cast are byte for byte those of a snapshot. */
export function matchesSnapshot(scene, snap) {
  return snap.parts.length === scene.parts.length && snap.parts.every((s, i) => scene.parts[i].entryId === s.id && sameBytes(s.data, scene.parts[i].data))
    && (snap.cast ? sameBytes(snap.cast, scene.castEntry?.data) : !scene.castEntry);
}

export function revertPart(scene, part) {
  if(part.isNew){scene.entries=scene.entries.filter(e=>e.id!==part.entryId&&!(part.addedIndex&&e.id===0x8000+part.entryId));scene.parts=scene.parts.filter(p=>p!==part);return;}
  const original = scene.originalPack.slice(part.offset, part.offset + part.origLength);
  setPartData(scene, part, original);
  // A character added since the scene was loaded has no start here any more: as the part before leaves them.
  scene.cast.forEach((_, slot) => {
    const actor = slotActor(scene, slot);
    if (!isAddedSlot(scene, slot) || actorSetup(part, actor) || duringBattle(scene, part)) return;
    const before = partBefore(scene, part);
    insertBefore(scene, part, null, setupCommands(actor, before && addedActorEnd(scene, before, actor)));
  });
  trackEnds(scene);
}

/**
 * Take an editor-made event part saved earlier out of the scene file, with its
 * resource index (0x8000 + id). Its story record goes separately
 * (chapter.removeSavedBattleEvent).
 */
export function removeSavedPart(scene, part) {
  scene.entries = scene.entries.filter((e) => e.id !== part.entryId && e.id !== 0x8000 + part.entryId);
  scene.parts = scene.parts.filter((p) => p !== part);
  scene.partsRemoved = true;
}

/** Bytes of the scene's .dat with the cast edits and any copied-in resources. */
export async function encodeScene(scene) {
  const used = new Set();
  for (const c of scene.cast) { used.add(PORTRAIT_BASE + c.portrait); used.add(SPRITE_BASE + c.sprite); }
  // drop copied-in resources no slot uses any more (reverted, removed or swapped again)
  const copied = (id) => scene.added.has(id) || (scene.released.has(id) && !scene.game.ids.has(id));
  const scripts = new Set(scene.parts.map((p) => p.entryId));
  const entries = scene.entries.filter((e) => !copied(e.id) || used.has(e.id))
    // and the code copies earlier edits left behind, in the parts the project changed
    .map((e) => (scripts.has(e.id) && !sameBytes(e.data, scene.game.parts.get(e.id)) ? { ...e, data: compactScript(e.data) } : e));
  return encodeDat(buildPakdWithIds(entries), scene.dat.entryName);
}

// Commands the editor can add, as natives and argument lists.
export const COMMANDS = {
  place: (actor, x, y, dir) => ({ native: 143, args: [actor, x, y, dir] }),
  walkVia: (actor, x, y) => ({ native: 103, args: [actor, x, y] }),
  walk: (actor, x, y, speed = 5) => ({ native: 95, args: [actor, x, y, speed] }),
  fly: (actor, x, y, speed = 0) => ({ native: 96, args: [actor, x, y, speed] }),
  body: (actor, action) => [{ native:210,args:[actor,action] },{native:67,args:[actor]}],
  weapon: (actor, weapon = -1) => [{native:212,args:[actor,weapon]},{native:67,args:[actor]}],
  cast: (actor, effect, x, y) => ({native:258,args:[actor,effect,x,y]}),
  waitWalk: (actor) => ({ native: 105, args: [actor] }),
  face: (actor, dir) => ({ native: 47, args: [actor, dir] }),
  talk: (actor, msg, box = 27) => ({ native: box, args: [actor, msg] }),
  closeDialogue: () => ({ native: 44, args: [] }),
  wait: (frames) => ({ native: 0, args: [frames] }),
  notice: (msg) => ({ native: 268, args: [msg] }),
  // Show/hide: the game fades actors with 163 and 159 together (actor, alpha, frames), then 122 waits.
  fade: (actor, alpha, frames) => [{ native: 163, args: [actor, alpha, frames] }, { native: 159, args: [actor, alpha, frames] }, { native: 122, args: [] }],
  hideNow: (actor) => [{ native: 163, args: [actor, 0, 0] }, { native: 159, args: [actor, 0, 0] }],
  showNow: (actor) => [{ native: 163, args: [actor, 255, 0] }, { native: 159, args: [actor, 255, 0] }],
};

export const TALK_BOXES = {
  27: 'Lower box · close after speech', 28: 'Upper box · close after speech',
  29: 'Lower box · leave open', 30: 'Upper box · leave open',
  31: 'Lower box · continue immediately', 32: 'Upper box · continue immediately',
};

// ---- characters added to a scene stay in its later parts ---------------------
// An added character starts every part hidden (addCharacter puts hideNow at the
// start of each part). Once placed or shown in one part, each later part starts
// with them where the part before it in the story left them: placed there and
// shown at once, or hidden. The setup sits at the very start of the part's main
// function. A later part whose start was changed by hand keeps that start.
// Parts that play during a battle get no setup: there the character is a unit of
// the battle, wherever the battle has it. The game's own scenes only ever have
// such cast members speak in those parts; placing them would move the unit.

/** Is `op` a command with literal values, naming `actor` when one is given? */
const literal = (op, native, actor = null) => op?.type === 'call' && op.native === native
  && op.args.every((a) => typeof a?.value === 'number') && (actor === null || op.args[0].value === actor);

/**
 * The setup groups at the very start of a part's main function: per actor an
 * optional place, then show-at-once or hide-at-once. [{ actor, ops, pos, shown }]
 */
function setupGroups(part) {
  const main = part.file.scripts[0];
  const fn = main.functions[main.events[0] >= 0 ? main.events[0] : 0];
  const ops = functionOps(part.file, main, fn), out = [];
  for (let k = 0; k < ops.length;) {
    const place = literal(ops[k], 143) ? ops[k] : null;
    const show = ops[place ? k + 1 : k], pair = ops[place ? k + 2 : k + 1];
    const actor = (place ?? show)?.args?.[0]?.value;
    if (!literal(show, 163, actor) || !literal(pair, 159, actor) || show.args[1].value !== pair.args[1].value || show.args[2].value || pair.args[2].value) break;
    out.push({ actor, ops: place ? [place, show, pair] : [show, pair], shown: show.args[1].value > 0,
      pos: place && { x: place.args[1].value, y: place.args[2].value, dir: place.args[3].value } });
    k += place ? 3 : 2;
  }
  return out;
}

/** The setup of `actor` at the start of a part: { pos, shown, ops }, or null. */
export const actorSetup = (part, actor) => setupGroups(part).find((g) => g.actor === actor) ?? null;

/** The setup that starts a part with an actor as `end` ({ x, y, dir, shown }, or null: hidden, no position). */
const setupCommands = (actor, end) => [
  ...(end ? [COMMANDS.place(actor, end.x, end.y, end.dir)] : []),
  ...(end?.shown ? COMMANDS.showNow(actor) : COMMANDS.hideNow(actor)),
];

/** Where an added character is at the end of a part: { x, y, dir, shown } or null if never placed. */
export function addedActorEnd(scene, part, actor) {
  const steps = buildTimeline(part);
  const pos = stateAt(steps, steps.length - 1, castStarts(scene)).actors.get(actor);
  if (!pos) return null;
  let shown = false; // added characters start each part hidden
  for (const s of steps) {
    if (s.actor !== actor) continue;
    if (s.kind === 'fade' && typeof s.alpha === 'number') shown = s.alpha > 0;
    else if (s.kind === 'remove') shown = false;
  }
  return { x: pos.x, y: pos.y, dir: pos.dir ?? 0, shown };
}

/** One text for "where they stand": a hidden character's position doesn't matter. */
const standing = (at) => (at?.shown ? `${at.x},${at.y},${at.dir}` : 'hidden');

const BATTLE_GROUPS = new Set([1, 2, 5]); // turn start, action end, turn end (scenetriggers.js)

/**
 * Does this part play over a running battle? Its story record starts it on a turn or action, or
 * it goes on from a part that does. A part that opens the screen itself (native 2) is a scene of
 * its own, such as the one after a victory.
 */
export function duringBattle(scene, part, seen = new Set()) {
  if (!part || !scene.chapterFile || seen.has(part)) return false;
  seen.add(part);
  if (buildTimeline(part).some((s) => s.native === 2)) return false;
  const record = sceneRecord(scene, part);
  if (!record) return false;
  const groups = (scene.chapterFile.triggers.entries.get(record.invk) ?? []).map((t) => t.group);
  if (groups.length) return groups.some((g) => BATTLE_GROUPS.has(g));
  return scene.chapterFile.allRecords().some((r) => r.stage === record.stage && r.nextScene === record.scene
    && duringBattle(scene, scene.parts.find((p) => p.entryId === r.scene), seen));
}

/** Start every part with a newly added character hidden, until they are placed. */
export function hideInParts(scene, actor) {
  for (const part of scene.parts) if (!duringBattle(scene, part)) insertBefore(scene, part, null, COMMANDS.hideNow(actor));
}

/** The part that comes before `part` in the story, leaving out what plays during a battle (null for the first). */
export function partBefore(scene, part) {
  const seen = new Set([part]);
  let before = linkedBefore(scene, part);
  while (before && !seen.has(before) && duringBattle(scene, before)) { seen.add(before); before = linkedBefore(scene, before); }
  return seen.has(before) ? null : before;
}

/** The part whose story record leads to `part`, else the one before it in the file. */
function linkedBefore(scene, part) {
  const index = scene.parts.indexOf(part);
  const stage = Number(/_ST_(\d+)/i.exec(scene.fileName)?.[1]);
  const records = scene.chapterFile?.allRecords().filter((r) => r.stage === stage && r.nextScene) ?? [];
  const seen = new Set([part.entryId]);
  let from = [part.entryId];
  while (from.length) { // steps without a script (a join, a reward) can sit between two parts
    const back = [...new Set(records.filter((r) => from.includes(r.nextScene)).map((r) => r.scene))].filter((id) => !seen.has(id));
    const parts = back.map((id) => scene.parts.findIndex((p) => p.entryId === id)).filter((k) => k >= 0 && k < index);
    if (parts.length) return scene.parts[Math.max(...parts)];
    back.forEach((id) => seen.add(id));
    from = back.filter((id) => !scene.parts.some((p) => p.entryId === id));
  }
  return scene.parts[index - 1] ?? null;
}

/** Does this part start with an added character where the part before it leaves them? */
export function followsPartBefore(scene, part, actor) {
  const setup = actorSetup(part, actor), before = partBefore(scene, part);
  return !!setup && !!before && standing(setup.shown ? { ...setup.pos, shown: !!setup.pos } : null) === standing(addedActorEnd(scene, before, actor));
}

/** Remember where each part leaves the added characters: carryAddedActor compares later parts with it. */
function trackEnds(scene, only = null) {
  if (only === null) scene.ends.clear();
  scene.cast.forEach((_, slot) => {
    const actor = slotActor(scene, slot);
    if (isAddedSlot(scene, slot) && (only === null || only === actor)) {
      scene.ends.set(actor, new Map(scene.parts.map((p) => [p.entryId, standing(addedActorEnd(scene, p, actor))])));
    }
  });
}

/**
 * Carry an added character from `fromPart` through the later parts of the scene, along the
 * story's own order. A part that didn't start where the part before it left them (its start was
 * changed by hand) stays as it is, unless `force` names it.
 */
export function carryAddedActor(scene, fromPart, actor, { force = null } = {}) {
  const parts = scene.parts, moved = new Set([fromPart]), was = scene.ends.get(actor);
  for (let k = parts.indexOf(fromPart) + 1; k > 0 && k < parts.length; k++) {
    const part = parts[k];
    if (duringBattle(scene, part)) { clearActorStart(scene, part, actor); continue; } // written by an older editor
    const before = partBefore(scene, part);
    if (!moved.has(before)) continue;
    const setup = actorSetup(part, actor);
    const start = standing(setup?.shown ? { ...setup.pos, shown: !!setup.pos } : null);
    if (part !== force && start !== (was?.get(before.entryId) ?? 'hidden')) continue;
    if (!setup && was?.has(part.entryId) && part !== force) continue; // its start was taken out by hand
    moved.add(part);
    const end = addedActorEnd(scene, before, actor);
    if (setup && setup.shown === !!end?.shown && !!setup.pos === !!end && (!end || ['x', 'y', 'dir'].every((f) => setup.pos[f] === end[f]))) continue;
    clearActorStart(scene, part, actor);
    insertBefore(scene, part, null, setupCommands(actor, end));
  }
  trackEnds(scene, actor);
}

/** Start `part` with an added character where the part before it leaves them, and carry that on. */
export function followPartBefore(scene, part, actor) {
  const before = partBefore(scene, part);
  if (before) carryAddedActor(scene, before, actor, { force: part });
}

/**
 * Start part `part` with added character `actor` standing at `pos` ({ x, y, dir },
 * shown at once), or hidden when pos is null, and carry that into the later parts
 * (not in a battle-map scene, whose later parts play during the battle: there a
 * unit is wherever the battle has it).
 */
export function setActorStart(scene, part, actor, pos, { carry = true } = {}) {
  clearActorStart(scene, part, actor);
  insertBefore(scene, part, null, setupCommands(actor, pos && { ...pos, shown: true }));
  if (carry) carryAddedActor(scene, part, actor);
}

/**
 * Have an added character end part `part` at `pos` ({ x, y, dir }): the last place or walk
 * that moves them goes there. Without one, they stand there from the part's start.
 */
export function setActorEnd(scene, part, actor, pos, { carry = true } = {}) {
  const setup = new Set(actorSetup(part, actor)?.ops.map((op) => op.at));
  const own = () => buildTimeline(part).filter((s) => s.actor === actor);
  const last = own().filter((s) => s.kind === 'place' || s.kind === 'move').at(-1);
  if (!last || (last.script === 0 && setup.has(last.at)) || fieldLock(last, 'x') || fieldLock(last, 'y')) {
    setActorStart(scene, part, actor, pos, { carry });
    return;
  }
  setStepField(part, last, 'x', pos.x);
  setStepField(part, last, 'y', pos.y);
  if (addedActorEnd(scene, part, actor)?.dir !== pos.dir) {
    const steps = own(), at = steps.findIndex((s) => s.script === last.script && s.at === last.at);
    const turn = steps.slice(at + 1).filter((s) => s.kind === 'face').at(-1);
    if (turn && !fieldLock(turn, 'dir')) setStepField(part, turn, 'dir', pos.dir);
    else if (last.kind === 'place' && last.dir !== undefined && !fieldLock(last, 'dir')) setStepField(part, last, 'dir', pos.dir);
    else {
      const wait = buildTimeline(part).find((s) => s.script === last.script && s.at > last.at && s.native === WAIT_MOVE && s.args[0] === actor);
      insertAfter(scene, part, wait ?? last, [COMMANDS.face(actor, pos.dir)]);
    }
  }
  if (carry) carryAddedActor(scene, part, actor);
}

/** Remove the place / show / hide steps for `actor` at the very start of a part. */
export function clearActorStart(scene, part, actor) {
  const setup = actorSetup(part, actor);
  if (!setup) return;
  const first = stepRange(part, { script: 0, at: setup.ops[0].at, refs: setup.ops[0].args })[0];
  const [at, count] = stepRange(part, { script: 0, at: setup.ops.at(-1).at, refs: setup.ops.at(-1).args });
  setPartData(scene, part, spliceCode(part.data, 0, first, at + count - first));
}

/** Insert at the start of a part's main script, after the setup of the added characters. Returns the instruction index. */
export function insertAtStart(scene, part, commands) {
  const main = part.file.scripts[0], last = setupGroups(part).at(-1)?.ops.at(-1);
  const index = last ? stepRange(part, { script: 0, at: last.at, refs: last.args }).reduce((a, b) => a + b)
    : main.functions[main.events[0] >= 0 ? main.events[0] : 0].start;
  insertCommands(scene, part, 0, index, commands);
  return index;
}

/** Delete every command of a part that names `actor`: steps, shows and hides, and waits for them. */
function deleteActorCommands(scene, part, actor) {
  for (let guard = 0; guard < 2000; guard++) {
    let found = null, close = null;
    part.file.scripts.some((_, si) => {
      const calls = scriptCalls(part, si), k = calls.findIndex((c) => takesActor(c.native, c.name) && c.args[0]?.value === actor);
      if (k < 0) return false;
      const step = (c) => ({ script: si, at: c.at, native: c.native, refs: c.args });
      const next = calls[k + 1], talks = (c) => !!c && !!(TALK[c.native] || TALK[c.native - 261]);
      found = step(calls[k]);
      // the box closed right after their line, unless a line before it left it open
      if (talks(calls[k]) && next?.native === 44 && next.start === calls[k].start + calls[k].count && !talks(calls[k - 1])) close = step(next);
      return true;
    });
    if (!found) return;
    if (close) deleteStep(scene, part, close); // first: it comes after the line, so the line stays where it is
    deleteStep(scene, part, close ? { ...found, at: scriptCalls(part, found.script).find((c) => takesActor(c.native, c.name) && c.args[0]?.value === actor).at } : found);
  }
}

/** Does the game's own version of this scene command `actor`? */
export const inGameScript = (scene, actor) => gameActors(scene).has(actor);

/**
 * Take the steps and lines of a unit that was added to a battle-map scene out of its parts.
 * Parts the editor made (battle events) have their own Remove and stay; a unit the game's
 * scene commands too only loses the start the editor gave it.
 */
export function removeSceneUnit(scene, actor, startPart = null) {
  const own = inGameScript(scene, actor);
  for (const part of scene.parts) {
    if (!own && scene.game.parts.has(part.entryId)) deleteActorCommands(scene, part, actor);
    else if (part === startPart) clearActorStart(scene, part, actor);
  }
}

/**
 * Take an added character out of the scene: every command that names them, then their cast row.
 * With `stillInBattle` their lines during the battle stay: those are the battle unit's. The
 * editor's own battle events have their own Remove.
 */
export function removeAddedActor(scene, actor, { stillInBattle = false } = {}) {
  const slot = scene.cast.findIndex((c, i) => isAddedSlot(scene, i) && slotActor(scene, i) === actor);
  if (slot < 0) return false;
  const own = inGameScript(scene, actor);
  for (const part of scene.parts) {
    const inGame = scene.game.parts.has(part.entryId);
    if ((own && inGame) || (duringBattle(scene, part) && (stillInBattle || !inGame))) clearActorStart(scene, part, actor);
    else deleteActorCommands(scene, part, actor);
  }
  removeCastRow(scene, slot);
  scene.ends.delete(actor);
  return true;
}

// ---- positions -------------------------------------------------------------
// Literal arguments can be replaced in place without changing branch offsets.
// Table-backed arguments become local immediates, preserving shared tables.

/** Editable fields of a step: field -> index into step.refs. */
export function stepFields(step) {
  const actor=typeof step.actor==='number'?{actor:0}:{};
  switch(step.kind){
    case 'place':return {...actor,x:1,y:2,...(step.dir!==undefined?{dir:3}:{})};
    case 'move':return {...actor,x:1,y:2,...(step.duration!==undefined?{duration:3}:step.speed!==undefined?{speed:3}:{})};
    case 'waypoint':return {...actor,x:1,y:2};
    case 'face':return {...actor,dir:1};
    case 'anim':return {...actor,anim:1};
    case 'body':return {...actor,action:1};
    case 'weapon':return {...actor,weapon:1};
    case 'cast':return {...actor,effect:1,x:2,y:3};
    case 'worldOffset':return {...actor,dx:1,dh:2,dz:3};
    case 'nudge':return {...actor,dx:1,dy:2};
    case 'talk':return {...actor,msg:1,box:-1};
    case 'narration':return {msg:step.notice?0:1};
    case 'wait':return {frames:0};
    case 'fade':return {...actor,alpha:1};
    default:return actor;
  }
}
export function fieldLock(step,field){
  if(field==='box'&&step.kind==='talk')return null;
  const ref=step.refs?.[stepFields(step)[field]];
  if(!ref||ref.at==null)return 'Controlled by the helper binding, rather than this command';
  return ['imm','int','float'].includes(ref.kind)?null:'Computed while the scene runs';
}
export function setStepField(part,step,field,value){
  const why=fieldLock(step,field);if(why)throw new Error(why);
  const n=Number(value);if(!Number.isInteger(n)||n< -32768||n>32767)throw new Error('Enter a whole number from -32768 to 32767');
  const v=view(part.data);
  // Both commands of a fade take the same character and opacity: change them together.
  const twin=step.kind==='fade'?fadeCommands(part,step)?.pair?.args[stepFields(step)[field]]:null;
  if(twin&&['imm','int','float'].includes(twin.kind)&&twin.at!=null){part.data[twin.at]=79;v.setInt16(twin.at+1,n,true);}
  if(field==='box'){
    if(!TALK[n])throw new Error('Choose a dialogue box position');
    v.setInt16(step.at+1,n+(step.native>=288?261:0),true);
  }else{
    const ref=step.refs[stepFields(step)[field]];
    // All three literal pushes are three bytes. Convert this argument to an
    // immediate, preserving branches and the shared table used elsewhere.
    part.data[ref.at]=79;v.setInt16(ref.at+1,n,true);
  }
  part.file=parseScriptFile(part.data);
}

// ---- timeline ----------------------------------------------------------
// Native numbers -> step kinds. Names follow Gibbed's notes; 95/96/102/103/
// 140-143 meanings were inferred from argument patterns (tile coordinates).
// 102 (actor, x, y, duration parameter) and 96 (Canopus flying) are how the
// Golyat pre-battle scene brings Lans's team to their battle start tiles.
const TALK = TALK_BOXES;
const NARRATION = new Set([33, 34, 35, 36, 37, 38]);
const BIND = new Set([124, 125, 126, 127, 129]); // a helper takes control of an actor
const WAIT_MOVE = 105; // (actor): wait until the actor stops walking

// "current actor" natives act on the helper's bound actor; map each to the
// numbered actor native it mirrors (named current_actor_unknown_<n>).
const CURRENT = new Map([[58, 47], [69, 65], [70, 66], [74, 73], [71,67], [211,210], [213,212], [119, WAIT_MOVE]]);
for (const [n, [name]] of NATIVES) {
  const m = /^current_actor_.*_(\d+)$/.exec(name);
  if (m && !CURRENT.has(n) && NATIVES.get(Number(m[1]))?.[0].startsWith('actor_')) CURRENT.set(n, Number(m[1]));
}

// Rough timing, used only to interleave the main script with its helpers.
const FRAMES_PER_TILE = 16;
const TALK_FRAMES = 120;
const MAX_STEPS = 6000;

function toStep(native, args, base) {
  const val = (a) => (typeof a?.value === 'number' ? a.value : null);
  const a = args;
  const n = native;
  if (n === 0) return { ...base, kind: 'wait', frames: val(a[0]) ?? 0 };
  if (n === 44) return { ...base, kind: 'closeDialogue' };
  if (TALK[n]) return { ...base, kind: 'talk', actor: val(a[0]), msg: val(a[1]), box: TALK[n] };
  // Reborn adds (actor, msg, flag) versions numbered 261 higher: 288-293 talk, 294-299 messages.
  if (TALK[n - 261]) return { ...base, kind: 'talk', actor: val(a[0]), msg: val(a[1]), box: TALK[n - 261] };
  if (NARRATION.has(n) || NARRATION.has(n - 261)) return { ...base, kind: 'narration', msg: val(a[1]) };
  // 268: the notice box in the middle of the screen ("You received a White Knight's Mark."); its message row has speaker 0
  if (n === 268) return { ...base, kind: 'narration', notice: true, msg: val(a[0]) };
  if (n === 47) return { ...base, kind: 'face', actor: val(a[0]), dir: val(a[1]) };
  if (n === 140) return { ...base, kind: 'place', actor: val(a[0]), x: val(a[1]), y: val(a[2]) };
  if (n === 141) return { ...base, kind: 'nudge', actor: val(a[0]), dx: val(a[1]) ?? 0, dy: val(a[2]) ?? 0 };
  if (n === 143) return { ...base, kind: 'place', actor: val(a[0]), x: val(a[1]), y: val(a[2]), dir: val(a[3]) };
  if (n === 142) return { ...base,kind:'worldOffset',actor:val(a[0]),dx:val(a[1])??0,dh:val(a[2])??0,dz:val(a[3])??0 };
  if (n === 103) return { ...base, kind: 'waypoint', actor: val(a[0]), x: val(a[1]), y: val(a[2]) };
  if (n === 95 || n === 96) return { ...base, kind: 'move', actor: val(a[0]), x: val(a[1]), y: val(a[2]), flying:n===96,speed:val(a[3]) };
  if (n === 102) return { ...base, kind: 'move', actor: val(a[0]), x: val(a[1]), y: val(a[2]), duration: val(a[3]),retainPose:true };
  if (n === 130) return { ...base, kind: 'remove', actor: val(a[0]) };
  if (n === 65 || n === 66) return { ...base, kind: 'anim', actor: val(a[0]), anim: val(a[1]) };
  if (n === 210) return {...base,kind:'body',actor:val(a[0]),action:val(a[1])};
  if (n === 220) return {...base,kind:'death',actor:val(a[0]),action:15};
  if (n === 212) return {...base,kind:'weapon',actor:val(a[0]),weapon:val(a[1])};
  if (n === 258||n===259) return {...base,kind:'cast',actor:val(a[0]),effect:val(a[1]),x:val(a[2]),y:val(a[3])};
  if (n === 73 || n===67) return { ...base, kind: 'animWait', actor: val(a[0]) };
  if (n === 136 || n===137) return {...base,kind:'visibility',actor:val(a[0]),visible:n===136};
  if (n === 163) return { ...base, kind: 'fade', actor: val(a[0]), alpha: val(a[1]) }; // with 159: fade an actor in or out
  return { ...base, kind: 'other' };
}

/**
 * Run a scene part: every script's init, then the functions its event table
 * starts, following requests into helper scripts. Helpers run alongside the
 * main script; a rough frame clock (waits, talk, walking time) interleaves
 * their steps. Branches aren't evaluated, so optional paths all appear.
 */
export function buildTimeline(part,{weaponForActor,bindBattleActor}={}) {
  const { file } = part;
  const steps = [];
  let seq = 0;
  const bound = new Map(); // script index -> actor slot it controls
  const moveEnd = new Map(); // actor -> frame its walk ends
  const animationEnd = new Map(); // actor -> native action's end frame
  const lastPos = new Map(); // actor -> [x, y], to time walks
  const pending = new Map(); // actor -> waypoint steps before its next move
  const fnEnd = new Map(); // "script:fn" -> frame that run finished
  const tableEnd = new Map(); // request table -> frame all finished

  const run = (si, fi, t, depth) => {
    const script = file.scripts[si];
    const fn = script?.functions[fi];
    if (!fn || depth > 6) return t;
    for (const op of functionOps(file, script, fn)) {
      if (steps.length > MAX_STEPS) break;
      if (op.type === 'req') fnEnd.set(`${op.script}:${op.fn}`, run(op.script, op.fn, t, depth + 1));
      else if (op.type === 'reqwait') t = Math.max(t, fnEnd.get(`${op.script}:${op.fn}`) ?? t);
      else if (op.type === 'reqall') {
        let end = t;
        for (const r of file.requests[op.table] ?? []) {
          const e = run(r.script, r.fn, t, depth + 1);
          fnEnd.set(`${r.script}:${r.fn}`, e);
          end = Math.max(end, e);
        }
        tableEnd.set(op.table, end);
      } else if (op.type === 'reqwaitall') t = Math.max(t, tableEnd.get(op.table) ?? t);
      else {
        let native = op.native;
        let args = op.args;
        if (BIND.has(native) && typeof args[0]?.value === 'number') {
          const key=args[0].value;
          const actor=native===124||native===126?(part.castActors?.[key]??null):native===125?key:bindBattleActor?.(native,key)??null;
          bound.set(si,actor);continue;
        }
        if(native===221){native=220;args=[{value:bound.get(si)??null,at:null,kind:'bound'},...args];}
        if (CURRENT.has(native)) {
          native = CURRENT.get(native);
          args = [{ value: bound.get(si) ?? null, at: null, kind: 'bound' }, ...args];
        }
        // refs line up with the step's arguments (a helper's bound actor comes first)
        const s = toStep(native, args, { native: op.native, name: op.name, args: op.args.map((x) => x.value), refs: args, at: op.at, t, seq: seq++, script: si, by: si ? script.name : null });
        steps.push(s);
        if (s.kind === 'anim') {
          s.animationResource = part.animations?.[s.anim] ?? null;
          s.frames = s.animationResource?.definition?.duration ?? 0;
          s.animationKey = `${part.entryId}:${s.script}:${s.at}:${s.seq}`;
          animationEnd.set(s.actor, t + s.frames);
        }
        if(s.kind==='body'||s.kind==='weapon'||s.kind==='cast'||s.kind==='death'){
          if(s.kind==='cast')s.action=part.castActions?.[s.effect]??null;
          const weapon=s.kind==='weapon'?(s.weapon>0?s.weapon:weaponForActor?.(s.actor)):null;
          s.frames=s.kind==='weapon'?(part.weaponDurations?.[weapon]||60):(part.bodyDurations?.[s.action]??0);
          if(s.kind==='cast'){s.bodyFrames=s.frames;s.frames=Math.max(s.frames,part.effectDurations?.get(s.effect)??0);}
          s.animationKey=`${part.entryId}:${s.script}:${s.at}:${s.seq}`;
          animationEnd.set(s.actor,t+s.frames);
          if(s.kind==='death'||s.kind==='cast')t+=s.frames;
        }
        if (s.kind === 'wait') t += Math.max(0, s.frames);
        else if (s.kind === 'animWait') t = Math.max(t, animationEnd.get(s.actor) ?? t);
        else if (s.kind === 'talk' || s.kind === 'narration') t += TALK_FRAMES;
        else if (s.kind === 'place') lastPos.set(s.actor, [s.x, s.y]);
        else if(s.kind==='worldOffset'&&lastPos.has(s.actor)){const p=lastPos.get(s.actor);lastPos.set(s.actor,[p[0]+s.dx,p[1]+s.dz]);}
        else if (s.kind === 'waypoint') {
          if (!pending.has(s.actor)) pending.set(s.actor, []);
          pending.get(s.actor).push(s);
        } else if (s.kind === 'move') {
          s.waypoints = pending.get(s.actor) ?? [];
          s.path = [...s.waypoints.map((w) => [w.x, w.y]), [s.x, s.y]];
          pending.delete(s.actor);
          let from = lastPos.get(s.actor) ?? s.path[0];
          let tiles = 0;
          for (const p of s.path) { tiles += Math.abs(p[0] - from[0]) + Math.abs(p[1] - from[1]); from = p; }
          moveEnd.set(s.actor, t + (s.duration>0?s.duration:tiles*FRAMES_PER_TILE));
          lastPos.set(s.actor, [s.x, s.y]);
        } else if (s.native === WAIT_MOVE || CURRENT.get(s.native) === WAIT_MOVE) {
          const actor = s.native === WAIT_MOVE ? args[0]?.value : bound.get(si);
          t = Math.max(t, moveEnd.get(actor) ?? t);
        }
      }
    }
    return t;
  };

  file.scripts.forEach((s, si) => {
    const init = s.functions.findIndex((f) => f.name === 'init');
    if (init >= 0) run(si, init, 0, 0);
  });
  file.scripts.forEach((s, si) => { if (s.events[0] >= 0) run(si, s.events[0], 0, 0); });
  steps.sort((a, b) => a.t - b.t || a.seq - b.seq);
  return steps;
}

/** Steps the player stops at when stepping. */
export const isStop = (s) => ['talk','narration','closeDialogue','move','place','face','remove','anim','body','weapon','cast','death'].includes(s.kind);

/**
 * Actor state after applying steps[0..index]. `initial` (actor -> {x, y, dir})
 * is where cast members stand before any command: their cast rows' start
 * positions.
 */
export function stateAt(steps, index, initial = null) {
  const actors = new Map();
  for (const [a, p] of initial ?? []) actors.set(a, { ...p, visible: p.visible ?? true });
  let line = null;
  for (let i = 0; i <= index && i < steps.length; i++) {
    const s = steps[i];
    const a = s.actor;
    if (typeof a !== 'number' && s.kind !== 'talk' && s.kind !== 'narration') continue; // actor held in a variable
    if (s.kind === 'place') actors.set(a, { ...(actors.get(a) ?? { dir: 1 }), x: s.x, y: s.y, heightOffset:0,groundAnchor:null, ...(s.dir !== undefined && s.dir !== null ? { dir: s.dir } : {}), visible: true });
    else if (s.kind === 'move' && actors.has(a)) {
      const previous = actors.get(a), path = s.path?.length ? s.path : [[s.x, s.y]];
      let from = [previous.x, previous.y], dir = previous.dir ?? 1;
      for (const to of path) { dir = movementFacing(from, to, dir); from = to; }
      actors.set(a, { ...previous, x: s.x, y: s.y, dir:s.retainPose?previous.dir:dir, heightOffset:0,groundAnchor:null,bodyAnimation:s.retainPose?previous.bodyAnimation:null, animation: previous.defaultAnimation ?? null });
    }
    else if (s.kind === 'anim' && actors.has(a)) actors.set(a, { ...actors.get(a),bodyAnimation:null, animation: { index: s.anim, key: s.animationKey, start: s.t ?? 0, resource: s.animationResource } });
    else if(['body','weapon','cast','death'].includes(s.kind)&&actors.has(a)){
      const p=actors.get(a),dir=s.kind==='cast'?movementFacing([p.x,p.y],[s.x,s.y],p.dir):p.dir;
      actors.set(a,{...p,dir,animation:null,bodyAnimation:{...s,start:s.t??0,key:s.animationKey}});
    }
    else if(s.kind==='worldOffset'&&actors.has(a)){const p=actors.get(a);actors.set(a,{...p,groundAnchor:p.groundAnchor??[p.x,p.y],x:p.x+s.dx,y:p.y+s.dz,heightOffset:(p.heightOffset??0)+s.dh});}
    else if(s.kind==='visibility'&&actors.has(a))actors.set(a,{...actors.get(a),visible:s.visible});
    else if (s.kind === 'nudge' && actors.has(a)) actors.set(a, { ...actors.get(a), x: actors.get(a).x + s.dx, y: actors.get(a).y + s.dy });
    else if (s.kind === 'face' && actors.has(a)) actors.set(a, { ...actors.get(a), dir: s.dir });
    else if (s.kind === 'remove' && actors.has(a)) actors.set(a, { ...actors.get(a), visible: false });
    else if (s.kind === 'fade' && actors.has(a) && typeof s.alpha === 'number') actors.set(a, { ...actors.get(a), visible: s.alpha > 0 });
    if (s.kind === 'talk' || s.kind === 'narration') line = i === index ? s : null;
    else if (s.kind !== 'wait' && s.kind !== 'anim' && s.kind !== 'other' && s.kind !== 'waypoint' && s.kind !== 'nudge' && s.kind !== 'fade') line = null;
  }
  return { actors, line };
}
