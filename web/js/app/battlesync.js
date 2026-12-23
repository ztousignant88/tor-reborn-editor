import {toggleVictoryLine} from '../game/victorylines.js';
// Battles and the cutscene that starts them, kept in step. The story starts a
// battle after one cutscene part (data/battle_links.json: battle -> start part).
// A character added to a battle (Battles mode, "Add a character") is also put
// in that part, standing on their battle tile; a character added to that part
// (Cutscenes mode) is also put in the battle, on the field. Moving one moves
// the other. That is what made Deneb appear at Golyat (cameo v7): a unit row
// on the field (+0x0D = 1), the battle's ally count raised (stage table), and
// the pre-battle scene placing her where she starts.
//
// Most battle-map scenes have no cast table: their actors are the battle's own
// units (named ones by character number, others by slot + 1), so a character
// added to the battle only needs placing in the start part, and is not carried
// into the later parts (those play during the battle, where the unit is
// wherever the battle has it).
//
// A new battle unit comes from the character's own row in another battle file
// (class, gear, sprites), at the level of the battle's enemies (their average),
// on the field. The placement role sets allegiance, control, and optional
// low-HP withdrawal or survival-dependent recruitment.

import {characterDonor,customKey} from '../game/customcharacters.js';
import { FIELD, encodeField, isEmptySlot, parseEntryPack, readField } from '../game/entryunit.js';
import { previewWeapons } from '../game/weaponactions.js';
import { ALLY_TEAM, STAGE_SIDES, changeStageCount, stageCounts } from '../game/battledata.js';
import { parsePakd } from '../lib/pakd.js';
import {
  actorSetup, addCastRow, addedActorEnd, hideInParts, isAddedSlot, loadCastIndex, loadCutscene, matchesSnapshot, removeAddedActor,
  removeSceneUnit, restoreScripts, setActorEnd, setActorStart, setCastStart, slotActor, sceneRecord, loadChapter, snapshotScripts,
} from '../game/cutscene.js';
import {SIDES} from '../game/battleroles.js';
import {afterScope} from '../game/afterevents.js';
import {placedJoin,survivorDonor} from '../game/survivorjoins.js';
import {addSpeakingJoin,hasJoinLine} from '../game/recruitlines.js';
import {unitCopy,setUnitCopy} from '../game/cutscene.js';
import {joinRow,noteCopy,recruitSettings} from '../game/unitcopies.js';
import {view} from '../lib/pakd.js';
import {existingRetreat, setRetreatHP} from '../game/battleretreats.js';
import {guestDeath,setDeathPlacement} from '../game/guestdeaths.js';
import {openingStep,opensBattle} from '../game/battleendings.js';
import { source } from '../game/source.js';
import { newUnit } from './battles.js';
import { sceneBattleUses, battleStartActors } from '../game/battlepreview.js';

const ON_FIELD = 1;
const ENEMY_TEAM = 2;
export function fieldCounts(units) {
  const counts = { allies: 0, others: 0, third: 0 };
  for (const { row } of units) {
    if (isEmptySlot(row) || readField(row, FIELD.appears) !== ON_FIELD || readField(row, FIELD.summoned)) continue;
    const side = STAGE_SIDES.find(side => side.team === readField(row, FIELD.team));
    if (side) counts[side.key]++;
  }
  return counts;
}

export {SIDES};

export class BattleSync {
  constructor(ctx) {
    // { catalog, history, battles(), cutscenes() (async, creates the editor), tables(), freeTile(doc, x, y), toast, setStatus, onChange }
    this.ctx = ctx;
    this.pairs = []; // { doc, unit, file, part, actor, sceneAdded }
    this.linked = new WeakSet(); // scenes whose saved links were read (linkScene)
    this.ownScenes = new Map(); // scene file -> does the project hold its own copy
    this.characterRows = null;
    this.pending = new Set();
  }

  track(promise) {
    this.pending.add(promise);
    const done = () => this.pending.delete(promise);
    promise.then(done, done);
    return promise;
  }

  async finishPending() {
    while (this.pending.size) await Promise.all([...this.pending]);
  }

  // ---- links ----------------------------------------------------------------
  /** The cutscene part a battle starts after: { file: 'C1_ST_020.dat', part: 5 } or null. */
  startOf(doc) {
    const s = this.ctx.catalog.battleLink(doc)?.start;
    return s?.part != null ? { file: `${s.scene}.dat`, part: s.part } : null;
  }

  /** All scene starts of a shared unit file, independent of its preview choice. */
  startsOf(doc) {
    const contexts = this.ctx.catalog.battleContexts(doc);
    return contexts.filter((c) => c.start?.part != null)
      .map((c) => ({ file: `${c.start.scene}.dat`, part: c.start.part }));
  }

  /** The battle a cutscene part starts, or null. */
  battleFor(fileName, partId) {
    return this.ctx.battles().find((d) => this.startsOf(d).some((s) => s.file === fileName && s.part === partId)) ?? null;
  }

