import{AI_WEIGHTS,POSITION_WEIGHTS,POSITION_LABELS,aiEditorTables,readAIProfile,applyAIWeights,applyStatusAIValue,duplicateAIProfile}from'../game/aieditor.js';
import{aiLabels}from'../game/aiprofiles.js';
import{parsePakd,parseXlce,view}from'../lib/pakd.js';
import{touchBattleData}from'../game/battledata.js';
import{STATUS_NAMES}from'../game/aistatusnames.js';
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const hex=n=>'0x'+n.toString(16).toUpperCase().padStart(2,'0');
import { aiCategories, mappedList, mappedDetail } from './rule-tables.js';
import { AI_HEALING_TOPIC, GAME_RULE_CATEGORY, GameRulesEditor } from './gamerules.js';
export class AIEditor{
 constructor(ed){this.ed=ed;this.rules=new GameRulesEditor(ed);}
 first(){return 0;}
 tables(){return aiEditorTables(this.ed.dat);}
 original(entry){return parseXlce(parsePakd(this.ed.original).entries[entry].data);}
 changed(entry,id){const a=this.original(entry),b=parseXlce(this.ed.dat.pakd.entries[entry].data);return id>=a.count||b.row(id).some((n,i)=>n!==a.row(id)[i]);}
 sync(){this.ed.ctx.tables?.()?.updateProjectOptions(this.ed.menuMods);}
 notify(){touchBattleData();this.sync();this.ed.ctx.onChange();const list=this.ed.root.querySelector('#data-list'),top=list?.scrollTop;this.ed.renderList();if(list&&top!==undefined)list.scrollTop=top;}
 navigate(id){return this.ed.openPanel('ai',id);}
 renderList(list,selected,filter,onSelect){
  list.replaceChildren();
  const nav=document.createElement('div');nav.className='ai-subnav';
  for(const[name,id]of[['Overview',0],['Profiles',1],['Status values',1001],[AI_HEALING_TOPIC,GAME_RULE_CATEGORY],...aiCategories]){const b=document.createElement('button');b.className='ghost';b.textContent=name;b.onclick=()=>this.navigate(id);nav.append(b);}list.append(nav);
  if(mappedList(this.ed,list,selected,filter,onSelect))return;
  if(selected>=GAME_RULE_CATEGORY){
    this.rules.renderList(list,selected-GAME_RULE_CATEGORY,filter,id=>onSelect(GAME_RULE_CATEGORY+id),true);
    return;
  }
  const q=filter.trim().toLowerCase(),status=selected>=1000,{profiles,statuses}=this.tables(),labels=aiLabels(profiles,this.ed.menuMods?.value.trapAiProfile);
  for(let id=status?1:0;id<(status?statuses.count:Math.min(profiles.count,256));id++){
   const name=status?STATUS_NAMES[id]||`Status ${id}`:labels[id]?.name||`AI ${id}`;
   if(q&&!`${name} #${id}`.toLowerCase().includes(q))continue;
   const local=(status?1000:1)+id,b=document.createElement('button');b.className=`data-item others-entry ai-profile-entry${selected===local?' active':''}`;b.innerHTML=`<span class="data-name">${esc(name)}${this.changed(status?26:27,id)?' <span class="dirty">●</span>':''}</span><span class="picker-id">#${id}</span>`;b.dataset.index=String(local);b.onclick=()=>onSelect(local);list.append(b);
  }
 }
 renderDetail(detail,local){
  if(mappedDetail(this.ed,detail,local))return;
  if(local===GAME_RULE_CATEGORY){
    detail.innerHTML='<h1>AI healing thresholds</h1><p>Select a rule to edit the HP threshold the AI uses when scoring healing.</p>';
    return;
  }
  if(local>GAME_RULE_CATEGORY){this.rules.renderDetail(detail,local-GAME_RULE_CATEGORY);return;}
  const ed=this.ed,readOnly=()=>!!ed.ctx.readOnly?.(),{profiles,statuses}=this.tables();
  if(local===0){detail.innerHTML=`<div class="data-head"><div><h1>AI editor</h1><p class="muted">Profiles, status priorities and editing limits</p></div></div><div class="ai-editor"><p>AI profiles score the outcomes the game considers. They change priorities; they do not add new actions to the AI’s search.</p><h3>Editable in game data</h3><ul><li><b>${profiles.count} profiles:</b> damage, healing, friendly fire, beneficial statuses and enemy ailments. Duplicate a working profile to keep its other settings.</li><li><b>Status AI values:</b> each status has a shared value used with the profile’s status weight, target HP, hit chance and native status rules.</li><li><b>Positioning and unmapped fields:</b> available under Advanced, with uncertainty labelled.</li><li><b>Battle assignments:</b> choose your profile in Battles → AI behaviour. New profiles become available immediately.</li></ul><div class="data-actions"><button data-profiles>Open AI profiles</button><button data-statuses>Open status values</button></div><h3>AI Plus support scoring</h3><p>A zero weight contributes no points for that outcome. The game scores other effects of the same action separately.</p><p>Reborn’s native status scorer counts the same value as both a gain and a loss, which cancels the score. AI Plus corrects that scoring. The Default buff weight toggle also enables this correction for eligible buffs on the AI’s own side.</p><p>The buff and HP healing defaults use 25 for zero weights after the game runs its AI scripts. Nonzero weights in the active profile keep their values.</p><h3>How to tune status use</h3><p>Duplicate a caster profile, raise Ailments on enemies, and compare it with both damage weights. For support AI, raise Beneficial statuses on allies. Set individual statuses’ AI values separately. A large weight cannot make an unavailable or disallowed action eligible.</p><h3>Needs an executable or runtime mod</h3><ul><li>A new selectable Auto Battle mode and changes to how Auto Battle chooses a profile.</li><li>New action-search rules, target-selection algorithms, pathfinding, or special rules for a new skill.</li><li>Changing the executable’s per-status conditional multipliers and hard-coded special cases.</li></ul><p class="hint">Enemy units and AI-controlled allies use profiles assigned in battle data. Player Auto Battle also uses native profile-selection rules; a new profile here does not add an Auto Battle menu choice. Configure runtime options in Integrated Mods → AI Plus.</p><h3>Related settings</h3><p>Spell and skill permissions, automatic loadouts, available equipment and skill-use conditions can also affect AI choices. The existing spell/item AI Cost fields remain unconfirmed and are not presented here as verified priority controls.</p></div>`;detail.querySelector('[data-profiles]').onclick=()=>this.navigate(8);detail.querySelector('[data-statuses]').onclick=()=>this.navigate(1004);return;}
  const status=local>=1000,id=status?local-1000:local-1;
  if(id<0||id>=(status?statuses.count:profiles.count)){detail.textContent='Select an AI profile or status.';return;}
  const guard=()=>!readOnly()&&id!==0;
  if(status){
   const row=statuses.row(id),name=STATUS_NAMES[id]||`Status ${id}`;
   detail.innerHTML=`<h1>${esc(name)}</h1><p class="muted">Status #${id} · shared AI valuation</p><p class="hint">This is the status’s base AI value, combined with the acting profile’s status weight. It is not the application chance, duration or strength of the status. Changes affect every AI profile evaluating it.</p><fieldset class="others-settings" ${guard()?'':'disabled'}><label class="field"><span class="field-label">Status AI value</span><input data-value type="number" min="0" max="255" step="1" value="${row[112]}" aria-label="Status AI value"></label><p>Classification: <b>${row[11]===1?'Harmful':row[11]===0?'Not flagged harmful':`Unmapped flag ${row[11]}`}</b> (shown for reference).</p><button data-revert class="ghost" ${this.changed(26,id)?'':'disabled'}>Revert status AI value</button><p data-error class="error" role="alert"></p><p class="muted">Valid changes update the open project immediately. Use Save to write them.</p></fieldset>`;
   const input=detail.querySelector('[data-value]');input.oninput=()=>{if(!guard())return;try{const n=input.value.trim()===''?NaN:Number(input.value);if(applyStatusAIValue(ed.dat,id,n))this.notify();input.removeAttribute('aria-invalid');detail.querySelector('[data-error]').textContent='';detail.querySelector('[data-revert]').disabled=!this.changed(26,id);}catch(e){input.setAttribute('aria-invalid','true');detail.querySelector('[data-error]').textContent=e.message;}};
   detail.querySelector('[data-revert]').onclick=()=>{if(!guard())return;applyStatusAIValue(ed.dat,id,this.original(26).row(id)[112]);this.notify();this.renderDetail(detail,local);};return;
  }
  const values=readAIProfile(ed.dat,id),label=aiLabels(profiles,ed.menuMods?.value.trapAiProfile)[id]?.name||`AI ${id}`,known=new Set(AI_WEIGHTS.map(f=>f.offset)),original=this.original(27);
  detail.innerHTML=`<div class="data-head"><div><h1>${esc(label)}</h1><p class="muted">AI profile #${id} · ${id<113?'original profile':'added profile'}</p></div></div><div class="ai-editor"><p class="hint">Changes affect every unit using this profile. These are relative scoring weights, not percentages or guaranteed action choices. Duplicate a profile before tuning it for a separate role.</p>${id===0?'<p>AI number 0 means player-controlled. The inspected think setup falls back to profile 7 when it needs a default; this unused row is shown read-only.</p>':''}<fieldset class="others-settings" ${guard()?'':'disabled'}><div class="ai-editor-grid" data-weights></div><details><summary>Advanced: positioning and unmapped fields</summary><p class="muted">Positioning fields are used by the scorer, but their individual roles are not fully mapped. Other values retain their raw offset labels. Script and patrol numbers are read separately from the action weights.</p><div class="ai-editor-grid" data-advanced></div></details><p data-error class="error" role="alert"></p><div class="data-actions"><button data-copy ${profiles.count>255?'disabled':''}>Duplicate profile</button><button data-revert class="ghost" ${id>=original.count||!this.changed(27,id)?'disabled':''}>Revert profile</button></div><p class="muted">Valid changes update the open project immediately. Use Save to write them. Assign this profile in Battles → AI behaviour. Battle assignments are not changed automatically.</p></fieldset></div>`;
  const add=(offset,label,help,host,defaultToggle)=>{const f=document.createElement('label');f.className='field';f.innerHTML=`<span class="field-label">${esc(label)}</span><input type="number" min="-32768" max="32767" step="1" value="${values[offset/2]}" aria-label="${esc(label)}"><small class="muted">${esc(help)}</small><small class="muted" data-weight-default hidden>AI Plus uses 25 in battle when this weight is zero.</small>`;const input=f.querySelector('input'),fallback=f.querySelector('[data-weight-default]');const showDefault=()=>{fallback.hidden=!(id>0&&defaultToggle&&ed.menuMods?.value[defaultToggle]&&input.valueAsNumber===0);};showDefault();input.oninput=()=>{if(!guard())return;try{const n=input.value.trim()===''?NaN:Number(input.value);if(applyAIWeights(ed.dat,id,[[offset,n]]))this.notify();showDefault();input.removeAttribute('aria-invalid');detail.querySelector('[data-error]').textContent='';detail.querySelector('[data-revert]').disabled=id>=original.count||!this.changed(27,id);}catch(e){input.setAttribute('aria-invalid','true');detail.querySelector('[data-error]').textContent=e.message;}};detail.querySelector(host).append(f);};
  for(const f of AI_WEIGHTS)add(f.offset,f.label,f.help,'[data-weights]',f.defaultToggle);
  for(const [offset,f] of Object.entries(POSITION_LABELS))add(+offset,`${f.label} ${hex(+offset)}`,f.help,'[data-advanced]');
  for(let offset=0;offset<98;offset+=2)if(!known.has(offset)&&!POSITION_LABELS[offset])add(offset,`${POSITION_WEIGHTS.includes(offset)?'Positioning weight':'Unmapped value'} ${hex(offset)}`,offset>=88?'Not copied by the inspected think setup; runtime use unverified.':POSITION_WEIGHTS.includes(offset)?'Positioning-related; exact individual contribution is not yet mapped.':'Raw signed 16-bit value; purpose unconfirmed.','[data-advanced]');
  detail.querySelector('[data-copy]').onclick=()=>{if(!guard())return;try{const copy=duplicateAIProfile(ed,id);this.sync();touchBattleData();ed.ctx.onChange();this.navigate(copy+1);ed.ctx.toast(`Created AI profile #${copy}. Assign it in Battles → AI behaviour.`);}catch(e){detail.querySelector('[data-error]').textContent=e.message;}};
  detail.querySelector('[data-revert]').onclick=()=>{if(!guard()||id>=original.count)return;const r=this.tables().profiles.row(id);r.set(original.row(id));this.notify();this.renderDetail(detail,local);};
 }
}
