// "Check scenes": likely mistakes in the cutscenes this project changed, listed before they
// reach the game. The game carries on without a word when a step can't work: a walk without a
// route is skipped, and a step for someone who isn't there does nothing.
//
// Everything is compared with the game's own version of the scene and of its battle, so only
// what the project brought in is listed. Each entry opens its scene, part and step; some can be
// put right from here.
import { CHAPTERS, actorSetup, addedActorEnd, buildTimeline, castStarts, clearActorStart, duringBattle, followPartBefore, followsPartBefore,
  gameScene, isAddedSlot, loadChapter, loadCutscene, loadMessageTable, outdatedArt, partBefore, sceneRecord, setActorEnd, slotActor, updateArt } from '../game/cutscene.js';
import { loadMapKinds } from '../game/bgmap.js';
import { decodeDat } from '../game/datfile.js';
import { FIELD, readField } from '../game/entryunit.js';
import { clashingLines } from '../game/eventrepair.js';
import { LocalizeFile } from '../game/localize.js';
import { loadMapTable } from '../game/maptable.js';
import { WALK_LIMIT, loadWalkTerrain, walkLength } from '../game/scenewalks.js';
import { source } from '../game/source.js';
import { silentVictories } from '../game/victorylines.js';
import { BattleDoc } from './battles.js';