  /** Newly created scene parts have no pre-generated start link yet. */
  battleForPart(scene,part) {
    const record=sceneRecord(scene,part);
    return record?.battleStage?this.scenePreview(scene,record).doc:this.battleFor(scene.fileName,part.entryId);
  }

  /** Stages (stage table rows) that load this battle file as their main one. */
  stagesOf(doc) { return this.ctx.catalog.stagesFor(doc).filter((s) => s.slot === 'normal').map((s) => s.stage); }

  /** A unit's side changes its stage counts when it is added (+1) or taken out (-1), if it is on the field. */
  countChange(doc, row, sign) {
    if (this.ctx.catalog.encounters.has(doc.key)) return () => {}; // built-in stages recount saved rosters
    if (row[FIELD.appears.offset] !== ON_FIELD || readField(row, FIELD.summoned)) return () => {};
    const team = row[FIELD.team.offset];
    const stages = this.stagesOf(doc);
    return (forward) => {
      const delta = (forward ? 1 : -1) * sign;
      this.track(Promise.all(stages.map((stage) => changeStageCount(stage, team, delta)))
        .catch((err) => this.ctx.toast(`Could not update battle unit counts: ${err.message}`, true)));
    };
  }

  /** Keep new on-field units within the stage's load counts before either file is saved. */
  async ensureAddedUnitsLoad(doc, limit) {
    if (this.ctx.catalog.encounters.has(doc.key)) return;
    const stages = this.stagesOf(doc);
    if (!stages.length) return;
    const before = fieldCounts(parseEntryPack(parsePakd(doc.savedPack)));
    const after = fieldCounts(doc.units);
    const changes = [];
    for (const stage of stages) {
      const counts = await stageCounts(stage);
      for (const { key: side, team } of STAGE_SIDES) {
        if (after[side] <= before[side] || after[side] <= counts[side]) continue;
        changes.push([stage, team, after[side] - counts[side]]);
        counts[side] = after[side];
      }
      const total = counts.deployment + counts.allies + counts.others + counts.third;
      if (total > limit) {
        throw new Error(`Stage ${stage} needs ${total} slots including deployment and guests. The limit is ${limit}.`);
      }
    }
    for (const change of changes) await changeStageCount(...change);
  }

  // ---- links found again after a save or in a reopened project ----------------
  /**
   * Characters this project added both to a battle and to the cutscene that starts it, read
   * back from the saved files: the scene has them as an added cast member, or its start part
   * begins with the place-and-show the editor writes for an added unit.
   */
  linkScene(scene) {
    if (this.linked.has(scene)) return;
    this.linked.add(scene);
    // links to an earlier copy of this scene carry on with this one; only their positions are read again
    for (const part of scene.parts) {
      const setups = scene.castEntry ? null : actorSetup;
      if (setups && scene.game.parts.has(part.entryId) && scene.game.parts.get(part.entryId).length === part.data.length) continue; // as in the game
      const docs = this.ctx.battles().filter((d) => this.startsOf(d).some((s) => s.file === scene.fileName && s.part === part.entryId));
      for (const doc of docs) for (const slot of doc.unitSlots()) {
        const unit = doc.units[slot], actor = this.sceneActor(scene, unit);
        if (actor === null || this.pairs.some((p) => p.unit === unit && p.file === scene.fileName && p.part === part.entryId)) continue;
        if (setups && !setups(part, actor)?.shown) continue;
        const end = addedActorEnd(scene, part, actor);
        if (!end?.shown) continue;
        this.pairs.push({ doc, unit, file: scene.fileName, part: part.entryId, actor, sceneAdded: true, noCast: !scene.castEntry, saved: true, end: JSON.stringify(end) });
      }
    }
  }

  /** The actor number an added battle unit has in this scene, or null when the scene has not been given them. */
  sceneActor(scene, unit) {
    const sheet = readField(unit.row, FIELD.template);
    if (!scene.castEntry) return sheet || null;
    const character = this.projectCharacter(sheet)?.template ?? readField(unit.row, FIELD.name);
    const slot = character ? scene.cast.findIndex((c, i) => isAddedSlot(scene, i) && c.character === character && c.portrait) : -1;
    return slot < 0 ? null : slotActor(scene, slot);
  }

  /** The link between a battle unit and the scene that starts the battle, or null. */
  async linkOf(doc, unit) {
    const known = () => this.pairs.find((x) => x.doc === doc && x.unit === unit && x.sceneAdded) ?? null;
    if (known()) return known();
    const start = this.startOf(doc);
    if (!start) return null;
    if (!this.ownScenes.has(start.file)) {
      const cs = this.ctx.openCutscenes?.();
      const own = cs?.edited.has(start.file) || !!(await source.readBase(`event/scene/${start.file}`));
      this.ownScenes.set(start.file, own);
    }
    if (!this.ownScenes.get(start.file)) return null; // the project never changed that scene
    this.linkScene((await this.sceneFor(start.file)).scene);
    return known();
  }

  /** Scene files were saved or reloaded: ask again which ones the project holds. */
  scenesSaved() { this.ownScenes.clear(); }

