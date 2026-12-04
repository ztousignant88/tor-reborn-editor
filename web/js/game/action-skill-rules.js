import { parseXlce, view } from '../lib/pakd.js';
import { STATUS_NAMES } from './aistatusnames.js';

const planned = ['Melee weapon','Non-melee weapon','Ranged weapon except fusil','Fusil','Spell or ability (4)','Spell or ability (5)','Elemental spell','Song','Song using process 18','Ninjutsu','Special skill','Special using process 64','Katana','Magic school from Air to Necromancy'];
const tests = [[-1,'No condition'],[0,'User HP % at least A'],[1,'User HP % at most A'],[2,'User MP % at least A'],[3,'User MP % at most A'],[4,'Always'],[6,'Planned MP cost at least A'],[8,'User lacks status A'],[9,'User has status A'],[10,'Every A turns'],[11,'User has taken at least A turns'],[12,'User has taken at most A turns'],[21,'At least B allies have status A'],[22,'At most B allies have status A'],[23,'Average allied HP % at least A'],[24,'Average allied HP % at most A'],[25,'At least A living allies'],[26,'At most A living allies'],[46,'At least A living allies in area'],[47,'At most A living allies in area'],[51,'At least A living enemies in area'],[52,'At most A living enemies in area'],[92,'Planned action leaves target alive'],[98,'Random roll at least A (0–99)'],[99,'Random roll at most A (0–99)']];
export const skillRulePage = {
  section:'ai', title:'AI action-skill rules', entry:43, width:28, first:1,
  about:'The AI checks rows in order for an action skill and takes the first matching row. Each row requires all its conditions. Skills listed together share this rule.',
  names(ed, rules) {
    const skills=parseXlce(ed.dat.pakd.entries[25].data), owners=new Map();
    for (let skill=1;skill<skills.count;skill++) {
      const row=skills.row(skill);
      if (row[2]!==2) continue;
      const start=view(row).getUint16(0x50,true);
      if (!start) continue;
      for (let id=start;id<Math.min(rules.count,start+32);id++) {
        const names=owners.get(id) ?? [];
        names.push(ed.name('skill',skill)); owners.set(id,names);
        if (rules.row(id)[0]) break;
      }
    }
    return owners;
  },
  name(ed,id,row,names) { return names?.get(id)?.filter(Boolean).join(' / ') || 'Action-skill rule '+id; },
  fields() {
    const fields=[{at:1,label:'Timing (Likely)',choices:[[0,'Before acting'],[1,'After acting']]},
      {at:2,label:'Planned action',signed:true,choices:[[-1,'Any action'],...planned.map((name,id)=>[id,name])]}];
    for(let slot=0;slot<4;slot++) {
      const at=4+slot*6, label='Condition '+(slot+1);
      fields.push({at,label,signed:true,choices:tests}, {at:at+2,label:label+' · A',size:2,signed:true},
        {at:at+4,label:label+' · B',size:2,signed:true});
    }
    return fields;
  },
  validate(table,id,values,initial) {
    for(let i=2;i<values.length;i+=3) {
      if(values.slice(i,i+3).every((n,j)=>n===initial[i+j])) continue;
      const [type,a,b]=values.slice(i,i+3);
      if(!tests.some(([key])=>key===type)) throw new Error('Choose a mapped condition before editing its parameters.');
      if(type===10 && a<=0) throw new Error('The turn interval must be positive.');
      if([0,1,2,3,23,24,98,99].includes(type) && (a<0 || a>(type>=98?99:100))) throw new Error('Check the percentage or random-roll threshold.');
      if([8,9,21,22].includes(type) && !(a in STATUS_NAMES)) throw new Error('Choose a valid status number for A.');
      if([21,22].includes(type) && b<0) throw new Error('The number of allies cannot be negative.');
    }
  },
};

