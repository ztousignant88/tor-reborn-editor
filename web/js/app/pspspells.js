import {loadDat,encodeDat}from '../game/datfile.js';
import {parsePakd,parseXlce,view}from '../lib/pakd.js';
import {planPspSpells,planPspReagents,pspReagentMode,restoredSpellCount,PSP_ICON_PATH,sameBytes,planPspEquipmentEffects,pspEquipmentEffectState}from '../game/pspspells.js';
import {pspSpellArtwork} from '../game/pspspellart.js';
import {attachHelp} from './fieldhelp.js';
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const BATTLE='battle/battle_data_release.dat',MENU='menu/menu_data.dat';
const equipmentRanks = [
 {key:'pspAugmentEquipment', parent:'pspAugmentSkills', label:'Elemental Augment equipment bonuses', prerequisite:'Elemental Augment skills', description:'Restore the original elemental skill ranks on 143 items.'},
 {key:'pspLoreEquipment', parent:'pspLoremasterSkills', label:'Loremaster equipment bonuses', prerequisite:'Loremaster skills', description:'Restore the original creature-family skill ranks on 37 items.'},
];
const actionValues = [
 ['hpPerMp', 'HP Infusion · HP restored per MP spent', 3, 1, 100, 'Uses all current MP and restores this much HP per MP spent, up to the caster’s maximum HP.'],
 ['mpInfusionHpCost', 'MP Infusion · Max HP spent (%)', 25, 0, 99, 'Spends this percentage of maximum HP, rounded down. The caster must survive the cost. Set to 0 to remove the HP cost.'],
 ['mpInfusionMpGain', 'MP Infusion · Max MP restored (%)', 25, 1, 100, 'Restores this percentage of maximum MP, rounded down and capped by missing MP. The caster needs room to recover MP.'],
 ['gluttonyMp', 'Gluttony · MP restored per Jack-o\'-Lantern', 30, 1, 9999, 'Restores up to this much MP after Gluttony consumes a Jack-o\'-Lantern. Recovery is capped by missing MP.'],
 ['sneakAttackBonus', 'Sneak Attack · Rear melee damage bonus (%)', 50, 0, 500, 'Adds this percentage to qualifying melee damage from behind while Sneak Attack is active. A bonus of 50% turns 20 damage into 30.'],
];
export class PspSpells{
 constructor(ed,recipe,equipment={items:[],variants:[]}){this.ed=ed;this.recipe=recipe;this.equipment=equipment;this.pendingIcon=null;this.iconDat=null;this.busy=false;}
 static async load(ed){
  const load = async name => {
   const response = await fetch(`data/mods/${name}.json`);
   if(!response.ok)throw new Error('PSP spell restoration data could not be loaded');
   return response.json();
  };
  const [recipe,equipment] = await Promise.all([load('psp-spells'),load('psp-equipment-effects')]);
  if(ed.menuMods?.info.expandedBattlesSupported){
   const addition = await load('psp-tp-spells');
   const key = patch => `${patch.path}:${patch.entry}:${patch.row}:${patch.offset}`;
   const replaced = new Map(addition.patches.map(patch => [key(patch), patch]));
   recipe.patches = recipe.patches.filter(patch => {
    const replacement = replaced.get(key(patch));
    if (!replacement) return true;
    if (patch.legacy) replacement.legacy = [...(replacement.legacy ?? []), ...patch.legacy];
    return false;
   }).concat(addition.patches);
   recipe.spells = recipe.spells.concat(addition.spells).sort((a,b)=>a.id-b.id);
   recipe.icons = recipe.icons.concat(addition.icons);
  }
  const spells = new Set([...recipe.spells.map(spell => spell.id),...equipment.variants.map(variant => variant.effectId)]);
  equipment.items = equipment.items.filter(entry => spells.has(entry.effectId));
  return new PspSpells(ed,recipe,equipment);
 }
 get count(){return restoredSpellCount(this.recipe,this.ed.dat);}
 /** True while a battle-data row still holds an earlier recipe's bytes (e.g. Brimstone before it got its own spell group). */
 get outdated(){
  const entries=parsePakd(this.ed.dat.pack).entries,hex=s=>Uint8Array.from(s.match(/../g),b=>parseInt(b,16));
  return this.recipe.patches.some(p=>{
   if(p.path!==BATTLE||!p.legacy?.length||!entries[p.entry])return false;
   const row=parseXlce(entries[p.entry].data).row(p.row),current=row.subarray(p.offset,p.offset+p.before.length/2);
   return !sameBytes(current,hex(p.after))&&p.legacy.some(s=>sameBytes(current,hex(s)));
  });
 }
 get enabled(){const t=parseXlce(parsePakd(this.ed.dat.pack).entries[16].data);return !this.outdated&&this.count===this.recipe.spells.length&&this.recipe.spells.every(s=>view(t.row(s.id)).getUint16(8,true)>0)&&view(t.row(169)).getUint16(8,true)===this.recipe.petriburst.mp&&this.aiReady&&!!this.ed.menuMods?.value.pspSpellRuntime;}
 get aiReady(){const t=parseXlce(parsePakd(this.ed.dat.pack).entries[16].data);return (this.recipe.aiEligibility?.spellIds??[]).every(id=>t.row(id)[0x24]===0);}
 get dirty(){
  const mods=this.ed.menuMods;
  const saved=mods && JSON.parse(mods.original);
  return !!this.pendingIcon || ['pspActionSkills','pspResourceSkills','pspSupportSkills','pspResistSkills','pspLoremasterSkills','pspAugmentSkills',...equipmentRanks.map(option=>option.key)].some(key=>!!mods?.value[key]!==!!saved?.[key]) ||
   [...actionValues,...(mods?.saved?.pspRankedGroups??[]).flatMap(g=>g.fields)].some(([key,,defaultValue])=>(mods?.value.pspActionValues?.[key]??defaultValue)!==(saved?.pspActionValues?.[key]??defaultValue));
 }
 saveFiles(){return this.pendingIcon?[this.pendingIcon]:[];}
 saved(){this.pendingIcon=null;this.iconDat=null;this.iconBaseline=null;}
 async setEnabled(enable, withEquipment=false){
  const ed=this.ed;
  if(!ed.menuMods?.info.project||ed.menuMods.saved?.error)throw new Error('Open a writable project to configure PSP spell restoration.');
  const paths=[...new Set(this.recipe.patches.map(p=>p.path))],dats=new Map(await Promise.all(paths.map(async path=>[path,path===BATTLE?ed.dat:path===MENU?ed.menu:ed.entryEdits.get(path)?.dat??await loadDat(path)])));
  this.iconDat??=await loadDat(PSP_ICON_PATH);this.iconBaseline??=this.iconDat.pack.slice();dats.set(PSP_ICON_PATH,this.iconDat);
  const waive = pspReagentMode(this.recipe, ed.dat) === 'waived';
  const recipe = await pspSpellArtwork(this.recipe,this.iconDat.pack,async path=>{
    const response=await fetch(path);
    if(!response.ok)throw new Error('Missing spell illustration: '+path);
    return new Uint8Array(await response.arrayBuffer());
  });
  const states=await PspSpells.plan(recipe,dats,enable,waive,this.equipment);
  if (withEquipment) {
   // Validate the casts against the staged spells before committing either operation.
   let battle=states.find(state=>state.path===BATTLE);
   if(!battle){
    battle={path:BATTLE,dat:ed.dat,before:ed.dat.pack.slice(),after:ed.dat.pack};
    states.push(battle);
   }
   battle.after=planPspEquipmentEffects(battle.after,this.equipment,true);
  }
  const icon=states.find(s=>s.path===PSP_ICON_PATH);let pending=this.pendingIcon;
  if(icon)pending=sameBytes(icon.after,this.iconBaseline)?null:{path:PSP_ICON_PATH,bytes:await encodeDat(icon.after,this.iconDat.entryName),originalSize:this.iconDat.originalSize,dat:this.iconDat};
  for(const s of states)if(!sameBytes(s.dat.pack,s.before))throw new Error('Game data changed while preparing the restoration. Try again.');
  for(const s of states){
   if(s.path===PSP_ICON_PATH){s.dat.pack=s.after;continue;}
   if(s.path!==BATTLE&&s.path!==MENU&&!ed.entryEdits.has(s.path))ed.entryEdits.set(s.path,{dat:s.dat,original:s.before});
   s.dat.pack.set(s.after);
   if(s.path!==BATTLE&&s.path!==MENU&&sameBytes(s.dat.pack,ed.entryEdits.get(s.path).original))ed.entryEdits.delete(s.path);
  }
  ed.menuMods.value.pspSpellRuntime=enable;
  if (!enable) {
   ed.menuMods.value.pspSupportSkills=false;
   ed.menuMods.value.pspResistSkills=false;
  }
  this.pendingIcon=pending;return states.length;
 }
 /** Plan the restoration. Rows with the user's own edits are listed and the user chooses: keep them or use the PSP values. */
 static async plan(recipe,dats,enable,waive,equipment){
  try{return await planPspSpells(recipe,dats,enable,waive,equipment);}
  catch(error){
   const rows=error.pspConflicts;if(!rows)throw error;
   const list=rows.slice(0,12).map(r=>`  ${r}`).join('\n')+(rows.length>12?`\n  …and ${rows.length-12} more`:'');
   const what=enable?'turn on':'turn off';
   if(confirm(`${rows.length} PSP Restoration row${rows.length===1?' has':'s have'} your own edits:\n${list}\n\nOK: keep your edits and ${what} PSP Restoration for everything else.\nCancel: more choices.`))
    return planPspSpells(recipe,dats,enable,waive,equipment,'keep');
   if(confirm(`Replace your edits in ${rows.length===1?'that row':`those ${rows.length} rows`} with the ${enable?'PSP':'original game'} values?\n\nOK: replace them.\nCancel: change nothing.`))
    return planPspSpells(recipe,dats,enable,waive,equipment,'overwrite');
   throw new Error('PSP Restoration was left unchanged.');
  }
 }
 async setEquipment(key,enable){
  const values=this.ed.menuMods.value;
  const option=equipmentRanks.find(item=>item.key===key);
  if(option){
   if(enable && !values[option.parent]){
    if(!confirm(`Enable ${option.prerequisite} so this equipment can grant its rank bonuses?`))return false;
    values[option.parent]=true;
   }
   values[key]=enable;
  }else if(key==='spells'){
   if(enable && !this.enabled){
    if(!confirm('Enable PSP spell restoration so equipment can cast the restored spells?'))return false;
    await this.setEnabled(true,true);
   }else{
    this.ed.dat.pack.set(planPspEquipmentEffects(this.ed.dat.pack,this.equipment,enable));
   }
  }else{
   throw new Error('Unknown PSP equipment option.');
  }
  return true;
 }
 spellDescription(spell){
  const ed = this.ed;
  const key = ed.textKeys('effect',spell.id)?.help;
  const stockKey = `EFFECTTEXT_LC_EFFECT_${String(spell.id).padStart(3,'0')}_HELP`;
  const resolvedKey = key && key !== 'EFFECTTEXT_LC_EFFECT_000_HELP' ? key : stockKey;
  return (spell.description && resolvedKey === stockKey
   ? ed.renames.get(resolvedKey) || spell.description
   : ed.editText(resolvedKey))?.trim();
 }
 render(detail,onChange){
  const rankedGroups=this.ed.menuMods?.saved?.pspRankedGroups??[];
  const openGroups = new Set([...detail.querySelectorAll('details[data-ranked-options][open]')]
   .map(section => section.dataset.rankedOptions));
  const ed=this.ed,count=this.count,early=this.recipe.spells.filter(s=>s.firstShop);
  const needsProject = !ed.menuMods?.info.project;
  const blocked = ed.menuMods?.saved?.error || (ed.ctx.readOnly?.() ? 'Restart the editor in editing mode to change this mod.' :
   needsProject ? 'Create or load a project to enable PSP spell restoration.' : '');
  const disabled = this.busy || !!blocked;
  const ready = count === this.recipe.spells.length;
  const enabled = this.enabled;
  const needsUpdate = !enabled && (this.outdated || ready || !!ed.menuMods?.value.pspSpellRuntime);
  const reagentMode = ready ? pspReagentMode(this.recipe, ed.dat) : 'original';
  const equipment = pspEquipmentEffectState(ed.dat.pack,this.equipment);
  const equipmentTotal = this.equipment.items.length;
  const equipmentEnabled = equipment.count === equipmentTotal - equipment.occupied && equipment.count > 0;
  detail.innerHTML=`<div class="data-head"><div><h1>PSP spell restoration</h1><div class="meta">Integrated mod · ${count} / ${this.recipe.spells.length} restored spells present</div><p>Reintroduces the supported cut PSP spells into normal progression with their original caster classes, learning levels, MP and reagent costs, spellbook prices and town-specific shop tiers.</p><p class="hint">Enable, then use the main Save button. Changes are saved with the open project; Apply project installs them for the next launch. The spell lists and artwork refresh on save. Recognised old zero-MP / Warrior spell-test data is migrated back to normal costs and caster permissions when enabled. If restoring or removing spells conflicts with custom edits, you can keep your edits, replace them, or cancel.</p><div class="data-actions"><label class="menu-mod-option"><input type="checkbox" data-psp-spells ${enabled?'checked':''} ${disabled?'disabled':''}><span><b>Enable PSP spells</b></span></label></div>${needsUpdate?'<p class="hint">Turn on PSP spells to update this project’s earlier restoration.</p>':''}<p><label><input type="checkbox" data-waive-reagents ${reagentMode==='waived'?'checked':''} ${disabled||!ready?'disabled':''}> Cast restored spells without reagents</label></p><p class="hint">${ready?'MP costs still apply. Original spell descriptions may still mention reagents.':'Enable PSP spell restoration to change reagent costs.'}</p><p data-psp-status role="status"></p></div></div><div class="mod-details"><h3>Available at the first shop tier</h3><p>These ${early.length} original PSP spellbooks appear from shop tier 1, including Almorica. Buying a book still requires a caster with the listed class access and learning level to equip it.</p><table><thead><tr><th>Spell</th><th>MP</th><th>Goth</th><th>Example caster access</th></tr></thead><tbody>${early.map(s=>`<tr data-psp-spell="${s.id}"><td>${esc(s.name)}</td><td>${s.mp}</td><td>${s.gold}</td><td>${s.classes.filter(c=>[3,4,5,15,16,17,53,55].includes(c.id)).map(c=>`${esc(c.name)} ${c.level}`).join(', ')||'Original special caster permissions'}</td></tr>`).join('')}</tbody></table><h3>Known limits</h3><p class="hint warn">Battle behavior is still experimental. Detect still requires its removed native operation. This mod adds no TP system. Dominate stays on its original carrier using a native carried-item drop slot, preserving all four existing ordinary drops. Phantom Pain returns to its original matched Lich carrier with Reborn's encounter scaling. These two adapted drops still need an in-game check; no replacement shop source is added. AI Plus handles the separate native status-spell AI problem.</p><details><summary>All restored spells and PSP costs</summary><table><thead><tr><th>Spell</th><th>MP</th><th>Goth</th><th>Acquisition</th></tr></thead><tbody>${this.recipe.spells.map(s=>`<tr data-psp-spell="${s.id}"><td>${esc(s.name)}</td><td>${s.mp}</td><td>${s.gold??'—'}</td><td>${s.enemyOnly?'Enemy-only':s.shops?'Original town / shop tiers':'Original drops; see limits above'}</td></tr>`).join('')}</tbody></table></details></div>`;
  if (blocked) {
   const hint = document.createElement('p');
   hint.className = 'hint warn';
   hint.textContent = blocked;
   detail.querySelector('.data-actions').before(hint);
  }
  const spells = new Map(this.recipe.spells.map(spell => [spell.id, spell]));
  for (const row of detail.querySelectorAll('[data-psp-spell]')) {
   const description = this.spellDescription(spells.get(Number(row.dataset.pspSpell)));
   if (description) attachHelp(row, description);
  }
  const steam = !!ed.menuMods?.info.expandedBattlesSupported;
  const actionSkills = !!ed.menuMods?.value.pspActionSkills;
  const resourceSkills = !!ed.menuMods?.value.pspResourceSkills;
  const supportOn = !!ed.menuMods?.value.pspSupportSkills;
  const resistOn = !!ed.menuMods?.value.pspResistSkills;
  const pspEnabled = !!ed.menuMods?.value.pspSpellRuntime;
  detail.querySelector('.mod-details').insertAdjacentHTML('beforeend', `
   ${steam?'':'<p class="hint">Brimstone and Drain Power require Steam 1.0.8.0.</p>'}
   <section class="psp-equipment" aria-labelledby="psp-equipment-heading">
   <h3 id="psp-equipment-heading">PSP equipment</h3>
   <label class="menu-mod-option"><input type="checkbox" data-psp-equipment="spells" ${equipmentEnabled?'checked':''} ${disabled?'disabled':''}>
    <span><b>Equipment spells</b><small>Restore the original spells and charges on compatible items. ${equipment.count} of ${equipmentTotal} restored${equipment.occupied?` · ${equipment.occupied} with custom values`:''}.</small></span></label>
   ${equipmentRanks.map(option=>`<label class="menu-mod-option"><input type="checkbox" data-psp-equipment="${option.key}"
    ${ed.menuMods?.value[option.key]?'checked':''} ${disabled||!steam?'disabled':''}>
    <span><b>${option.label}</b><small>${option.description} ${steam?'':'Requires Steam 1.0.8.0.'}</small></span></label>`).join('')}
   <details><summary>Equipment spells and charges</summary><table><thead><tr><th>Equipment</th><th>Spell</th><th>Charges</th></tr></thead>
   <tbody>${this.equipment.items.map(entry=>`<tr><td>${esc(entry.item)}</td><td>${esc(entry.spell)}</td><td>${entry.charges}</td></tr>`).join('')}</tbody></table></details>
   <p data-equipment-status role="status"></p></section>
   <h3>Experimental</h3>
   <p><label><input type="checkbox" data-action-skills ${actionSkills&&resourceSkills?'checked':''}
    ${disabled||!steam?'disabled':''}> Restore PSP action skills</label></p>
   <p>Adds Sneak Attack, Eyes of Heaven, Gluttony, Jack-o'-Lantern, Barricade, Squash, HP Infusion, and MP Infusion to Spells &amp; Abilities.</p>
   ${actionSkills!==resourceSkills?'<p class="hint">This project uses one of the two earlier sets. Select the checkbox to enable the full set.</p>':''}
   <p class="hint">${steam?'Assign abilities manually. Save to refresh the editor, then Apply project to use them in game.':'Requires Steam 1.0.8.0.'}</p>
   <h4>Action skill values</h4>
   ${actionValues.map(([key,label,defaultValue,min,max])=>`<p><label>${label}
    <input type="number" data-psp-value="${key}" value="${ed.menuMods?.value.pspActionValues?.[key]??defaultValue}"
    min="${min}" max="${max}" step="1" required ${disabled||!steam?'disabled':''}></label></p>`).join('')}
   ${rankedGroups.map(group=>`<section class="psp-ranked-family" aria-labelledby="${group.key}-heading">
   <h3 id="${group.key}-heading">${esc(group.title)}</h3>
   <label class="menu-mod-option"><input type="checkbox" data-ranked-group="${group.key}"
    ${ed.menuMods.value[group.key]?'checked':''} ${disabled||!steam?'disabled':''}><span><b>Restore ${esc(group.title)}</b>
    <small>${esc(group.description)}</small></span></label>
   <details data-ranked-options="${group.key}" ${openGroups.has(group.key)?'open':''}><summary>Bonuses, rank caps and enemy ranks</summary>
   ${group.fields.map(([key,label,defaultValue,min,max])=>min===0&&max===1?`<p><label><input type="checkbox" data-psp-value="${key}"
    ${(ed.menuMods.value.pspActionValues?.[key]??defaultValue)?'checked':''} ${disabled||!steam?'disabled':''}> ${esc(label)}</label></p>`:`<p><label>${esc(label)}
    <input type="number" data-psp-value="${key}" value="${ed.menuMods.value.pspActionValues?.[key]??defaultValue}"
    min="${min}" max="${max}" step="1" required ${disabled||!steam?'disabled':''}></label></p>`).join('')}
   </details></section>`).join('')}
   <h3>Resist skills</h3>
   <label class="menu-mod-option"><input type="checkbox" data-resist-skills ${resistOn?'checked':''}
    ${disabled||!steam||(!pspEnabled&&!resistOn)?'disabled':''}>
    <span><b>Restore all Resist skills</b><small>Restores Resist Bind, Resist Shackle and Resist Venom and lets eligible units learn all Resist skills at level-up. ${!steam?'Requires Steam 1.0.8.0.':!pspEnabled?'Enable PSP spells first.':'Save and apply to use them in game.'}</small></span></label>
   <h3>PSP support skills (beta)</h3>
   <p><label><input type="checkbox" data-support-skills ${supportOn?'checked':''}
    ${disabled||!steam||(!ed.menuMods?.value.pspSpellRuntime&&!supportOn)?'disabled':''}> Restore PSP support skills</label></p>
   <p>Adds Foolproof, Venomproof, Knockback I–IV, Channeling I–IV and Absorb MP I–II as learnable passive skills, with their own icons.</p>
   <p class="hint">${!steam?'Requires Steam 1.0.8.0.':ed.menuMods?.value.pspSpellRuntime?'Knockback, Channeling and Absorb MP use class-specific learn levels. Eligible units learn them when they level up. Save and apply to use them in game.':'Enable PSP spell restoration first: these skills use its statuses and loader hooks.'}</p>`);
  for (const toggle of detail.querySelectorAll('[data-ranked-group]')) {
   toggle.onchange = () => {
    const parent = toggle.dataset.rankedGroup;
    ed.menuMods.value[parent] = toggle.checked;
    if(!toggle.checked){
     const option=equipmentRanks.find(item=>item.parent===parent);
     if(option)ed.menuMods.value[option.key]=false;
    }
    onChange();
   };
  }
  const resist = detail.querySelector('[data-resist-skills]');
  resist.onchange = () => {
   ed.menuMods.value.pspResistSkills = resist.checked;
   onChange();
   ed.ctx.setStatus('Use Save to update the Resist skills.');
  };
  const support = detail.querySelector('[data-support-skills]');
  support.onchange = () => {
   ed.menuMods.value.pspSupportSkills = support.checked;
   onChange();
   ed.ctx.setStatus('Use Save to update the PSP support skills.');
  };
  for(const toggle of detail.querySelectorAll('[data-psp-equipment]')){
   const key=toggle.dataset.pspEquipment, isSpell=key==='spells';
   const previous=isSpell?equipmentEnabled:!!ed.menuMods?.value[key];
   const mixed=isSpell && equipment.count>0 && !equipmentEnabled;
   toggle.indeterminate=mixed;
   toggle.onchange=async()=>{
    if(disabled||this.busy||ed.ctx.readOnly?.()||(!isSpell&&!steam))return;
    const controls=[...detail.querySelectorAll('input:not(:disabled), button:not(:disabled)')];
    const enable=toggle.checked, status=detail.querySelector('[data-equipment-status]');
    this.busy=true;
    for(const control of controls)control.disabled=true;
    let changed=false;
    try{
     changed=await this.setEquipment(key,enable);
    }catch(error){
     status.textContent=error.message;
    }finally{
     this.busy=false;
     for(const control of controls)control.disabled=false;
     if(!changed){toggle.checked=previous;toggle.indeterminate=mixed;}
    }
    if(changed){onChange();ed.ctx.setStatus('Use Save to keep the PSP equipment changes.');}
   };
  }
  const experimental = detail.querySelector('[data-action-skills]');
  experimental.indeterminate = actionSkills !== resourceSkills;
  experimental.onchange = () => {
   ed.menuMods.value.pspActionSkills = experimental.checked;
   ed.menuMods.value.pspResourceSkills = experimental.checked;
   onChange();
   ed.ctx.setStatus('Use Save to update the PSP skills.');
  };
  for (const [key,,defaultValue,,,explanation] of [...actionValues,...rankedGroups.flatMap(g=>g.fields)]) {
   const field = detail.querySelector(`[data-psp-value="${key}"]`);
   const toggle = field.type === 'checkbox';
   const help = toggle ? `${explanation} Default ${defaultValue ? 'on' : 'off'}.` : `${explanation} Default ${defaultValue}${key.startsWith('mpInfusion')||key==='sneakAttackBonus'?'%':''}.`;
   attachHelp(field.closest('label'), help);
   attachHelp(field, help);
   field.onchange = () => {
    if (toggle) {
     ed.menuMods.value.pspActionValues = {...ed.menuMods.value.pspActionValues,[key]:field.checked ? 1 : 0};
     onChange();
     ed.ctx.setStatus('Use Save to keep the PSP skill values.');
     return;
    }
    if (!field.checkValidity()) {
     field.reportValidity();
     field.value = ed.menuMods.value.pspActionValues?.[key] ?? defaultValue;
     return;
    }
    ed.menuMods.value.pspActionValues = {...ed.menuMods.value.pspActionValues,[key]:field.valueAsNumber};
    onChange();
    ed.ctx.setStatus('Use Save to keep the PSP skill values.');
   };
  }
  const reagents = detail.querySelector('[data-waive-reagents]');
  reagents.indeterminate = reagentMode === 'mixed';
  reagents.onchange = () => {
   if (this.busy || ed.ctx.readOnly?.() || !ready) return;
   const waive = reagents.checked;
   try {
    const staged = planPspReagents(this.recipe, ed.dat, waive);
    ed.dat.pack.set(staged);
    onChange();
    ed.ctx.setStatus(waive ? 'PSP reagent costs waived. Use Save.' : 'Original PSP reagent costs restored. Use Save.');
   } catch (error) {
    reagents.checked = reagentMode === 'waived';
    reagents.indeterminate = reagentMode === 'mixed';
    detail.querySelector('[data-psp-status]').textContent = error.message;
   }
  };
  const spellToggle = detail.querySelector('[data-psp-spells]');
  spellToggle.indeterminate = needsUpdate;
  spellToggle.onchange = async () => {
   if (this.busy || disabled || ed.ctx.readOnly?.()) return;
   const enable = spellToggle.checked;
   const status = detail.querySelector('[data-psp-status]');
   const controls = [...detail.querySelectorAll('input:not(:disabled), button:not(:disabled)')];
   this.busy = true;
   status.textContent = enable ? 'Enabling PSP spells…' : 'Disabling PSP spells…';
   for (const control of controls) control.disabled = true;
   let files;
   try {
    files = await this.setEnabled(enable);
   } catch (error) {
    spellToggle.checked = enabled;
    spellToggle.indeterminate = needsUpdate;
    status.textContent = error.message;
    return;
   } finally {
    this.busy = false;
    for (const control of controls) control.disabled = false;
   }
   if (enable) ed.menuMods?.recommendPreparation();
   onChange();
   ed.ctx.setStatus(`${enable?'Enabled':'Disabled'} PSP spell restoration in ${files} files. Use Save.`);
  };
 }
}
