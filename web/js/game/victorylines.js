// Speak while the field actors still exist. Use the chapter's action-end rules
// and carry the original script, victory task and continuation into each outcome.
import {view} from '../lib/pakd.js';
import {buildTimeline,insertBefore,COMMANDS} from './cutscene.js';
import {outcomeOf} from './battlerules.js';
import {encodeInvocation} from './scenetriggers.js';
import {battleFlow} from './battleendings.js';

function alternatives(rule){
  const c=rule.conditions;
  if(rule.expression?.args[0]!==c.length)return null;
  switch(rule.expression.op){
    case 0x60:return [c];
    case 0x62:return c.length===5 ? [c[2],c[3]].map(x=>[c[0],c[1],x,c[4]]) : null;
    case 0x69:return c.length===7 ? c.slice(4).filter((v,i,a)=>a.findIndex(x=>x.op===v.op&&String(x.args)===String(v.args))===i).map(x=>[...c.slice(0,4),x]) : null;
    default:return null;
  }
}

export function addVictoryLines(scene,record,actor,msg,offers,enemy,linked=new Set()){
  const chapter=scene.chapterFile, all=chapter.allRecords(), bank=chapter.invocationBank();
  const scope=all.filter(r=>r.stage===record.stage), {live,ends}=battleFlow(chapter,record);
  const leaving=new Set(ends.map(r=>r.i)), silent=silentVictories(chapter,record.stage);
  const rules=bank.groups[2], replaceRules=new Map(),replaceRows=new Map(),replaceParts=new Map(), replaceEntries=new Map();
  const occupied=new Set(scene.entries.map(e=>e.id));
  let next=Math.max(bank.nextId(),...all.flatMap(r=>[r.scene+1,r.nextScene+1]));
  let skipped=0;
  for(const rule of rules){
    const root=scope.find(r=>r.invk===rule.id);
    if(!root||!live.has(root.i)||silent.has(root.scene)||outcomeOf(chapter,scope,root,leaving)!=='victory')continue;
    // The step can have several rows, one for each way the story goes on.
    const steps=scope.filter(r=>r.scene===root.scene);
    const part=scene.parts.find(p=>p.entryId===root.scene);
    const index=scene.entries.find(e=>e.id===0x8000+root.scene);
    const clauses=alternatives(rule);
    if(!part||!index||!clauses||all.some(r=>r.nextScene===root.scene)||
       steps.some(r=>r!==root&&r.invk)||all.filter(r=>r.invk===rule.id).length!==1||chapter.triggers.entries.get(rule.id).length!==1){skipped++;continue;}
    const lines=buildTimeline(part).filter(s=>s.script===0);
    const end=lines.findIndex(s=>s.native===269);
    if(end<0){skipped++;continue;}
    const defeated=new Set(rule.conditions.filter(c=>c.op===0x37&&c.args[0]===0).map(c=>c.args[1]));
    const anchor=lines.slice(0,end).find(s=>s.native===175&&defeated.has(s.args[0]))??lines[end];
    const edited={...part}, temp={entries:[{id:part.entryId,data:part.data}]};
    insertBefore(temp,edited,anchor,[{native:175,args:[actor]},COMMANDS.talk(actor,msg,28),COMMANDS.closeDialogue()]);
    const variants=clauses.map(checks=>({part:edited,checks:[...checks,{op:0x3c,args:[1,actor]}]}));
    variants.push({part,checks:null});
    const rs=[],ps=[],es=[],ixs=[],ts=[];
    // Enemy actors may already have left by the post-battle HP check. When
    // their gate directly follows victory, route using the live field result.
    const route=(row,next,speaks)=>{
      const offer=enemy&&offers.find(n=>n-1===next);
      if(offer)view(row).setUint16(10,speaks?offer:offer+1,true);
    };
    for(const variant of variants){
      if(!variant.checks&&linked.has(part.entryId)){
        for(const r of steps){route(chapter.records[r.i],r.nextScene,false);rs.push(chapter.records[r.i]);}
        ps.push(part);ts.push(rule);
        es.push(scene.entries.find(e=>e.id===part.entryId));ixs.push(index);
        continue;
      }
      while(occupied.has(next)||occupied.has(next+0x8000))next++;
      if(next>=0x8000)throw Error('The chapter has no free battle scenes for survivor dialogue.');
      const id=next++, checks=variant.checks??rule.conditions;
      const expression=variant.checks?{op:0x60,args:[checks.length]}:rule.expression;
      ts.push({id,group:2,expression,conditions:checks,raw:encodeInvocation(id,[expression,...checks])});
      for(const r of steps){
        const row=chapter.records[r.i].slice(),v=view(row);
        v.setUint16(4,id,true);v.setUint16(6,r===root?id:0,true);
        route(row,r.nextScene,!!variant.checks);
        rs.push(row);
      }
      ps.push({...variant.part,entryId:id,isNew:true,offset:-1,origLength:0});
      es.push({id,data:variant.part.data});ixs.push({id:id+0x8000,data:index.data});
    }
    replaceRules.set(rule,ts);steps.forEach((r,k)=>replaceRows.set(chapter.records[r.i],k?[]:rs));replaceParts.set(part,ps);
    replaceEntries.set(root.scene,es);replaceEntries.set(root.scene+0x8000,ixs);
  }
  if(replaceRules.size){
    bank.groups[2]=rules.flatMap(t=>replaceRules.get(t)??[t]);bank.dirty=true;
    chapter.records=chapter.records.flatMap(r=>replaceRows.get(r)??[r]);
    scene.parts=scene.parts.flatMap(p=>replaceParts.get(p)??[p]);
    scene.entries=scene.entries.flatMap(e=>replaceEntries.get(e.id)??[e]).sort((a,b)=>a.id-b.id);
    chapter.refreshTriggers();chapter.edited=true;
  }
  return {covered:replaceRules.size,skipped};
}

