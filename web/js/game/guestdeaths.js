import {view} from '../lib/pakd.js';
import {addEventPart,buildTimeline,COMMANDS,insertBefore} from './cutscene.js';
import {encodeTask} from './scenetasks.js';
import {decodeForEdit,encodeFromEdit} from './textcodec.js';
import {STYLE_LINE} from './battleretreats.js';

export const DEATH_LINE = {
  'en-us': "I can't believe I died in a place like this.",
  'de-de': 'Ich kann nicht glauben, dass ich an so einem Ort sterbe.',
  'es-es': 'No puedo creer que vaya a morir en un lugar así.',
  'fr-fr': 'Je ne peux pas croire que je meure dans un endroit pareil.',
  'ja-jp': 'こんなところで死ぬなんて、信じられない。',
  'ko-kr': '이런 곳에서 죽다니, 믿을 수 없어.',
  'zh-cn': '真不敢相信，我竟然死在这种地方。',
  'zh-tw': '真不敢相信，我竟然死在這種地方。',
};
const keyFor=(scene,opening,name,actor)=>`SCENARIO_${scene.chapter.prefix.toUpperCase()}_GUEST_DEATH_${opening.stage}_${opening.scene}_${name}_${actor}_TEXT`;
const registration=actor=>Uint8Array.of(22,0,actor&255,actor>>8);
const protects=(c,actor)=>c.op===22&&(c.args[0]|c.args[1]<<8)===actor;

// The editor's defeat scene for `actor`: its text key names the battle, opening, unit name
// and actor; its part plays on Action end at 0 HP (0x37) once (its own flag, 0x31).
// `speaks` is false when the default line was deleted or replaced in Cutscenes; the scene
// is still found, so removing the guest switches it off and adding them again re-uses it
// (createGuestDeath allows one such scene per actor and battle).
export function guestDeath(scene,opening,name,actor) {
  const chapter=scene.chapterFile,key=keyFor(scene,opening,name,actor);
  const msg=chapter.rows.find(r=>new TextDecoder().decode(r.key)===key)?.msg;
  if(msg===undefined)return null;
  const found=[];
  for(const row of chapter.allRecords().filter(r=>r.stage===opening.stage)){
    const rule=chapter.triggers.entries.get(row.invk)?.find(t=>t.group===2&&t.conditions.some(c=>c.op===0x37&&c.args[1]===actor)&&t.conditions.some(c=>c.op===0x31));
    if(!rule)continue;
    const part=scene.parts.find(p=>p.entryId===row.scene);
    if(part)found.push({part,rule,speaks:buildTimeline(part).some(s=>s.kind==='talk'&&s.msg===msg)});
  }
  const hit=found.find(f=>f.speaks)??(found.length===1?found[0]:null);
  if(!hit)return null;
  const {part,rule,speaks}=hit;
  return {chapter,key,msg,part,rule,speaks,opening:opening.scene,stage:opening.stage,actor,enabled:!rule.conditions.some(c=>c.op===0x31&&c.args[2]===1)};
}

// The opening's task may be shared. Reuse an identical payload where possible;
// this also avoids growing the task bank when a placement is undone and redone.
function openingTask(chapter,opening,commands) {
  const payload=encodeTask(commands), bank=chapter.taskBank;
  const same=[...bank.entries].find(([,b])=>b.length>=payload.length&&payload.every((x,i)=>b[i]===x));
  const id=commands.length?(same?.[0]??bank.add(payload)):0;
  view(chapter.records[opening.i]).setUint16(8,id,true);
  chapter.edited=true;
}

export function setDeathPlacement(event,enabled) {
  if(event.enabled===enabled)return;
  const {chapter,rule,actor}=event;
  const open=chapter.allRecords().find(r=>r.scene===event.opening&&r.stage===event.stage);
  const commands=chapter.taskBank.commands(open.task);
  const checks=rule.conditions.filter(c=>!(c.op===0x31&&c.args[2]===1));
  const flag=checks.find(c=>c.op===0x31).args[0];
  if(!enabled)checks.push({op:0x31,args:[flag,0,1]});
  if(enabled&&!commands.some(c=>protects(c,actor))&&commands.filter(c=>c.op===22).length>=30)
    throw new Error('The opening already registers 30 scripted casualty actors.');
  chapter.invocationBank().replaceMirrors(rule.id,rule,[{op:0x60,args:[checks.length]},...checks]);
  const next=enabled?[...commands.filter(c=>!protects(c,actor)).map(c=>c.raw),registration(actor)]:commands.filter(c=>!protects(c,actor)).map(c=>c.raw);
  openingTask(chapter,open,next);chapter.refreshTriggers();
  event.rule=chapter.triggers.entries.get(rule.id).find(t=>t.group===2);
  event.enabled=enabled;
}

export async function createGuestDeath(scene,opening,{name,template:actor},loc) {
  const chapter=scene.chapterFile, existing=guestDeath(scene,opening,name,actor);
  if(existing){setDeathPlacement(existing,true);return existing;}
  const before=chapter.taskBank.commands(opening.task),key=keyFor(scene,opening,name,actor);
  const stage=chapter.allRecords().filter(r=>r.stage===opening.stage);
  if(before.some(c=>protects(c,actor))||stage.some(r=>chapter.triggers.entries.get(r.invk)?.some(t=>t.group===2&&t.conditions.some(c=>c.op===0x37&&c.args[1]===actor))))
    throw new Error('This actor already has a scripted casualty in this battle. Edit the existing scene in Dialogue.');
  if(before.filter(c=>c.op===22).length>=30)throw new Error('The opening already registers 30 scripted casualty actors.');
  const style=loc.get(STYLE_LINE);
  if(!style)throw new Error('The battle dialogue text table is unavailable.');
  const bytes=encodeFromEdit(DEATH_LINE[loc.lang]??DEATH_LINE['en-us'],decodeForEdit(style).info);
  const ev=chapter.addBattleEvent(opening,{group:2,character:actor,uponDeath:true});
  // A defeat scene removed after the project was reopened leaves its saved message row
  // (only rows added since opening can be taken out): speak that one again, with its text.
  const dec=new TextDecoder(), kept=chapter.rows.find(r=>dec.decode(r.key)===key)?.msg;
  let msg,part;
  const newText=!loc.has(key);
  try {
    part=await addEventPart(scene,{...opening,scene:ev.scene});
    msg=kept??chapter.addMessage(name,[key]);
    insertBefore(scene,part,null,[{native:175,args:[actor]},COMMANDS.talk(actor,msg,28),COMMANDS.closeDialogue(),{native:220,args:[actor]}]);
    if(newText)loc.add(key,bytes,`SCENARIO_${scene.chapter.prefix.toUpperCase()}_`);
    openingTask(chapter,opening,[...before.map(c=>c.raw),registration(actor)]);
    scene.messages=chapter.messages();
    return {...guestDeath(scene,opening,name,actor),newText};
  } catch(error) {
    if(part){
      scene.parts=scene.parts.filter(p=>p!==part);
      scene.entries=scene.entries.filter(e=>e.id!==ev.scene&&e.id!==0x8000+ev.scene);
    }
    if(msg!==undefined&&kept===undefined)chapter.removeMessage(msg);
    chapter.removeBattleEvent(ev);
    throw error;
  }
}