  // ---- characters -----------------------------------------------------------
  /** character -> { doc, unit }: the character's row in the lowest-numbered battle file that has one. */
  characters() {
    if (this.characterRows) return this.characterRows;
    const out = new Map();
    for (const doc of this.ctx.battles()) {
      for (const s of doc.unitSlots()) {
        const name = readField(doc.row(s), FIELD.name);
        if (name && !out.has(name)) out.set(name, { doc, unit: doc.units[s] });
      }
    }
    this.characterRows = out;
    return out;
  }

  /** Keep distinct battle forms even when their localized name is identical. */
  specialForms() {
    if(this.formRows)return this.formRows;
    const out=new Map(),seen=new Set();
    for(const [name,{unit}]of this.characters())seen.add([name,readField(unit.row,FIELD.template),readField(unit.row,FIELD.class),unit.sprite[0]].join(':'));
    for(const doc of this.ctx.battles())for(const slot of doc.unitSlots()){
      if(doc.number===null)continue;
      const unit=doc.units[slot],row=unit.row,name=readField(row,FIELD.name),template=readField(row,FIELD.template),cls=readField(row,FIELD.class);
      if(!name&&readField(row,FIELD.randomName))continue;
      const signature=[name,template,cls,unit.sprite[0]].join(':');if(seen.has(signature))continue;seen.add(signature);
      const tables=this.ctx.tables(),gender=tables.isFemale(template)?'female':'male';
      const label=name?`${tables.unitName(name)||'Special character'} — ${template===139?'large final boss':tables.className(cls,tables.isFemale(template))||'class '+cls} (template ${template}, class ${cls})`:`Unknown special — ${gender} (template ${template}, class ${cls})`;
      out.set(`form:${doc.fileName}:${slot}`,{doc,unit,label});
    }
    for(const character of this.ctx.tables()?.customCharacters??[])out.set(customKey(character),characterDonor(character,this.ctx.battles()));
    this.formRows=out;return out;
  }

  projectCharacter(key){return this.ctx.tables()?.customCharacters.find(c=>key===customKey(c)||Number(key)===c.template)??null;}

  /** " Their class, gear and skills are as in …" for a created character's new unit, else ''. */
  setupNote() { return this.setupFrom ? ` Class, gear and skills are as in ${this.setupFrom.fileName}.` : ''; }

  name(character) {
    const form=this.specialForms().get(character);if(form)return form.label;
    const name=this.ctx.tables()?.unitName(character)||`Character ${character}`,src=this.characters().get(character),template=src&&readField(src.unit.row,FIELD.template);
    return [432,433].includes(template)?`${name} — Unknown special ${template===432?'male':'female'} (template ${template})`:name;
  }


  posOf(unit) { return { x: readField(unit.row, FIELD.x), y: readField(unit.row, FIELD.z), dir: readField(unit.row, FIELD.facing) }; }

  /** A row for `character` in battle `doc` on `side` (see SIDES and the top of this file). */
  makeUnit(doc, character, pos, side = 'guest') {
    const want = SIDES[side] ?? SIDES.guest;
    const created = this.projectCharacter(character);
    const src = created ? characterDonor(created, this.ctx.battles(), doc) : this.characters().get(character)??this.specialForms().get(character);
    this.setupFrom = src?.setup ?? null; // the battle a created character's class and gear were copied from
    if (!src) throw new Error(`${this.name(character)} has no unit in any battle file to copy`);
    const row = src.unit.row.slice();
    const set = (fd, v) => row.set(encodeField(fd, v), fd.offset);
    for (const fd of [FIELD.leader, FIELD.target, FIELD.subtarget]) set(fd, false);
    set(FIELD.event, 0);
    set(FIELD.team, want.team);
    set(FIELD.guest, want.guest);
    set(FIELD.appears, ON_FIELD);
    set(FIELD.appearValue, 0);
    const units = doc.unitSlots().map((s) => doc.units[s]);
    // the AI of a unit already on that side (guests' for a guest, enemies' for an enemy, the leader's for yours)
    const like = units.find((u) => readField(u.row, FIELD.team) === want.team && !!readField(u.row, FIELD.guest) === want.guest);
    const ai = readField(src.unit.row,FIELD.ai) || readField(like?.row ?? row,FIELD.ai)
      || units.map(u=>readField(u.row,FIELD.ai)).find(Boolean) || 1;
    set(FIELD.ai, want.ai ? ai : 0);
    // The selected sheet, including its control profile, or the army's own unit of that sheet.
    set(FIELD.useArmyUnit, !!want.army);
    const levels = units.filter((u) => readField(u.row, FIELD.team) !== ALLY_TEAM).map((u) => readField(u.row, FIELD.levelBase)).filter((l) => l > 0);
    if (levels.length) set(FIELD.levelBase, Math.max(1, Math.round(levels.reduce((a, b) => a + b, 0) / levels.length)));
    const ally = units.find((u) => readField(u.row, FIELD.team) === want.team) ?? units[0];
    const at = pos ?? (() => {
      const [x, y] = this.ctx.freeTile(doc, readField(ally?.row ?? row, FIELD.x), readField(ally?.row ?? row, FIELD.z));
      return { x, y, dir: readField(ally?.row ?? row, FIELD.facing) };
    })();
    set(FIELD.x, at.x);
    set(FIELD.z, at.y);
    set(FIELD.facing, at.dir);
    return newUnit(row, src.unit.sprite);
  }

