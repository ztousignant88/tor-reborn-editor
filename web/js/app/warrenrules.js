import { displayLabel, labelHelp } from '../ui/research-label.js';
import { flagLabel, flagOptions } from '../game/storyflags.js';
import{view}from'../lib/pakd.js';
import{createPicker}from'../ui/picker.js';
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const ops=['equals','does not equal','less than','at most','greater than','at least'];
const clone=c=>({op:c.op,args:[...c.args]});
export function reportRulesPanel(owner,host,section,entry){
 const ed=owner.ed,model=owner.rules,rule=model.rule(section.id,entry);if(!rule)return;
 const heading=document.createElement('h2');heading.textContent='Unlock conditions & read actions';host.append(heading);
 const hint=document.createElement('p');hint.className='hint';hint.textContent='Visibility checks decide whether the report can appear. Read actions change story flags when the entry is opened. Existing text, list membership and chapter events are separate.';host.append(hint);
 const refresh=()=>{ed.ctx.onChange();owner.renderDetail(ed.root.querySelector('#data-detail'),section.id*2000+entry.id);};
 const disabled=ed.ctx.readOnly?.();
 const options=flagOptions(model).map(o=>({...o,name:displayLabel(o.name),help:labelHelp(o.name)}));
 function chooseFlag(container, labelSelector, args) {
   const input=container.querySelector('[data-flag]'), label=container.querySelector(labelSelector);
   const picker=createPicker({options,value:args[0],help:'Select a named flag or enter its numeric ID.',onChange:id=>{
     args[0]=Number(id); input.value=id;
     explain();
   }});
   picker.setAttribute('aria-label',input.getAttribute('aria-label')+' by name');
   function explain() {
     const id=Number(input.value);
     label.title=labelHelp(flagLabel(id));
     label.textContent=displayLabel(flagLabel(id))+([1922,2090].includes(id)?'. Stock Reborn does not use this flag. A mod can supply the level-scaling behavior.':'');
   }
   input.oninput=()=>{args[0]=Number(input.value);picker.setValue(args[0]);explain();};
   input.parentElement.after(picker); explain();
 }
 for(const[tindex,trigger]of rule.triggers.entries()){
  const card=document.createElement('fieldset');card.className='warren-rule';card.disabled=!!disabled;host.append(card);
  const conditions=trigger.conditions.map(clone),expression=clone(trigger.expression),simple=expression.op===0x60;
  card.innerHTML=`<legend>Visibility rule ${rule.triggers.length>1?tindex+1:''}</legend><p class="muted">${section.id===1?`People group ${rule.id>>4} · variant ${rule.id&15} · `:''}Rule ${rule.id}. ${simple?'All checks must pass.':`Original combined expression 0x${expression.op.toString(16)} is preserved.`}</p><div data-checks></div><div class="data-actions">${simple?'<button type="button" data-add-flag>Add flag check</button><button type="button" data-add-unit>Add character check</button>':''}<button type="button" data-apply>Apply unlock conditions</button></div><p data-error class="error" role="alert"></p>`;
  const checks=card.querySelector('[data-checks]');
  const draw=()=>{checks.replaceChildren();conditions.forEach((c,i)=>{
   const row=document.createElement('div');row.className='warren-check';checks.append(row);
   row.innerHTML=`<label>Check ${i+1}<select data-type aria-label="Report check ${i+1} type"><option value="48" ${c.op===0x30?'selected':''}>Global flag</option><option value="83" ${c.op===0x53?'selected':''}>Character in army</option>${![0x30,0x53].includes(c.op)?`<option value="${c.op}" selected>Original check 0x${c.op.toString(16)}</option>`:''}</select></label><div data-fields></div>${simple&&conditions.length>1?'<button class="ghost" type="button" data-remove>Remove check</button>':''}`;
   const fields=row.querySelector('[data-fields]');
   if(c.op===0x30){fields.innerHTML=`<label>Flag ID<input type="number" min="1" max="65535" value="${c.args[0]}" data-flag aria-label="Report check ${i+1} flag"></label><span class="muted" data-flag-label>${esc(displayLabel(flagLabel(c.args[0])))} · GF${c.args[0].toString(16).padStart(4,'0')}</span><label>Comparison<select data-op aria-label="Report check ${i+1} comparison">${ops.map((o,n)=>`<option value="${n}" ${n===c.args[1]?'selected':''}>${o}</option>`).join('')}</select></label><label>Value<input type="number" min="0" max="255" value="${c.args[2]}" data-value aria-label="Report check ${i+1} value"></label>`;
    chooseFlag(fields,'[data-flag-label]',c.args);fields.querySelector('[data-op]').onchange=e=>c.args[1]=Number(e.target.value);fields.querySelector('[data-value]').oninput=e=>c.args[2]=Number(e.target.value);
   }else if(c.op===0x53){fields.innerHTML=`<label>Requirement<select data-presence aria-label="Report check ${i+1} army requirement"><option value="0" ${c.args[0]===0?'selected':''}>Must be in army</option><option value="1" ${c.args[0]===1?'selected':''}>Must be absent</option></select></label><div data-character></div>`;fields.querySelector('[data-presence]').onchange=e=>c.args[0]=Number(e.target.value);const picker=createPicker({options:ed.ctx.tables()?.buildLists().unitName??[],value:c.args[1],onChange:n=>c.args[1]=Number(n)});picker.setAttribute('aria-label',`Report check ${i+1} character`);fields.querySelector('[data-character]').append(picker);
   }else{fields.textContent=`Original operands: ${c.args.join(', ')} (preserved)`;row.querySelector('[data-type]').disabled=true;}
   row.querySelector('[data-type]').onchange=e=>{c.op=Number(e.target.value);c.args=c.op===0x53?[0,1]:[0x47e,5,1];draw();};
   const remove=row.querySelector('[data-remove]');if(remove)remove.onclick=()=>{conditions.splice(i,1);draw();};
  });};draw();
  if(simple){card.querySelector('[data-add-flag]').onclick=()=>{conditions.push({op:0x30,args:[0x47e,5,1]});draw();};card.querySelector('[data-add-unit]').onclick=()=>{conditions.push({op:0x53,args:[0,1]});draw();};}
  card.querySelector('[data-apply]').onclick=()=>{if(disabled)return;try{if(simple)expression.args=[conditions.length];model.setRule(rule,tindex,expression,conditions);refresh();}catch(e){card.querySelector('[data-error]').textContent=e.message;}};
 }
 if(!rule.readActions){const p=document.createElement('p');p.className='muted';p.textContent='This People view has no mapped editable read-action link. Use its visibility checks to link an existing biography to a character or story flag.';host.append(p);return;}
 const actions=model.actions(rule).map(c=>c.op===1||c.op===0x28?{op:c.op,args:[view(c.args).getUint16(0,true),c.args[2]]}:{...c}),card=document.createElement('fieldset');card.className='warren-rule';card.disabled=!!disabled;host.append(card);
 card.innerHTML='<legend>When this entry is read</legend><p class="hint">These actions can run again when the entry is opened again. Setting a flag is repeatable; a chapter event can watch it and perform a one-time scene or recruitment.</p><div data-actions></div><div class="data-actions"><button type="button" data-add-action>Add story flag action</button><button type="button" data-apply-actions>Apply read actions</button></div><p data-action-error class="error" role="alert"></p>';
 const drawActions=()=>{const list=card.querySelector('[data-actions]');list.replaceChildren();if(!actions.length){const p=document.createElement('p');p.className='muted';p.textContent='No read actions.';list.append(p);}actions.forEach((c,i)=>{const row=document.createElement('div');row.className='warren-check';list.append(row);if(c.op!==1&&c.op!==0x28){row.textContent=`Existing action 0x${c.op.toString(16)} is preserved.`;return;}row.innerHTML=`<label>Action<select data-mode aria-label="Read action ${i+1} mode"><option value="1" ${c.op===1?'selected':''}>Set global flag</option><option value="40" ${c.op===0x28?'selected':''}>Raise flag to at least</option></select></label><label>Flag ID<input type="number" min="1" max="65535" value="${c.args[0]}" data-flag aria-label="Read action ${i+1} flag"></label><span class="muted" data-label>${esc(displayLabel(flagLabel(c.args[0])))}</span><label>Value<input type="number" min="0" max="255" value="${c.args[1]}" data-value aria-label="Read action ${i+1} value"></label><button type="button" class="ghost" data-remove>Remove action</button>`;row.querySelector('[data-mode]').onchange=e=>c.op=Number(e.target.value);chooseFlag(row,'[data-label]',c.args);row.querySelector('[data-value]').oninput=e=>c.args[1]=Number(e.target.value);row.querySelector('[data-remove]').onclick=()=>{actions.splice(i,1);drawActions();};});};drawActions();
 card.querySelector('[data-add-action]').onclick=()=>{actions.push({op:1,args:[0x3ad,1]});drawActions();};card.querySelector('[data-apply-actions]').onclick=()=>{if(disabled)return;try{model.setActions(rule,actions);refresh();}catch(e){card.querySelector('[data-action-error]').textContent=e.message;}};
}
