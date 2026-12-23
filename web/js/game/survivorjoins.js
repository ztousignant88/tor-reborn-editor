import {authoredSceneFloor} from './chapter.js';
import {view,parseXlce} from '../lib/pakd.js';
import {appendRow} from './unitcopies.js';
import {recruitmentRow,recruitTemplateId} from './recruitment.js';
import {endsBattle} from './battleendings.js';

// Never replace an embedded donor another story step may already recruit.
export function survivorDonor(table, unit, levelLimit) {
  const row = recruitmentRow(unit, {level:unit[8] || 1, levelLimit});
  row[0x94] = 0; // permanent recruits start under player control
  row[0x19] = 0; // use this sheet even for characters who also have an army entry
  const template = recruitTemplateId(row), entries = parseXlce(table);
  for (let i = 0; i < entries.count; i++) {
    if (recruitTemplateId(entries.row(i)) === template) {
      return {table:appendRow(table,row), type:3, character:entries.count+1};
    }
  }
  return {table:appendRow(table,row), type:2, character:template};
}

// Chapter 4, stage 326, scene 21154 uses two mode-4 branch rows. One
// takes the story-chain HP >= 1 result and the other takes its complement.
export function addSurvivorJoin(chapter, scope, name, donor, scriptResources) {
  if (!scope.ends.length) throw new Error(scope.reason || 'Choose a battle with a recorded victory ending.');
  const bank=chapter.invocationBank(),invk=Math.max(bank.nextId(),authoredSceneFloor(chapter.chapter?.prefix));
  let free = Math.max(invk, ...chapter.allRecords().flatMap(r=>[r.scene,r.nextScene]))+1;
  if(scriptResources){
    // Each offer gets a script and its paired resource index. Scene archives
    // can also contain unrelated high-numbered rosters and cast resources.
    const count=scope.ends.length;
    while(free+3*count<=0x8000 && scope.ends.some((_,i)=>{
      const id=free+3*i+1;return scriptResources.has(id)||scriptResources.has(0x8000+id);
    }))free++;
    if(free+3*count>0x8000)throw new Error('The chapter has no free scene numbers for recruitment dialogue.');
  }
  if (free+scope.ends.length*3 > 65535) throw new Error('The chapter has no free scene numbers for recruitment.');
  const targets = scope.ends.map(r=>chapter.records[r.i]), now = chapter.allRecords();
  if (scope.ends.some(r=>!now[r.i] || (!scope.beforeContinuation && !endsBattle(chapter,now[r.i],now)))) throw new Error('The battle ending changed. Select it again.');
  const joins = [];
  bank.add(invk,0,[{op:0x60,args:[1]},{op:0x3c,args:[1,name]}]);
  for (const original of targets) {
    const gate = free++, join = free++, resume = free++;
    const step = (id,next,transition=0) => {
      const row = original.slice(), v = view(row);
      row.fill(0,4,0x10); row.fill(0,0x16,0x25);
      v.setUint16(4,id,true); v.setUint16(10,next,true); row[0x24]=transition;
      return row;
    };
    const branch = (alive,next) => {
      const row = step(gate,next);
      row[0x16]=Number(alive); row[0x19]=4; view(row).setUint16(0x1a,invk,true);
      return row;
    };
    const offer = step(join,resume), v = view(offer);
    offer[0x1f]=donor.type; v.setUint16(0x20,donor.file,true); v.setUint16(0x22,donor.character,true);
    const tail = step(resume,view(original).getUint16(10,true),original[0x24]);
    chapter.records.push(branch(true,join),branch(false,resume),offer,tail);
    // The original completes all its tasks first. Both outcomes rejoin before
    // the original map transition, so adding another survivor stays linear.
    view(original).setUint16(10,gate,true); original[0x24]=0;
    chapter.addedScenes.add(join); joins.push(join);
  }
  chapter.edited=true; chapter.refreshTriggers();
  return joins;
}

export function survivorBranches(chapter, records) {
  const result = new Map();
  for (const r of records) {
    const row = chapter.records[r.i];
    if (row[0x19]!==4 || row[0x16]!==1) continue;
    const rule = chapter.triggers.entries.get(view(row).getUint16(0x1a,true))?.find(t=>t.group===0);
    const check = rule?.conditions[0];
    if (rule?.conditions.length===1 && check.op===0x3c && check.args[0]===1) result.set(r.nextScene,check.args[1]);
  }
  return result;
}

// Recognize the editor's entire gate / offer / resume structure on reopen.
// A stock branch may also check HP, so an HP condition alone is insufficient.
export function placedJoin(chapter,record,name,file) {
  // A victory step can carry another battle number than its battle, or none.
  const scope = chapter.allRecords().filter(r=>r.stage===record.stage);
  const branches = survivorBranches(chapter,scope), ids = [];
  let first;
  for(const offer of scope) {
    if(branches.get(offer.scene)!==name || ![2,3].includes(offer.menuType) || offer.menuP1!==file) continue;
    const siblings = scope.filter(r=>r.scene===offer.scene-1);
    if(siblings.length!==2 || offer.nextScene!==offer.scene+1) continue;
    const [yes,no] = siblings;
    const a=chapter.records[yes.i], b=chapter.records[no.i];
    if(yes.nextScene!==offer.scene || no.nextScene!==offer.nextScene || b[0x16]!==0 ||
       b[0x19]!==4 || view(a).getUint16(0x1a,true)!==view(b).getUint16(0x1a,true)) continue;
    if(first && (first.menuType!==offer.menuType || first.menuP2!==offer.menuP2)) continue;
    first=offer; ids.push(offer.scene);
  }
  return first ? {ids,file,type:first.menuType,character:first.menuP2} : null;
}
