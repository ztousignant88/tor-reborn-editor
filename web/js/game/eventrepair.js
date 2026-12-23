// Turn events and low-HP retreats made by earlier editor versions checked the
// unit's name number. The game compares the character sheet number (+0x02), so
// they never played for characters whose two numbers differ.
import {view} from '../lib/pakd.js';
import {FIELD,readField} from './entryunit.js';
import {EVENT_FLAG_LIMIT} from './chapter.js';
import {isCustomUnitName,speakerFor} from './unitspeakers.js';
import {existingRetreat} from './battleretreats.js';
import {buildTimeline,gameScene,setStepField} from './cutscene.js';
import {parsePakd,parseXlce} from '../lib/pakd.js';
import {decodeDat} from './datfile.js';
import {source} from './source.js';

const withCharacter=(rule,ops,character)=>[rule.expression,...rule.conditions.map(c=>
  ops.includes(c.op)?{...c,args:[...c.args.slice(0,-1),character]}:c)];

/**
 * Point this scene's editor-made events at character sheets. `docFor(record)`
 * gives the battle of a story step. Ambiguous events are left alone.
 * Returns the parts that changed.
 */
export function repairEventCharacters(scene,docFor) {
  const chapter=scene.chapterFile,stage=Number(/_ST_(\d+)/i.exec(scene.fileName)?.[1]),changed=[];
  if(!chapter)return changed;
  for(const part of scene.parts){
    if(part.name!=='cut_scene_new')continue;
    const record=chapter.allRecords().find(r=>r.stage===stage&&r.scene===part.entryId);
    const rule=record&&chapter.triggers.entries.get(record.invk)?.find(t=>[1,5].includes(t.group)&&
      t.conditions.some(c=>c.op===0x31&&c.args[1]===0&&c.args[2]===0)&&t.conditions.some(c=>c.op===0x33&&c.args[0]===0));
    const doc=rule&&docFor(record);
    if(!doc)continue;
    const id=rule.conditions.find(c=>c.op===0x33).args[1],rows=doc.unitSlots().map(s=>doc.row(s));
    if(rows.some(r=>readField(r,FIELD.template)===id))continue;
    const named=rows.filter(r=>readField(r,FIELD.name)===id);
    if(named.length!==1)continue;
    const commands=withCharacter(rule,[0x33],readField(named[0],FIELD.template));
    const check=commands.find(c=>c.op===0x31),old=check.args[0];
    let task=0,flag=0;
    if(old>=EVENT_FLAG_LIMIT&&chapter.allRecords().every(r=>r.i===record.i||(r.invk!==record.invk&&r.task!==record.task))){
      flag=chapter.freeEventFlag(record.stage);
      if(flag){
        task=chapter.addFlagTask(flag);
        commands[commands.indexOf(check)]={...check,args:[flag,...check.args.slice(1)]};
      }
    }
    chapter.invocationBank().replaceMirrors(record.invk,rule,commands);
    if(task)view(chapter.records[record.i]).setUint16(8,task,true);
    chapter.edited=true;chapter.refreshTriggers();changed.push(part);
  }
  const prefix=`SCENARIO_${scene.chapter.prefix.toUpperCase()}_RETREAT_${stage}_`;
  for(const row of chapter.rows){
    const key=new TextDecoder().decode(row.key);
    if(!key.startsWith(prefix))continue;
    const [battleStage,name,template]=key.slice(prefix.length).split('_').map(Number);
    if(name===template)continue;
    const r=existingRetreat(scene,{stage,battleStage},name,template);
    if(!r||r.trigger.conditions.find(c=>c.op===0x38).args[2]!==name)continue;
    chapter.invocationBank().replaceMirrors(r.record.invk,r.trigger,withCharacter(r.trigger,[0x38,0x3c],template));
    chapter.edited=true;chapter.refreshTriggers();changed.push(r.part);
  }
  return changed;
}

/** Default defeat, retreat and join lines used to store a custom unit name as the speaker. Returns how many changed. */
export function repairLineSpeakers(scene) {
  const chapter=scene.chapterFile,stage=Number(/_ST_(\d+)/i.exec(scene.fileName)?.[1]);
  if(!chapter)return 0;
  const own=new RegExp(`^SCENARIO_[^_]+_(?:GUEST_DEATH|RETREAT|RECRUIT)_${stage}_`),dec=new TextDecoder();
  let n=0;
  for(const row of chapter.rows){
    if(!isCustomUnitName(row.speaker)||!own.test(dec.decode(row.key)))continue;
    row.speaker=speakerFor(row.speaker);n++;
  }
  if(n){chapter.pagesEdited=true;chapter.edited=true;}
  return n;
}

/**
 * A recruit's spoken line copies the battle's victory step. Where the story branches at that
 * step, earlier versions copied only its first row, so the other way on was lost. Give each
 * copy the missing row back. Returns how many copies changed.
 */
