import {view} from '../lib/pakd.js';

// Battle table 32 uses separate condition codes from the action-skill rules in table 43.
const kinds=[
  [0,'Unspecified (0)'],[1,'Turns taken equal A'],[2,'Turns taken differ from A'],
  [3,'Turns taken divisible by A'],[4,'Turns taken not divisible by A'],[5,'Turns taken below A'],[6,'Turns taken above A'],
  [7,'Turns taken at most A'],[8,'Turns taken at least A'],[100,'Class is A'],[101,'Class differs from A'],
  [200,'Tribe is A'],[201,'Tribe differs from A'],[300,'Unit is a boss'],[301,'Unit is not a boss'],
  [400,'Character is A'],[401,'Character differs from A'],[500,'HP percentage at most A'],[501,'HP percentage at least A'],
  [600,'MP percentage at most A'],[601,'MP percentage at least A'],[700,'Never'],[701,'Always'],
  [800,'Random roll at most A'],[801,'Random roll at least A'],[802,'Random roll at most A (variant)'],[803,'Random roll at least A (variant)'],
  [900,'Remaining units (%) at most A'],[901,'Remaining units (%) at least A'],[902,'At most A remaining units'],[903,'At least A remaining units'],
  [1000,'Script flag A is on'],[1001,'Script flag A is off'],[1200,'Always (1200)'],
  [1500,'Battle flag A is on'],[1501,'Battle flag A is off'],[1600,'At least A reinforcements or summons left (likely)'],
  [1601,'At most A reinforcements or summons left (likely)'],[1700,'Someone is hurt'],[1701,'Everyone is at full HP'],[1800,'Always (1800)'],
];
export const scriptConditions={
  section:'ai', title:'AI battle script conditions',entry:32,width:38,first:0,
  about:'These conditions belong to a battle script. Target checks select a target for forced actions. The two other checks determine when the row runs.',
  name:(_,id,row)=>'Script row '+id+' · phase '+view(row).getInt16(0,true),
  fields:()=>[...[[0x10,'Target'],[0x18,'First check'],[0x20,'Second check']].flatMap(([at,label])=>[
    {at,label:label+' condition',size:2,signed:true,choices:kinds},
    {at:at+2,label:label+' · A',size:2,signed:true},{at:at+4,label:label+' · B',size:2,signed:true}
  ])],
  validate(table,id,values,initial) {
    for (let i=0;i<values.length;i+=3) {
      if (values.slice(i,i+3).every((v,j)=>v===initial[i+j])) continue;
      if ([3,4].includes(values[i]) && values[i+1]<=0) throw new Error('A turn divisor must be positive.');
      if ([1600,1601].includes(values[i]) && values[i+1]<0) throw new Error('A reinforcement or summon count must be zero or greater.');
    }
  },
};