  // ---- battle -> cutscene ---------------------------------------------------
  /**
   * Add `character` to battle `doc` (Battles mode). The unit goes on the field,
   * the battle's ally count goes up, and the cutscene part that starts the battle
   * gets them standing on that tile. Returns the new slot.
   */
  async addToBattle(doc, character, { pos = null, pair = null, side = 'guest' } = {}) {
    const unit = this.makeUnit(doc, character, pos, side);
    // A project character copied from its base character's unit would carry that character's name.
    const own = this.projectCharacter(character);
    if (own && this.ctx.tables()?.unitName(readField(unit.row, FIELD.name)) !== own.name) {
      const id = await this.ctx.characterUnitName?.(own.name).catch(() => 0);
      if (id) unit.row.set(encodeField(FIELD.name, id), FIELD.name.offset);
    }
    const counts = this.countChange(doc, unit.row, 1);
    const start = this.startOf(doc);
    const p = pair ?? (start ? { doc, unit, file: start.file, part: start.part, actor: null, sceneAdded: false } : null);
    const role = SIDES[side] ?? SIDES.guest;
    const nameId=readField(unit.row,FIELD.name);
    if (role.retreat || role.recruit || (role.deathLine && p && nameId && nameId!==255)) {
      if (!p) throw new Error('Choose a battle with a linked story scene for this role.');
      p.unit = unit;
      this.roleEdits ??= new Set();
      if (this.roleEdits.has(doc)) throw new Error('A battle role is being added. Try again when it finishes.');
      this.roleEdits.add(doc);
      try { await this.track(this.addRoleEvent(p,role)); }
      finally { this.roleEdits.delete(doc); }
    }
    if (p) { p.unit = unit; this.pairs.push(p); }
    let first = true;
    const index = doc.units.length;
    this.ctx.history.insert(doc, index, unit, `Add ${this.name(character)}`, (forward) => {
      counts(forward);
      if (!first && p?.autoRetreat) this.updateRetreatPlacement(p, forward);
      if (!first && p?.autoJoin) this.updateJoinPlacement(p,forward);
      if (!first && p?.autoDeath) this.updateDeathPlacement(p,forward);
      if (first || !p?.sceneAdded) return;
      // undo / redo also takes them out of, or puts them back in, the cutscene
      this.track((forward ? this.putBackInScene(p) : this.takeOutOfScene(p)).catch((err) => this.ctx.toast(err.message, true)));
    });
    first = false;
    this.lastAdded = { doc, unit };
    if (p?.autoJoin) p.autoJoin.base = unit.row.slice();
    if (p && !pair) await this.track(this.placeInScene(p).catch((err) => {
      this.ctx.toast(`Added to battle. Could not place the character in ${p.file}: ${err.message}`, true);
    }));
    return index;
  }

  async addRoleEvent(p, role) {
    const {cs,scene} = await this.sceneFor(p.file);
    const chapter = scene.chapterFile ??= await loadChapter(scene.chapter);
    const context = this.ctx.catalog.battleContexts(p.doc).find(c => c.start?.part === p.part && c.scene + '.dat' === p.file);
    const record = context && chapter.allRecords().find(r => r.stage === context.storyStage && r.battleStage === context.stage);
    if (!record) throw new Error('This placement needs a linked battle story record.');
    const row = p.unit.row, name = readField(row,FIELD.name), template = readField(row,FIELD.template);
    if (!name || name === 255 || !template) throw new Error('Choose a named character so the battle event can identify them.');
    if (p.doc.unitSlots().some(s=>readField(p.doc.row(s),FIELD.name)===name || readField(p.doc.row(s),FIELD.template)===template))
      throw new Error('Another unit in this battle already uses this name or character sheet. The event needs a unique participant.');
    if (role.retreat) {
      const active = existingRetreat(scene,record,name,template);
      if (active) {
        if (!active.hp) setRetreatHP(active,10);
        p.autoRetreat = {name,template,record,hp:active.hp};
        cs.chapterFiles.add(chapter);
      } else {
        await cs.ensureText();
        const sheets = this.ctx.tables()?.tables?.unitTemplate;
        const guestParty = role.guest && sheets && template < sheets.count ? sheets.row(template)[0x2f] : 0;
        const retreat = await cs.addUnitRetreat(scene,record,{name,template,guestParty});
        p.autoRetreat = {name,template,record,hp:retreat.hp};
      }
      return;
    }
    const opening=role.deathLine && openingStep(chapter,record,p.part);
    if(role.deathLine&&!opening)throw new Error('Choose the opening of the linked story battle for guest dialogue.');
    const scope = role.recruit && afterScope(chapter,record,'battle');
    if (role.recruit&&!scope.ends.length) throw new Error(scope.reason);
    const file = p.doc.number;
    if (role.recruit&&!Number.isInteger(file)) throw new Error('This battle has no numbered roster for the recruitment sheet.');
    const donor=role.recruit?survivorDonor(unitCopy(scene,file)??p.doc.dat.pakd.entries[0].data,row,this.ctx.tables()?.levelLimit??50):null;
    if(role.deathLine||role.recruit)await cs.ensureText();
    if(role.deathLine){
      await cs.addGuestDeath(scene,opening,{name,template});
      row[FIELD.guest.offset]=1;
      p.autoDeath={name,template,opening:opening.scene,stage:opening.stage};
    }
    if(!role.recruit)return;
    const linked=new Set(this.ctx.battles().flatMap(d=>this.startsOf(d)).filter(s=>s.file===p.file).map(s=>s.part));
    let dialogue;
    try { dialogue=await addSpeakingJoin(scene,scope,name,template,{file,...donor},cs.localize,role.team===2,linked); }
    catch(error){
      if(p.autoDeath)setDeathPlacement(guestDeath(scene,opening,name,template),false);
      throw error;
    }
    setUnitCopy(scene,file,donor.table); noteCopy(file,scene.fileName);
    if(dialogue.warning)this.ctx.toast(dialogue.warning);
    if(dialogue.newText)cs.newKeys.add(dialogue.key);
    p.autoJoin = {ids:dialogue.ids,file,type:donor.type,character:donor.character};
    cs.edited.set(scene.fileName,scene); cs.chapterFiles.add(chapter);
    if(cs.scene===scene){cs.renderLines();cs.renderList();}
    this.ctx.onChange();
  }

