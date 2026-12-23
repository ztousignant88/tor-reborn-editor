// Where a story battle opens and where it ends, read from the story steps (PGRS).
// During a battle the game listens to every rule of the current story stage; the
// battle number on a step only tells it what to load. A battle is over when a
// triggered chain returns to a map or runs on into another story stage.
import {view} from '../lib/pakd.js';

const DURING = new Set([1,2,5,14]); // turn start, action end, turn end, unit fell
const STORY_FLAGS = 30;             // local flags below this are only set by story steps

/** The step a chain ends the battle on: back to a map, or into another story stage. */
export function endsBattle(chapter, r, all=chapter.allRecords()) {
  if (r.nextOther) return r.nextOther===1 || r.nextOther===2;
  if (!r.nextScene) return false;
  const next = all.filter(n=>n.scene===r.nextScene);
  return next.length>0 && next.every(n=>n.stage!==r.stage);
}

/**
 * loads: the steps that start this battle. opening: every step that can play before it.
 * live: the steps its rules can reach. ends: those that end it, apart from a game over.
 */
export function battleFlow(chapter, record) {
  const all = chapter.allRecords(), same = all.filter(r=>r.stage===record.stage);
  const at = new Map(), before = new Map();
  for (const r of same) (at.get(r.scene) ?? at.set(r.scene,[]).get(r.scene)).push(r);
  for (const r of same) if (r.nextScene && !r.nextOther) (before.get(r.nextScene) ?? before.set(r.nextScene,[]).get(r.nextScene)).push(r);
  const rules = r => r.invk ? (chapter.triggers.entries.get(r.invk) ?? []).filter(t=>DURING.has(t.group)) : [];
  // Only reached from a rule that fires during a battle?
  const during = (r, seen=new Set()) => {
    if (rules(r).length) return true;
    const path = new Set(seen).add(r.i), from = (before.get(r.scene) ?? []).filter(p=>!path.has(p.i));
    return from.length>0 && from.every(p=>during(p,path));
  };
  const loads = record.battleStage ? same.filter(r=>r.battleStage===record.battleStage && !during(r)) : [];

  const opening = new Map();
  let queue = [...loads];
  while (queue.length) {
    const r = queue.pop();
    if (opening.has(r.i)) continue;
    opening.set(r.i,r);
    queue.push(...(before.get(r.scene) ?? []), ...at.get(r.scene));
  }
  queue = [...loads];
  const after = new Set();
  while (queue.length) {
    const r = queue.pop();
    if (after.has(r.i)) continue;
    after.add(r.i); opening.set(r.i,r);
    if (r.nextScene && !r.nextOther) queue.push(...(at.get(r.nextScene) ?? []));
  }

  // A shared stage can hold a first visit and its repeats. A rule that needs a
  // story flag only counts when a step of this battle sets it.
  const flags = new Set();
  const note = r => {
    for (const field of ['task','extraTask']) {
      let commands; try { commands = chapter.taskBank.commands(r[field]); } catch { continue; }
      for (const c of commands) if (c.op===2 && c.raw[4]) flags.add(c.raw[2]|c.raw[3]<<8);
    }
  };
  for (const r of opening.values()) note(r);
  const possible = t => t.expression?.op!==0x60 || !t.conditions.some(c=>
    c.op===0x31 && c.args[0]<STORY_FLAGS && c.args[1]===0 && c.args[2]===1 && !flags.has(c.args[0]));
  const live = new Map();
  for (let more=true; more;) {
    more = false;
    for (const root of same) {
      if (live.has(root.i) || !rules(root).some(possible)) continue;
      queue = [...at.get(root.scene)];
      while (queue.length) {
        const r = queue.pop();
        if (live.has(r.i)) continue;
        live.set(r.i,r); note(r); more = true;
        if (r.nextScene && !r.nextOther) queue.push(...(at.get(r.nextScene) ?? []));
      }
    }
  }
  const ends = [...live.values()].filter(r=>endsBattle(chapter,r,all)).sort((a,b)=>a.i-b.i);
  return {loads, opening, live, ends};
}

/**
 * The step that opens the battle: `part` when it plays before the battle, else the step
 * that loads it. Carries the battle's number, which a scene before the battle may not have.
 */
export function openingStep(chapter, record, part) {
  const own = chapter.allRecords().filter(r=>r.stage===record.stage && r.scene===part);
  let step = own.find(r=>r.battleStage===record.battleStage);
  if (!step) {
    const flow = battleFlow(chapter,record);
    step = own.find(r=>flow.opening.has(r.i)) ?? flow.loads[0];
  }
  return step ? {...step, battleStage:record.battleStage} : null;
}

/** Whether `part` plays before the battle. Some linked parts are the battle's closing scene. */
export function opensBattle(chapter, record, part) {
  const own = chapter.allRecords().filter(r=>r.stage===record.stage && r.scene===part);
  if (own.some(r=>r.battleStage===record.battleStage)) return true;
  const {opening} = battleFlow(chapter,record);
  return own.some(r=>opening.has(r.i));
}