const CAST_LIMIT = 78; // the scene's actor table (exe 0x3252C0 searches 0x4E rows)
const DENAM = 1;
const ACTS = new Set(['talk', 'place', 'move', 'face', 'fade', 'anim', 'body', 'weapon', 'cast', 'death']);
const esc = (s) => String(s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
const sheetOf = (doc, slot) => readField(doc.row(slot), FIELD.template);
const whole = (...values) => values.every(Number.isInteger);

/** Where a battle-map scene's units stand when it starts: sheet -> [x, y]. */
function battleTiles(doc) {
  const out = new Map();
  for (const slot of doc?.unitSlots() ?? []) {
    const row = doc.row(slot), sheet = readField(row, FIELD.template);
    if (sheet && !out.has(sheet) && readField(row, FIELD.appears) === 1 && !readField(row, FIELD.summoned)) out.set(sheet, [readField(row, FIELD.x), readField(row, FIELD.z)]);
  }
  return out;
}

/** On-field units by sheet number: the ones a scene command can mean. */
function sheetCounts(doc) {
  const out = new Map();
  for (const slot of doc?.unitSlots() ?? []) {
    if (readField(doc.row(slot), FIELD.appears) !== 1 || readField(doc.row(slot), FIELD.summoned)) continue;
    out.set(sheetOf(doc, slot), (out.get(sheetOf(doc, slot)) ?? 0) + 1);
  }
  return out;
}

/** Problems with single steps, for the project's scene and for the game's own: key -> finding. */
function stepFindings(scene, env) {
  const out = new Map(), add = (key, finding) => { if (!out.has(key)) out.set(key, finding); };
  const cast = scene.castEntry ? new Set(scene.cast.map((_, slot) => slotActor(scene, slot))) : null;
  for (const part of scene.parts) {
    const { doc, grid, kinds, rules, running, off } = env.parts.get(part.entryId) ?? {};
    if (off) continue; // a switched-off event never plays
    // An added character's start that only repeats where the part before leaves them is listed there.
    const carried = new Set();
    if (cast && scene.chapterFile && !running) scene.cast.forEach((_, slot) => {
      const actor = slotActor(scene, slot);
      if (isAddedSlot(scene, slot) && followsPartBefore(scene, part, actor)) for (const op of actorSetup(part, actor).ops) carried.add(op.at);
    });
    const sheets = new Set(doc?.unitSlots().map((slot) => sheetOf(doc, slot)) ?? []), counts = sheetCounts(doc);
    const at = new Map([...castStarts(scene)].map(([actor, p]) => [actor, [p.x, p.y]]));
    // Once the battle runs, only a step of this part says where someone stands.
    if (running) at.clear();
    else if (!cast) for (const [sheet, tile] of battleTiles(doc)) at.set(sheet, tile);
    for (const step of buildTimeline(part)) {
      const { actor } = step, here = { part: part.entryId, step: { script: step.script, at: step.at } };
      if (step.kind === 'talk' || step.kind === 'narration') {
        for (const key of env.missingText(step.msg)) add(`text:${key}`, { ...here, level: 'problem', text: 'This line has no text in the current text language, so the game has nothing to show.' });
      }
      if (typeof actor !== 'number' || !ACTS.has(step.kind)) continue;
      const name = env.name(actor);
      // Over a running battle a step can also mean a battle unit: with no battle known, it can't be told.
      if (actor !== DENAM && (cast ? !cast.has(actor) && !sheets.has(actor) && (doc || !running) : doc && !sheets.has(actor))) {
        add(`missing:${part.entryId}:${actor}`, { ...here, level: 'problem', text: cast ? `${name} has steps here but is not in this scene's cast. The game skips the steps; lines still play.`
          : `${name} has steps here but is not a unit of this battle (${doc.fileName}). The game skips the steps unless the player brings them; lines still play.` });
      }
      if (counts.get(actor) > 1 && (!cast || !cast.has(actor))) {
        add(`twin:${part.entryId}:${actor}:${counts.get(actor)}`, { ...here, level: 'problem', text: `${counts.get(actor)} units of this battle share ${name}'s character sheet (${actor}). Only the first of them follows this scene's steps.` });
      }
      if ((step.kind !== 'place' && step.kind !== 'move') || typeof step.x !== 'number' || typeof step.y !== 'number') continue;
      const from = at.get(actor), to = [step.x, step.y];
      at.set(actor, to);
      if (!grid || (step.script === 0 && carried.has(step.at))) continue;
      const tile = grid.tileAt(Math.round(step.x), Math.round(step.y)) ?? grid.tileAt(Math.floor(step.x), Math.floor(step.y));
      if (!tile) {
        add(`off:${part.entryId}:${actor}:${to}`, { ...here, level: 'problem', text: `${name} ${step.kind === 'move' ? 'walks to' : 'is placed at'} ${to.join(', ')}, outside the map (${grid.width} x ${grid.depth} tiles).` });
        if (step.kind === 'move' && from) at.set(actor, from);
        continue;
      }
      if (tile.object !== null) add(`object:${part.entryId}:${actor}:${to}`, { ...here, level: 'note', text: `${name} ${step.kind === 'move' ? 'walks to' : 'is placed at'} ${to.join(', ')}, where an object stands.` });
      if (step.kind !== 'move' || step.retainPose || step.flying || !from) continue;
      const path = [from, ...(step.waypoints ?? []).map((w) => [w.x, w.y]), to];
      if (!whole(...path.flat())) continue;
      let tiles = 0;
      for (let k = 1; k < path.length; k++) {
        const length = walkLength(grid, kinds, rules, path[k - 1], path[k]);
        if (length === null) {
          add(`route:${part.entryId}:${actor}:${path[k - 1]}:${path[k]}`, { ...here, level: 'problem', text: `${name} can't walk from ${path[k - 1].join(', ')} to ${path[k].join(', ')}: no way over the map (at most 2 heights up or 3 down per tile). The game skips the walk.` });
          tiles = 0;
          at.set(actor, from); // the game leaves them there
          break;
        }
        tiles += length;
      }
      if (tiles > WALK_LIMIT) add(`long:${part.entryId}:${actor}:${path}`, { ...here, level: 'problem', text: `${name}'s walk to ${to.join(', ')} is ${tiles} tiles long. The game stops a walk after ${WALK_LIMIT}; split it into two.` });
    }
  }
  return out;
}

/** What only the project's own characters can have wrong. */
async function characterFindings(scene, env, sync) {
  const out = [];
  const place = (p) => (p?.shown ? `at ${p.x}, ${p.y}` : 'out of sight');
  if (scene.castRows.length > CAST_LIMIT) out.push({ key: 'cast', part: scene.parts[0]?.entryId, level: 'problem', text: `This scene has ${scene.castRows.length} cast members. The game handles ${CAST_LIMIT}.` });
  for (const art of await outdatedArt(scene)) {
    out.push({ key: `art:${art.name}`, part: scene.parts[0]?.entryId, level: 'problem', text: `${art.name} still has their earlier pictures in this scene.`,
      fix: { label: 'Update the pictures', run: (live) => outdatedArt(live).then((list) => updateArt(live, list.filter((x) => x.name === art.name))) } });
  }
  for (let slot = 0; slot < scene.cast.length; slot++) {
    if (!isAddedSlot(scene, slot)) continue;
    const actor = slotActor(scene, slot), name = env.name(actor);
    let seen = false;
    for (const part of scene.parts) {
      const steps = buildTimeline(part);
      if (steps.some((s) => s.actor === actor && s.kind === 'fade' && !(s.alpha <= 0)) || steps.some((s) => s.actor === actor && s.kind === 'talk')) seen = true;
      const setup = actorSetup(part, actor);
      if (!setup) continue;
      if (duringBattle(scene, part)) {
        out.push({ key: `battle:${part.entryId}:${actor}`, part: part.entryId, level: 'problem', text: `${name} is ${setup.shown ? 'put back on a fixed tile' : 'hidden'} at the start of this part, which plays during the battle.`,
          fix: { label: 'Leave them where they are', run: (live, livePart) => clearActorStart(live, livePart, actor) } });
      } else if (partBefore(scene, part) && !followsPartBefore(scene, part, actor)) {
        const before = partBefore(scene, part);
        out.push({ key: `follow:${part.entryId}:${actor}`, part: part.entryId, level: 'note', text: `${name} starts this part ${place({ ...setup.pos, shown: setup.shown })}, but part ${before.entryId} leaves them ${place(addedActorEnd(scene, before, actor))}. Fine if you meant it.`,
          fix: { label: 'Start where they were', run: (live, livePart) => followPartBefore(live, livePart, actor) } });
      }
    }
    if (!seen) out.push({ key: `unseen:${actor}`, part: scene.parts[0]?.entryId, level: 'note', text: `${name} was added to this scene but never appears or speaks in it.` });
  }
  sync?.linkScene(scene);
  for (const link of sync?.pairs ?? []) {
    if (link.file !== scene.fileName || !link.sceneAdded || !link.doc.units.includes(link.unit)) continue;
    const part = scene.parts.find((p) => p.entryId === link.part), end = part && addedActorEnd(scene, part, link.actor), tile = sync.posOf(link.unit);
    if (!end?.shown || (end.x === tile.x && end.y === tile.y)) continue;
    out.push({ key: `jump:${link.part}:${link.actor}`, part: link.part, level: 'problem', text: `${env.name(link.actor)} ends this part at ${end.x}, ${end.y} but starts the battle at ${tile.x}, ${tile.y}, so they jump when it begins.`,
      fix: { label: 'End on the battle tile', run: (live, livePart) => setActorEnd(live, livePart, link.actor, tile) } });
  }
  return out;
}

export class SceneCheck {
  /** ctx: { cutscenes() (async), sync, catalog, battles(), tables(), info(), toast, setStatus } */
  constructor(ctx) {
    this.ctx = ctx;
    this.gameDocs = new Map(); // battle file -> its unit table before the project
    this.gameText = null;
    this.kinds = new Map(); // map file -> terrain kind of its surface codes
  }

  /** Scene files to look at: the ones the project (or an unsaved edit) changed, and those that start a battle it changed. */
  async files(cutscenes) {
    const { info, sync, catalog, battles } = this.ctx;
    const paths = await source.changedPaths(info()?.project);
    const names = (dir) => paths.filter((p) => p.toLowerCase().includes(dir)).map((p) => p.split('/').pop());
    const wanted = new Set([...names('event/scene/'), ...cutscenes.edited.keys()].map((n) => n.toLowerCase()));
    this.changedBattles = new Set(names('battle/entry/').map((n) => n.toLowerCase()));
    const chapters = new Set(names('event/chapter/').map((n) => n.toLowerCase()));
    this.changedChapters = CHAPTERS.filter((c) => chapters.has(`${c.file}.dat`.toLowerCase()));
    for (const doc of battles()) {
      if (!doc.dirty && !this.changedBattles.has(doc.fileName.toLowerCase())) continue;
      for (const start of sync.startsOf(doc)) wanted.add(start.file.toLowerCase());
      for (const id of catalog.battleLink(doc)?.scenes ?? []) wanted.add(`${id}.dat`.toLowerCase());
    }
    return cutscenes.files.filter((f) => wanted.has(f.name.toLowerCase()));
  }

  /** A battle's units before the project changed them. */
  async gameDoc(doc) {
    if (!doc || (!doc.dirty && !this.changedBattles.has(doc.fileName.toLowerCase()))) return doc;
    if (!this.gameDocs.has(doc.fileName)) {
      this.gameDocs.set(doc.fileName, (async () => {
        const bytes = await source.readBase(doc.path);
        try { return bytes ? new BattleDoc(await decodeDat(doc.path, { bytes }), doc.fileName) : null; } catch { return null; }
      })());
    }
    return await this.gameDocs.get(doc.fileName) ?? doc;
  }

  /** Text keys the game's own file has in this language, to tell a lost line from one it never had. */
  async loadGameText(localize) {
    if (this.gameText?.path === localize.path) return this.gameText.keys;
    const bytes = await source.readBase(localize.path);
    const base = bytes ? await decodeDat(localize.path, { bytes }).then((dat) => new LocalizeFile(dat, localize.lang)).catch(() => null) : null;
    this.gameText = { path: localize.path, keys: base ? new Set(base.index.keys()) : null };
    return this.gameText.keys;
  }

  async checkScene(file, cutscenes) {
    const { sync, catalog } = this.ctx;
    const scene = cutscenes.edited.get(file.name) ?? await loadCutscene(file.name);
    if (!scene.parts.length || !scene.chapter) return [];
    scene.chapterFile ??= await loadChapter(scene.chapter);
    const messages = await loadMessageTable(scene.chapter), maps = await loadMapTable().catch(() => new Map());
    const rules = await loadWalkTerrain().catch(() => []), gameText = await this.loadGameText(cutscenes.localize);
    const own = gameScene(scene), gameLines = new Set();
    for (const part of own.parts) for (const s of buildTimeline(part)) if (s.msg !== undefined) gameLines.add(s.msg);
    const silent = silentVictories(scene.chapterFile, Number(/_ST_(\d+)/i.exec(file.name)?.[1]));
    const now = new Map(), before = new Map(), battle = cutscenes.retreatContext(scene).doc ?? null;
    for (const part of scene.parts) {
      const record = sceneRecord(scene, part), running = duringBattle(scene, part);
      const doc = record?.battleStage ? sync.scenePreview(scene, record).doc : running ? battle : null;
      const map = record ? maps.get(record.map)?.[0] : null;
      const known = map && catalog.maps.some((m) => m.id === map.id);
      const grid = known ? await catalog.grid(map.id).catch(() => null) : null;
      if (grid && !this.kinds.has(grid.path)) this.kinds.set(grid.path, loadMapKinds(grid.path).catch(() => null));
      const kinds = grid ? await this.kinds.get(grid.path) : null;
      now.set(part.entryId, { doc, grid, kinds, rules, running, off: silent.has(part.entryId) || cutscenes.editorEvent(part, scene)?.off });
      before.set(part.entryId, { doc: await this.gameDoc(doc), grid, kinds, rules, running });
    }
    const names = new Map();
    const name = (actor) => { if (!names.has(actor)) names.set(actor, findName(actor)); return names.get(actor); };
    const findName = (actor) => {
      const slot = scene.cast.findIndex((_, i) => slotActor(scene, i) === actor), character = slot >= 0 ? scene.cast[slot].character : actor;
      if (!scene.castEntry || slot < 0) {
        const look = sync.actorLook(scene.fileName, actor);
        if (look?.name) return look.name;
      }
      return cutscenes.characterName(character) || `Character ${actor}`;
    };
    const missingText = (msg) => (messages.get(msg) ?? []).filter((key) => !cutscenes.localize.get(key) && (!gameLines.has(msg) || gameText?.has(key)));
    const theirs = stepFindings(own, { parts: before, name, missingText: () => [] });
    // A recruit's victory line plays in a copy of the game's own victory part (victorylines.js): what the game has there is not new.
    const gameParts = new Set(own.parts.map((p) => p.entryId)), anyPart = (key) => key.replace(/^(\w+):\d+/, '$1');
    const theirsAnywhere = new Set([...theirs.keys()].map(anyPart));
    const known = (key, finding) => theirs.has(key) || (!gameParts.has(finding.part) && theirsAnywhere.has(anyPart(key)));
    const out = [...stepFindings(scene, { parts: now, name, missingText })].filter(([key, finding]) => !known(key, finding)).map(([key, finding]) => ({ key, ...finding }));
    out.push(...await characterFindings(scene, { name }, sync));
    for (const part of scene.parts) {
      const event = cutscenes.editorEvent(part, scene);
      if (event && !event.off && cutscenes.eventCharacterGone(part, scene)) out.push({ key: `event:${part.entryId}`, part: part.entryId, level: 'problem', text: `This event waits for ${name(event.character)}, who is not in the battle, so it never plays.` });
    }
    const order = new Map(scene.parts.map((p, i) => [p.entryId, i]));
    return out.map((f) => ({ ...f, file: file.name, id: file.id })).sort((a, b) => (order.get(a.part) ?? 0) - (order.get(b.part) ?? 0));
  }

  /** Every finding in the project's scenes. */
  async run(progress) {
    const cutscenes = await this.ctx.cutscenes();
    await this.ctx.sync.finishPending();
    await cutscenes.ensureText();
    this.gameDocs.clear();
    this.kinds.clear();
    const files = await this.files(cutscenes), findings = [];
    for (const [i, file] of files.entries()) {
      progress?.(i + 1, files.length);
      try {
        findings.push(...await this.checkScene(file, cutscenes));
      } catch (error) {
        console.error(error);
        findings.push({ key: 'load', file: file.name, id: file.id, level: 'problem', text: `This scene could not be checked: ${error.message}` });
      }
    }
    findings.push(...await this.numberFindings(files, cutscenes));
    return { scenes: files.length, findings };
  }

  /** Added lines under a number the game has for a line of its own. Opening a scene of the chapter gives them free ones. */
  async numberFindings(files, cutscenes) {
    const out = [];
    for (const chapter of this.changedChapters) {
      const n = (await clashingLines(await loadChapter(chapter))).size, own = (f) => f.chapter === chapter;
      const file = n && (files.find(own) ?? cutscenes.files.find(own));
      if (file) out.push({ key: `numbers:${chapter.file}`, file: file.name, id: file.id, level: 'problem',
        text: `${n} line${n === 1 ? '' : 's'} added to ${chapter.label} ${n === 1 ? 'has a number' : 'have numbers'} the game uses for other lines, so the added text also shows in other scenes.`,
        fix: { label: n === 1 ? 'Give it a free number' : 'Give them free numbers', run() {} } });
    }
    return out;
  }

  /** The Check scenes button. */
  async open() {
    this.ctx.setStatus('Checking the scenes this project changed…');
    const result = await this.run((i, n) => this.ctx.setStatus(`Checking scene ${i} of ${n}…`));
    this.ctx.setStatus(result.findings.length ? `${result.findings.length} thing${result.findings.length === 1 ? '' : 's'} to look at in ${result.scenes} scene${result.scenes === 1 ? '' : 's'}.`
      : `Nothing to look at in the ${result.scenes} scene${result.scenes === 1 ? '' : 's'} checked.`);
    return this.show(result, {});
  }

  /** Before Apply: true to go on. Only problems not already accepted stop to ask. */
  async beforeApply(project, what = 'Apply') {
    const result = await this.run((i, n) => this.ctx.setStatus(`Checking scene ${i} of ${n} before ${what === 'Apply' ? 'Apply' : 'the build'}…`));
    const problems = result.findings.filter((f) => f.level === 'problem');
    const store = `scene-check:${project}`, sign = (list) => JSON.stringify(list.map((f) => `${f.file}|${f.key}`).sort());
    const accepted = new Set(JSON.parse(localStorage.getItem(store) ?? '[]'));
    if (problems.every((f) => accepted.has(`${f.file}|${f.key}`))) return true;
    const go = await this.show(result, { apply: what });
    if (go) localStorage.setItem(store, sign(problems));
    return go;
  }

  /** The list. Resolves true when "Apply anyway" was chosen. */
  show({ scenes, findings }, { apply = false }) {
    const dialog = document.querySelector('#scene-check'), list = dialog.querySelector('#sc-list');
    const count = findings.filter((f) => f.level === 'problem').length, notes = findings.length - count;
    dialog.querySelector('#sc-hint').textContent = findings.length
      ? `${scenes} scene${scenes === 1 ? '' : 's'} checked: ${count} problem${count === 1 ? '' : 's'}${notes ? `, ${notes} note${notes === 1 ? '' : 's'}` : ''}. Only things this project changed are listed.`
      : `${scenes} scene${scenes === 1 ? '' : 's'} checked. Nothing found. This can't tell whether a scene plays the way you want, so still watch it in the game.`;
    const groups = Map.groupBy ? Map.groupBy(findings, (f) => f.id) : findings.reduce((m, f) => m.set(f.id, [...m.get(f.id) ?? [], f]), new Map());
    list.innerHTML = [...groups].map(([id, items]) => `<section><h3>${esc(id)}</h3>${items.map((f) => `<div class="sc-item ${f.level}"><p>${f.part != null ? `<b>Part ${f.part}</b> ` : ''}${esc(f.text)}</p>
      <div><button type="button" class="ghost" data-open="${findings.indexOf(f)}">Open</button>${f.fix ? `<button type="button" class="ghost" data-fix="${findings.indexOf(f)}">${esc(f.fix.label)}</button>` : ''}</div></div>`).join('')}</section>`).join('');
    const go = dialog.querySelector('#sc-apply');
    go.hidden = !apply;
    if (apply) go.textContent = `${apply} anyway`;
    dialog.querySelector('#sc-close').textContent = apply ? 'Stop and fix' : 'Close';
    dialog.returnValue = '';
    return new Promise((resolve) => {
      const act = (button, work) => { button.onclick = () => { dialog.close(); work().catch((error) => { console.error(error); this.ctx.toast(error.message, true); }); }; };
      for (const b of list.querySelectorAll('[data-open]')) act(b, () => this.goTo(findings[Number(b.dataset.open)]));
      for (const b of list.querySelectorAll('[data-fix]')) act(b, () => this.fix(findings[Number(b.dataset.fix)]));
      dialog.onclose = () => resolve(dialog.returnValue === 'apply');
      dialog.showModal();
    });
  }

  /** Open the scene, part and step of a finding. */
  async goTo(finding) {
    const cutscenes = await this.ctx.cutscenes({ show: true });
    if (cutscenes.scene?.fileName !== finding.file) await cutscenes.openScene(cutscenes.files.find((f) => f.name === finding.file));
    const index = cutscenes.scene.parts.findIndex((p) => p.entryId === finding.part);
    if (index >= 0 && index !== cutscenes.scriptIndex) await cutscenes.selectScript(index);
    if (finding.step) {
      const at = cutscenes.steps.findIndex((s) => s.script === finding.step.script && s.at === finding.step.at);
      if (at >= 0) cutscenes.stepTo(at);
    }
    return cutscenes;
  }

  /** Put one finding right (undoable in Cutscenes), then check again. */
  async fix(finding) {
    const cutscenes = await this.goTo(finding);
    await cutscenes.repair(finding.fix.label, (scene, part) => finding.fix.run(scene, part));
    await this.open();
  }
}