  /**
   * Before Save: a guest added since the last one was copied for its recruitment
   * when it was placed. Bring what was edited in Battles after that into the copy.
   * (Later edits are carried over by unitcopies.js syncCopies.)
   */
  async syncNewJoins() {
    for (const p of this.pairs) {
      const join = p.autoJoin;
      if (!join?.base || p.unit.orig || !p.doc.units.includes(p.unit)) continue;
      const {cs,scene} = await this.sceneFor(p.file), data = unitCopy(scene,join.file)?.slice();
      const row = joinRow(data,join);
      if (!row) continue;
      const next = recruitSettings(row,p.unit.row,join.base);
      join.base = p.unit.row.slice();
      if (next.every((b,i) => b === row[i])) continue;
      row.set(next);
      setUnitCopy(scene,join.file,data); noteCopy(join.file,scene.fileName);
      cs.edited.set(scene.fileName,scene);
    }
  }

  updateJoinPlacement(p,present) {
    const join = p.autoJoin;
    // Resolve fresh chapter rows after Save; positional indices change when
    // another event is removed. Keep the ending available on either branch.
    this.track((async()=>{
      const {cs,scene} = await this.sceneFor(p.file);
      // A scene read fresh (the project was reopened) has no chapter yet; toggleVictoryLine needs it.
      const chapter = scene.chapterFile = await loadChapter(scene.chapter);
      toggleVictoryLine(scene,join.ids,present);
      for (const id of join.ids) {
        const record = chapter.allRecords().find(r=>r.scene===id);
        if (!record) continue;
        const row = chapter.records[record.i], v = view(row);
        if (!present && record.menuType===join.type && record.menuP1===join.file && record.menuP2===join.character) {
          row.fill(0,0x1f,0x24);
          if(hasJoinLine(scene,id))row[0x1e]&=~128;
          (join.disabled ??= new Set()).add(id);
        } else if (present && !record.menuType && join.disabled?.delete(id)) {
          row[0x1f]=join.type; v.setUint16(0x20,join.file,true); v.setUint16(0x22,join.character,true);
          if(hasJoinLine(scene,id))row[0x1e]|=128;
        } else continue;
        chapter.edited=true; cs.chapterFiles.add(chapter);
      }
      this.ctx.onChange();
    })().catch(e=>this.ctx.toast(e.message,true)));
  }

  updateDeathPlacement(p,present) {
    this.track((async()=>{
      const {cs,scene}=await this.sceneFor(p.file);
      const chapter=scene.chapterFile=await loadChapter(scene.chapter);
      const saved=p.autoDeath,open=chapter.allRecords().find(r=>r.stage===saved.stage&&r.scene===saved.opening);
      const event=open&&guestDeath(scene,open,saved.name,saved.template);
      if(event){setDeathPlacement(event,present);cs.chapterFiles.add(chapter);this.ctx.onChange();}
    })().catch(e=>this.ctx.toast(e.message,true)));
  }

  updateRetreatPlacement(p, present) {
    this.track((async () => {
      const {cs,scene} = await this.sceneFor(p.file);
      scene.chapterFile ??= await loadChapter(scene.chapter);
      const settings = p.autoRetreat, r = existingRetreat(scene,settings.record,settings.name,settings.template);
      if (!r) return;
      if (!present) settings.hp = r.hp;
      setRetreatHP(r,present ? settings.hp : 0);
      cs.chapterFiles.add(r.chapter); this.ctx.onChange();
    })().catch(e=>this.ctx.toast(e.message,true)));
  }

