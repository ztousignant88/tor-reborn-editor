import {outcomeOf} from './battlerules.js';
import {addVictoryLines} from './victorylines.js';
import {addEventPart, buildTimeline, COMMANDS, insertBefore} from './cutscene.js';
import {addSurvivorJoin} from './survivorjoins.js';
import {STYLE_LINE} from './battleretreats.js';
import {decodeForEdit, encodeFromEdit} from './textcodec.js';

export const JOIN_LINE = {
  'en-us': "If you'll have me, I'd like to fight by your side.",
  'de-de': 'Wenn ihr mich aufnehmt, würde ich gern an eurer Seite kämpfen.',
  'es-es': 'Si me aceptáis, me gustaría luchar a vuestro lado.',
  'fr-fr': "Si vous voulez bien de moi, j’aimerais combattre à vos côtés.",
  'ja-jp': 'よければ、私も共に戦わせてほしい。',
  'ko-kr': '받아 준다면 나도 곁에서 함께 싸우고 싶어.',
  'zh-cn': '如果你们愿意接纳我，我想与你们并肩作战。',
  'zh-tw': '如果你們願意接納我，我想與你們並肩作戰。',
};

export const joinKey = (scene, stage, first, name) =>
  `SCENARIO_${scene.chapter.prefix.toUpperCase()}_RECRUIT_${stage}_${first}_${name}_TEXT`;

// All victory routes for a placement share one message. Each character has
// their own text entry, even if their default wording is the same.
export async function addJoinLines(scene, ids, name, actor, loc) {
  const chapter=scene.chapterFile;
  const records=ids.map(id=>chapter.allRecords().find(r=>r.scene===id));
  const occupied=new Set(scene.entries.map(e=>e.id));
  if(!ids.length || records.some(r=>!r || ![2,3].includes(r.menuType) || r.flags&128 ||
    r.scene>=0x8000 || occupied.has(r.scene) || occupied.has(0x8000+r.scene)))
    throw new Error('The recruitment dialogue needs a free script for each offer.');
  const key=joinKey(scene,records[0].stage,ids[0],name);
  const style=loc.get(STYLE_LINE);
  if(!style)throw new Error('The battle dialogue text table is unavailable.');
  const bytes=encodeFromEdit(JOIN_LINE[loc.lang]??JOIN_LINE['en-us'],decodeForEdit(style).info);
  const added=new Set(ids.flatMap(id=>[id,0x8000+id]));
  const newText=!loc.has(key), msg=chapter.addMessage(name,[key]);
  try {
    for(const r of records){
      const part=await addEventPart(scene,r);
      insertBefore(scene,part,null,[{native:175,args:[actor]},COMMANDS.talk(actor,msg,28),COMMANDS.closeDialogue()]);
    }
    if(newText)loc.add(key,bytes,`SCENARIO_${scene.chapter.prefix.toUpperCase()}_`);
    for(const r of records)chapter.records[r.i][0x1e]|=128;
    scene.messages=chapter.messages();
    return {ids,key,newText};
  } catch(error){
    scene.parts=scene.parts.filter(p=>!added.has(p.entryId));
    scene.entries=scene.entries.filter(e=>!added.has(e.id));
    chapter.removeMessage(msg);
    throw error;
  }
}

export async function addSpeakingJoin(scene,scope,name,actor,donor,loc,enemy=false){
  const chapter=scene.chapterFile, bank=chapter.invocationBank();
  if(enemy && scope.ends.length){
    const stage=scope.ends[0],records=chapter.allRecords().filter(r=>r.stage===stage.stage&&r.battleStage===stage.battleStage);
    const roots=records.filter(r=>chapter.triggers.entries.get(r.invk)?.some(t=>t.group===2)&&outcomeOf(chapter,records,r)==='victory');
    if(roots.length)scope={...scope,ends:roots,beforeContinuation:true};
  }
  const original=scope.ends.map(r=>[r.i,chapter.records[r.i].slice()]);
  const count=chapter.records.length, invocation=bank.nextId(), dirty=bank.dirty, edited=chapter.edited;
  const resources=new Set(scene.entries.map(e=>e.id));
  const ids=addSurvivorJoin(chapter,scope,actor,donor,resources);
  let msg;
  try {
    const style=loc.get(STYLE_LINE);
    if(!style)throw new Error('The battle dialogue text table is unavailable.');
    const record=scope.ends[0],key=joinKey(scene,record.stage,ids[0],name);
    const bytes=encodeFromEdit(JOIN_LINE[loc.lang]??JOIN_LINE['en-us'],decodeForEdit(style).info);
    msg=chapter.addMessage(name,[key]);
    const result=addVictoryLines(scene,record,actor,msg,ids,enemy);
    if(!result.covered){
      chapter.removeMessage(msg);
      return {ids,warning:'Recruitment offer added. This battle has no supported action-end victory script for a spoken line.'};
    }
    const newText=!loc.has(key);
    if(newText)loc.add(key,bytes,`SCENARIO_${scene.chapter.prefix.toUpperCase()}_`);
    scene.messages=chapter.messages();
    return {ids,key,newText,warning:result.skipped?'Recruitment dialogue added on the supported victory routes. Other routes retain their original scripts.':''};
  }
  catch(error){
    if(msg!==undefined)chapter.removeMessage(msg);
    chapter.records.length=count;
    for(const [i,row] of original)chapter.records[i].set(row);
    for(const id of ids)chapter.addedScenes.delete(id);
    bank.remove(invocation);bank.dirty=dirty;chapter.refreshTriggers();chapter.edited=edited;
    throw error;
  }
}

const messageCache=new WeakMap();
function spokenMessages(part){
  const cached=messageCache.get(part);
  if(cached?.data===part.data)return cached.messages;
  const messages=buildTimeline(part).filter(s=>s.kind==='talk').map(s=>s.msg);
  messageCache.set(part,{data:part.data,messages});
  return messages;
}

export function recruitmentLines(scene){
  const chapter=scene?.chapterFile;
  if(!chapter)return [];
  const stage=Number(/_ST_(\d+)/i.exec(scene.fileName)?.[1]);
  const prefix=`SCENARIO_${scene.chapter.prefix.toUpperCase()}_RECRUIT_${stage}_`, messages=new Map();
  for(const row of chapter.rows){
    const key=new TextDecoder().decode(row.key);
    if(key.startsWith(prefix))messages.set(row.msg,{key,name:row.speaker});
  }
  if(!messages.size)return [];
  const active=new Set(chapter.allRecords().filter(r=>{
    if(r.stage!==stage||!(r.flags&128))return false;
    const rule=chapter.triggers.entries.get(r.invk)?.find(t=>t.group===2);
    return !rule?.conditions.some(c=>c.op===0x37&&rule.conditions.some(a=>a.op===0x3c&&a.args[1]===c.args[1]));
  }).map(r=>r.scene));
  const used=new Set();
  for(const part of scene.parts){
    if(active.has(part.entryId))for(const msg of spokenMessages(part)){
      if(messages.has(msg))used.add(msg);
    }
  }
  return [...used].map(msg=>messages.get(msg));
}

export function hasJoinLine(scene,id){
  const part=scene.parts.find(p=>p.entryId===id);
  return !!part && spokenMessages(part).some(msg=>
    scene.chapterFile?.pageKeys(msg).some(key=>key.startsWith(`SCENARIO_${scene.chapter.prefix.toUpperCase()}_RECRUIT_`)));
}