/** The scenes of this stage whose victory line is switched off (below). */
export function silentVictories(chapter,stage){
  return new Set(chapter.allRecords().filter(r=>{
    if(r.stage!==stage||!r.invk)return false;
    const rule=chapter.triggers.entries.get(r.invk)?.find(t=>t.group===2);
    return rule?.conditions.some(c=>c.op===0x37&&rule.conditions.some(a=>a.op===0x3c&&a.args[1]===c.args[1]));
  }).map(r=>r.scene));
}

// Suppress the speaking variant by requiring the same actor be down AND alive.
// Its original fallback still processes victory and the other recruits normally.
export function toggleVictoryLine(scene,ids,present){
  const chapter=scene.chapterFile,stage=Number(/_ST_(\d+)/i.exec(scene.fileName)?.[1]);
  const prefix='SCENARIO_'+scene.chapter.prefix.toUpperCase()+'_RECRUIT_'+stage+'_';
  const messages=new Set(chapter.rows.filter(r=>{
    const key=new TextDecoder().decode(r.key);
    return key.startsWith(prefix)&&ids.includes(Number(key.slice(prefix.length).split('_')[0]));
  }).map(r=>r.msg));
  if(!messages.size)return;
  const bank=chapter.invocationBank();
  for(const r of chapter.allRecords().filter(r=>r.stage===stage&&r.invk)){
    const rule=bank.groups[2].find(t=>t.id===r.invk);
    if(rule?.expression?.op!==0x60)continue;
    const part=scene.parts.find(p=>p.entryId===r.scene);
    if(!part)continue;
    const talk=buildTimeline(part).find(s=>s.kind==='talk'&&messages.has(s.msg));
    if(!talk)continue;
    const actor=talk.args[0];
    if(!rule.conditions.some(c=>c.op===0x3c&&c.args[1]===actor))continue;
    const dead=c=>c.op===0x37&&c.args[1]===actor&&c.args[0]===0;
    if(rule.conditions.some(dead)===!present)continue;
    const checks=present?rule.conditions.filter(c=>!dead(c)):[...rule.conditions,{op:0x37,args:[0,actor]}];
    bank.replaceMirrors(rule.id,rule,[{op:0x60,args:[checks.length]},...checks]);
  }
  chapter.refreshTriggers();
}