  /** The scene object for a file: the cutscene editor's (edited or open) copy, else loaded into it. */
  async sceneFor(file) {
    const cs = await this.ctx.cutscenes();
    const scene = cs.edited.get(file) ?? (cs.scene?.fileName === file ? cs.scene : await loadCutscene(file));
    scene.chapterFile ??= await loadChapter(scene.chapter); // the order of its parts in the story
    this.linkScene(scene); // before any edit: who stands where they do in the battle
    return { cs, scene };
  }

  /** A battle unit's actor number in a battle-map scene: named by character, others by slot + 1. */
  unitActor(doc, unit) { return readField(unit.row, FIELD.template); }

  /** Put a pair's character in its start part, on their battle tile. */
  async placeInScene(p) {
    const { cs, scene } = await this.sceneFor(p.file);
    // Some battles have no opening scene; the part linked to them is their closing scene.
    const use = this.ctx.catalog.battleContexts(p.doc).find((c) => c.start?.part === p.part && `${c.scene}.dat` === p.file);
    if (use && !opensBattle(scene.chapterFile, { stage: use.storyStage, battleStage: use.stage }, p.part)) {
      this.ctx.setStatus(`${this.name(readField(p.unit.row, FIELD.name))} was added to the battle only: it has no opening scene.`);
      return false;
    }
    const character = this.projectCharacter(readField(p.unit.row,FIELD.template))?.template??readField(p.unit.row, FIELD.name);
    if (!scene.castEntry) { // a battle-map scene: the unit is already one of its actors
      const part = scene.parts.find((x) => x.entryId === p.part);
      if (!part) throw new Error(`${p.file} has no part ${p.part}`);
      p.actor = this.unitActor(p.doc, p.unit);
      p.noCast = true;
      setActorStart(scene, part, p.actor, this.posOf(p.unit), { carry: false });
      p.sceneAdded = true;
      cs.edited.set(scene.fileName, scene);
      cs.refreshScene(scene);
      this.ctx.onChange();
      return true;
    }
    if (scene.cast.some((c, i) => !isAddedSlot(scene, i) && c.character === character && c.portrait)) {
      this.ctx.setStatus(`${this.name(character)} is already in ${p.file}'s own cast: left as the scene has them`);
      return false;
    }
    const part = scene.parts.find((x) => x.entryId === p.part);
    if (!part) throw new Error(`${p.file} has no part ${p.part}`);
    let slot = scene.cast.findIndex((c, i) => isAddedSlot(scene, i) && c.character === character);
    if (slot < 0) {
      const look = (await loadCastIndex()).find((l) => l.character === character);
      if (!look) { this.ctx.toast(`${this.name(character)} has no cutscene look to copy: added to the battle only.`, true); return false; }
      p.actor = await addCastRow(scene, look);
      hideInParts(scene, p.actor);
      slot = scene.cast.length - 1;
    } else {
      p.actor = slotActor(scene, slot);
    }
    const pos = this.posOf(p.unit);
    setActorStart(scene, part, p.actor, pos);
    setCastStart(scene, slot, pos);
    p.sceneAdded = true;
    cs.edited.set(scene.fileName, scene);
    cs.refreshScene(scene);
    this.ctx.onChange();
    return true;
  }

  async takeOutOfScene(p) {
    const { cs, scene } = await this.sceneFor(p.file);
    const before = snapshotScripts(scene);
    if (p.noCast) {
      if (p.actor == null) return;
      removeSceneUnit(scene, p.actor, scene.parts.find((x) => x.entryId === p.part));
    } else if (p.actor == null || !removeAddedActor(scene, p.actor)) return;
    p.takenOut = { scene, before, after: snapshotScripts(scene) };
    cs.edited.set(scene.fileName, scene);
    cs.refreshScene(scene);
    this.ctx.onChange();
  }

  /** Undo of takeOutOfScene: their steps and lines as they were, or only their start tile when the scene changed since. */
  async putBackInScene(p) {
    const { cs, scene } = await this.sceneFor(p.file), out = p.takenOut ?? null;
    p.takenOut = null;
    if (out?.scene !== scene || !matchesSnapshot(scene, out.after) || !restoreScripts(scene, out.before)) {
      await this.placeInScene(p);
      return;
    }
    cs.edited.set(scene.fileName, scene);
    cs.refreshScene(scene);
    this.ctx.onChange();
  }

  /** A battle unit was moved or turned (Battles mode): its cutscene start follows. */
  async unitMoved(doc, unit) {
    await this.track((async () => {
      const p = await this.linkOf(doc, unit);
      if (p) await this.moveSceneUnit(p);
    })());
  }