export function repairVictoryBranches(scene) {
  const chapter=scene.chapterFile,stage=Number(/_ST_(\d+)/i.exec(scene.fileName)?.[1]);
  if(!chapter)return 0;
  const same=chapter.allRecords().filter(r=>r.stage===stage),count=new Map(),raw=r=>chapter.records[r.i];
  for(const r of same)count.set(r.scene,(count.get(r.scene)??0)+1);
  const branch=r=>raw(r).subarray(0x19,0x1c).join();
  const alone=r=>count.get(r.scene)===1&&!!raw(r)[0x19]&&!!(r.flags&128)&&!same.some(n=>n.nextScene===r.scene);
  // the row left behind: nothing leads to its step and no rule starts it
  const lost=same.filter(r=>alone(r)&&!r.invk&&r.nextScene),add=new Map(),drop=new Set();
  for(const row of lost){
    const copies=same.filter(r=>alone(r)&&r.invk===r.scene&&r.scene>row.scene&&r.battleStage===row.battleStage&&
      branch(r)===branch(row)&&raw(r)[0x16]!==raw(row)[0x16]);
    if(!copies.length)continue;
    drop.add(raw(row));
    for(const r of copies){
      const back=raw(row).slice();view(back).setUint16(4,r.scene,true);
      add.set(raw(r),[...(add.get(raw(r))??[]),back]);
    }
  }
  if(!add.size)return 0;
  chapter.records=chapter.records.flatMap(r=>drop.has(r)?[]:[r,...(add.get(r)??[])]);
  chapter.edited=true;
  return add.size;
}

/**
 * Numbers that added lines share with the game's second line list (Chapter 4). The game keeps
 * the first list's line, so the added text also showed in the scene that owns the number.
 * Lines the game files had before the project are not counted. Returns a Set.
 */
export async function clashingLines(chapter) {
  const second=new Set(chapter.secondRows.map(r=>r.msg)),clash=new Set(chapter.rows.map(r=>r.msg).filter(m=>second.has(m)));
  if(!clash.size)return clash;
  const bytes=await source.readBase(chapter.path); // null: the project has not changed this chapter
  if(!bytes)return new Set();
  const before=parseXlce((await decodeDat(chapter.path,{bytes})).pakd.entries.find(e=>e.id===6).data);
  for(let i=0;i<before.count;i++)clash.delete(view(before.row(i)).getUint16(0,true));
  return clash;
}

/** The steps of a scene the project changed that show an added line under one of the numbers in `clash`. */
function addedLineSteps(scene,clash,secondKeys) {
  const lines=part=>buildTimeline(part).filter(s=>(s.kind==='talk'||s.kind==='narration')&&clash.has(s.msg));
  const own=scene.compared?gameScene(scene).parts.map(part=>({id:part.entryId,steps:lines(part)})):[];
  const theirs=new Set(own.flatMap(p=>p.steps.map(s=>s.msg))),out=[];
  for(const part of scene.parts){
    const steps=lines(part);
    if(!steps.length)continue;
    if(!scene.compared){
      // Only the project has this scene: the game's line belongs to the part with its scene number.
      const number=Number(/(\d+)$/.exec(part.name)?.[1]);
      out.push(...steps.filter(s=>Number(/^SCENARIO_[^_]+_(\d+)/.exec(secondKeys.get(s.msg))?.[1])!==number).map(step=>({part,step})));
      continue;
    }
    const before=own.find(p=>p.id===part.entryId)?.steps;
    for(const msg of new Set(steps.map(s=>s.msg))){
      const rest=steps.filter(s=>s.msg===msg);
      if(theirs.has(msg)){
        if(!before)continue; // a copy of one of the game's parts
        for(const old of before.filter(s=>s.msg===msg))rest.splice(Math.max(0,rest.findIndex(s=>s.actor===old.actor)),1);
      }
      out.push(...rest.map(step=>({part,step})));
    }
  }
  return out;
}

/** Give the lines in `clash` free numbers, in the chapter and in the project's `scenes`. Returns the scenes that changed. */
export function moveClashingLines(chapter,clash,scenes) {
  let next=chapter.freeMessage();
  const moves=new Map([...clash].sort((a,b)=>a-b).map(m=>[m,next++])),dec=new TextDecoder();
  const secondKeys=new Map(chapter.secondRows.map(r=>[r.msg,dec.decode(r.key)]));
  const found=scenes.map(scene=>[scene,addedLineSteps(scene,clash,secondKeys)]).filter(([,steps])=>steps.length);
  for(const [scene,steps] of found){
    for(const {part,step} of steps)setStepField(part,step,'msg',moves.get(step.msg));
    scene.messages=null;
  }
  chapter.renumberMessages(moves);
  return found.map(([scene])=>scene);
}