  async moveSceneUnit(p) {
    const { cs, scene } = await this.sceneFor(p.file);
    const part = scene.parts.find((x) => x.entryId === p.part);
    if (!part) return;
    const pos = this.posOf(p.unit), end = addedActorEnd(scene, part, p.actor);
    if (end?.shown && end.x === pos.x && end.y === pos.y && end.dir === pos.dir) return; // the scene moved them
    if (p.noCast) {
      setActorEnd(scene, part, p.actor, pos, { carry: false });
    } else {
      const slot = scene.cast.findIndex((c, i) => isAddedSlot(scene, i) && slotActor(scene, i) === p.actor);
      if (slot < 0) return;
      setActorEnd(scene, part, p.actor, pos);
      setCastStart(scene, slot, pos);
    }
    p.end = JSON.stringify(addedActorEnd(scene, part, p.actor));
    cs.edited.set(scene.fileName, scene);
    cs.refreshScene(scene);
  }

  /**
   * A battle unit was taken out: so are its cutscene character with their steps and lines,
   * and its battle events (undo puts them back).
   */
  removed(doc, unit) {
    const start = this.startOf(doc), name = readField(unit.row,FIELD.name);
    const counts = this.countChange(doc, unit.row, -1);
    const pair = this.pairs.find((x) => x.doc === doc && x.unit === unit && (x.sceneAdded || x.autoRetreat || x.autoJoin || x.autoDeath));
    // A pair made in this session knows its events. Otherwise read them back from the story record.
    const events = async () => {
      if (pair && !pair.saved) return pair;
      if (!start || !name || name === 255) return null;
      const {scene} = await this.sceneFor(start.file);
      const chapter = scene.chapterFile;
      const context = this.ctx.catalog.battleLink(doc);
      const record = chapter.allRecords().find(r=>r.stage===context?.storyStage && r.battleStage===context.stage);
      if (!record) return null;
      const template = readField(unit.row,FIELD.template);
      const autoJoin = placedJoin(chapter,record,template,doc.number) ??
        (name!==template && placedJoin(chapter,record,name,doc.number));
      const retreat = existingRetreat(scene,record,name,template);
      const open=openingStep(chapter,record,start.part);
      const death=open&&guestDeath(scene,open,name,template);
      const autoDeath=death?.enabled?{name,template,opening:open.scene,stage:open.stage}:null;
      return {doc,unit,...start,autoJoin,autoDeath,autoRetreat:retreat?.hp ? {name,template,record,hp:retreat.hp} : null};
    };
    let known, last = Promise.resolve();
    return (forward) => {
      counts(forward);
      // one after another: an undo waits for the removal it takes back
      last = last.then(async () => {
        known ??= Promise.all([pair?.sceneAdded ? pair : this.linkOf(doc, unit), events()]);
        const [link, own] = await known;
        if (own?.autoRetreat) this.updateRetreatPlacement(own,!forward);
        if (own?.autoJoin) this.updateJoinPlacement(own,!forward);
        if (own?.autoDeath) this.updateDeathPlacement(own,!forward);
        if (link?.sceneAdded) await (forward ? this.takeOutOfScene(link) : this.putBackInScene(link));
      }).catch((err) => this.ctx.toast(err.message, true));
      this.track(last);
    };
  }

  /** Take a unit out of a battle for the Cutscenes page's undo, with its scene character and events. */
  async takeOutOfBattle(doc, unit) {
    const slot = doc.units.indexOf(unit);
    if (slot < 0) return;
    this.ctx.history.remove(doc, slot, 'Undo adding a unit', this.removed(doc, unit));
    await this.finishPending();
  }

  // ---- cutscene -> battle ---------------------------------------------------
  /**
   * A character was added to a cutscene (Cutscenes mode). On the part that
   * starts a battle they also go into the battle, and stand on their tile in the
   * part from its start. Returns a status line, or null when no battle starts here.
   */
  async sceneCharacterAdded(scene, part, actor, character, side = 'guest') {
    const doc = this.battleForPart(scene,part);
    if (!doc) return null;
    const custom=this.projectCharacter(character);if(custom)character=customKey(custom);
    const matches=row=>readField(row,custom?FIELD.template:FIELD.name)===(custom?custom.template:character);
    if (!scene.castEntry) { // a battle-map scene: adding to the battle adds them to the scene
      if (doc.unitSlots().some((s) => matches(doc.row(s)))) throw new Error(`${this.name(character)} is already in ${doc.fileName}`);
      // This addition belongs to the scene being edited, even when Battles mode
      // currently previews another use of the same unit file.
      const pair = { doc, unit: null, file: scene.fileName, part: part.entryId, actor: null, sceneAdded: false };
      const slot = await this.addToBattle(doc, character, { pair, side });
      await this.placeInScene(pair);
      const unit = doc.units[slot];
      return `${this.name(character)} added to ${doc.fileName} (slot ${slot}, level ${readField(unit.row, FIELD.levelBase)}, ${SIDES[side].label.toLowerCase()}, ${SIDES[side].team === 2 ? 'enemy' : 'ally'} count +1) and standing on their tile in this part. Move them in either mode and the other follows.${this.setupNote()}`;
    }
    let unit = doc.unitSlots().map((s) => doc.units[s]).find((u) => matches(u.row) && readField(u.row, FIELD.appears) === ON_FIELD);
    const pair = { doc, unit: null, file: scene.fileName, part: part.entryId, actor, sceneAdded: true };
    let note;
    if (unit) {
      if (SIDES[side].retreat || SIDES[side].recruit) throw new Error('This character is already in the battle. The role picker configures newly added units.');
      pair.unit = unit;
      this.pairs.push(pair);
      note = `already in ${doc.fileName}: placed on their tile`;
    } else {
      await this.addToBattle(doc, character, { pair, side });
      unit = pair.unit;
      note = `also added to ${doc.fileName} (level ${readField(unit.row, FIELD.levelBase)}, ${SIDES[side].label.toLowerCase()}) and to its ${SIDES[side].team === 2 ? 'enemy' : 'ally'} count.${this.setupNote()}`;
    }
    const slot = scene.cast.findIndex((c, i) => isAddedSlot(scene, i) && slotActor(scene, i) === actor);
    const pos = this.posOf(unit);
    setActorStart(scene, part, actor, pos);
    if (slot >= 0) setCastStart(scene, slot, pos);
    return `${this.name(character)}: ${note.replace(/\.$/, '')}. Move them in either mode and the other follows.`;
  }

  /** Formation appearance and identity; unit/template and name IDs are separate. */
  unitLook(doc, slot) {
    const tables = this.ctx.tables(), row = doc.row(slot);
    const tpl = tables?.template(readField(row, FIELD.template));
    return { character: readField(row, FIELD.template), nameId: readField(row, FIELD.name), name: tables?.unitName(readField(row, FIELD.name)) ?? '', actor: doc.units[slot].sprite[0],
      palette: tables?.unitPalette(row) ?? 0, team: readField(row, FIELD.team),
        ...previewWeapons(row,tables),
      guest: !!readField(row, FIELD.guest), leader: readField(row, FIELD.leader),
      cls: tables?.className(readField(row, FIELD.class), tpl?.female) ?? '' };
  }

  /** Exact chapter part -> battle stage/map use. A shared scene file is insufficient. */
  scenePreview(scene, record) {
    const uses = sceneBattleUses(scene, record, this.ctx.battles(), this.ctx.catalog);
    const primary = uses.filter(u => u.context.slot === 'normal');
    const docs = [...new Set(primary.map(u => u.doc))];
    const doc = docs.length === 1 ? docs[0] : null;
    const look=(d,slot)=>this.unitLook(d,slot);
    return { uses, doc, actors: doc ? battleStartActors(doc, look) : new Map(),
      candidates: doc ? battleStartActors(doc, look, true) : new Map() };
  }

  actorLook(fileName, actor, preview = null) {
    const seeded = preview?.actors?.get(actor) ?? preview?.candidates?.get(actor);
    if (seeded) return seeded.look;
    const id = fileName.replace(/\.dat$/i, '');
    // When a part is known, never borrow a different part's enemies.
    const docs = preview ? (preview.doc ? [preview.doc] : [])
      : this.ctx.battles().filter(d => this.ctx.catalog.battleLink(d)?.scenes?.includes(id));
    for (const doc of docs) {
      const slot = doc.unitSlots().find(s => readField(doc.row(s), FIELD.template) === actor);
      if (slot !== undefined) return this.unitLook(doc,slot);
    }
    // Artwork fallback for a named party member. This does not invent a location.
    for (const doc of this.ctx.battles()) {
      const slot = doc.unitSlots().find(s => readField(doc.row(s), FIELD.template) === actor && readField(doc.row(s), FIELD.name) > 0);
      if (slot !== undefined) return { ...this.unitLook(doc, slot), team: ALLY_TEAM, representative: true };
    }
    return null;
  }

  /** The battle a scene part starts, with the characters that can be added to it (Cutscenes mode). */
  battleChoices(scene, part) {
    const doc = this.battleForPart(scene,part);
    if (!doc) return null;
    const characters = [...this.characters().keys(),...(this.ctx.tables()?.customCharacters??[]).map(customKey)].map((c) => ({ c, name: this.name(c) }))
      .sort((a, b) => a.name.localeCompare(b.name));
    return { doc, characters };
  }

  /** A cutscene was edited: characters paired with a battle unit take their place at the end of the start part. */
  sceneChanged(scene) {
    this.linkScene(scene);
    for (const p of this.pairs) {
      if (p.file !== scene.fileName || !p.sceneAdded) continue;
      const part = scene.parts.find((x) => x.entryId === p.part);
      const end = part && addedActorEnd(scene, part, p.actor);
      if (!end?.shown || p.end === JSON.stringify(end)) continue; // they stand where they did: keep the battle tile
      p.end = JSON.stringify(end);
      const now = this.posOf(p.unit);
      if (now.x === end.x && now.y === end.y && now.dir === end.dir) continue;
      const slot = p.doc.units.indexOf(p.unit);
      if (slot < 0) continue;
      this.ctx.history.apply(p.doc, slot, FIELD.x.offset, new Uint8Array([end.x, end.y, end.dir]), 'Move (from the cutscene)');
    }
  }
}
