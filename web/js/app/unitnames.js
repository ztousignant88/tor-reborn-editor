// Battle_data entry 28 has six 256-key blocks. Only the first is fixed.
// The contiguous unused tail before #223 is blank in all eight stock languages.
export const NAME_CATEGORY = 7500;
export const nameKey = id => 'UNITNAME' + (id >> 8) + '_LC_UNITNAME_' + String(id).padStart(4,'0') + '_TEXT';
const custom = id => id >= 155 && id <= 222;
// Dialogue speaker rows Apply adds for these names (backend/character_names.py):
// their own character-name numbers belong to unrelated people.
export const unitSpeaker = id => custom(id) ? id + 107 : null;
export const speakerUnitName = speaker => custom(speaker - 107) ? speaker - 107 : null;
const groups = ['Custom names','Fixed names','Random set 1','Random set 2','Random set 3','Random set 4','Random set 5'];
const ids = group => Array.from({length:group===0?68:256}, (_,i)=>group===0?155+i:256*(group-1)+i)
  .filter(id=>id && (group!==1 || !custom(id)));
function references(ed) {
  const used = new Map();
  for(const doc of ed.ctx.battles()) for(const {row} of doc.units){
    const id = row[0] | row[1]<<8;
    if(id) used.set(id,(used.get(id)||0)+1);
  }
  return used;
}
export function validName(raw){
  const text = raw.trim().normalize('NFC');
  if(!text || /[\p{Cc}\p{Cs}\uF8FF{}]/u.test(text)) throw Error('Enter a plain name without braces or control codes.');
  if([...text].length>20 || new TextEncoder().encode(text).length>31)
    throw Error('Keep the name within 20 characters and 31 UTF-8 bytes.');
  return text;
}
function write(ed,id,text,history){
  if(ed.ctx.readOnly()) throw Error('This project is read-only.');
  const key=nameKey(id), tables=ed.ctx.tables(), original=tables.texts.get(key);
  const before=ed.renames.get(key), added=ed.newKeys.has(key);
  if(!ed.localize.has(key)) ed.newKeys.add(key);
  ed.rename(key,text);
  tables.invalidateLists();
  const after=ed.renames.get(key);
  if(history && before!==after){
    ed.rememberDataEdit(redo=>{
      if(ed.renames.get(key)!==(redo?before:after))return false;
      if(!redo && original===undefined && references(ed).has(id))return false;
      const next=redo?after:before, display=redo?text:original;
      if(next===undefined)ed.renames.delete(key);else ed.renames.set(key,next);
      if(redo?!ed.localize.has(key):added)ed.newKeys.add(key);else ed.newKeys.delete(key);
      const t=ed.ctx.tables();
      if(display===undefined)t.texts.delete(key);else t.texts.set(key,display);
      t.invalidateLists();
      return true;
    });
    ed.ctx.onChange();
  }
}
/** A custom name slot that already holds this exact text, so one character keeps one name. */
export function findBattleName(ed,raw){
  const text=validName(raw);
  return ids(0).find(n=>ed.editText(nameKey(n))===text) ?? null;
}
export function createBattleName(ed,raw){
  const text=validName(raw), used=references(ed);
  const id=ids(0).find(n=>!ed.localize.has(nameKey(n)) && !ed.renames.has(nameKey(n)) && !used.has(n));
  if(!id)throw Error('All custom names are allocated. Choose an existing name or edit one under Others → Unit names.');
  // The name stays in the library if a battle assignment is undone.
  write(ed,id,text,false);
  return id;
}
export function nameList(ed,list,selected,onSelect){
  groups.forEach((label,i)=>{
    const b=document.createElement('button');
    b.className='data-item'+(selected===i?' active':'');
    b.dataset.index=NAME_CATEGORY+i;
    b.textContent=label;
    b.onclick=()=>onSelect(NAME_CATEGORY+i);
    list.append(b);
  });
}
export function nameDetail(ed,detail,group,onChange){
  const used=references(ed), read=id=>ed.editText(nameKey(id));
  const entries=ids(group).filter(id=>!group || read(id)!=null);
  const free=entries.filter(id=>read(id)==null&&!used.has(id)).length;
  detail.innerHTML='<div class="data-head"><div><h1>Unit names</h1><p class="muted"></p></div></div>'+
    '<p class="hint"></p><label class="inline"><input type="checkbox" class="all-langs"> Apply existing text edits to every language (editor-wide)</label><label class="field"><span>Find a name or number</span><input type="search" data-find></label>'+
    '<p role="alert" class="error"></p><div data-rows></div>';
  detail.querySelector('.muted').textContent=groups[group]+' · '+(group?entries.length+' names':free+' of 68 slots free');
  detail.querySelector('.hint').textContent=(group===0?'Fill a free slot to add a choice to Battles → Identity → Unit name. New names are saved in every language. ':
    group===1?'These names are shared with story characters. Changes affect every use of the same text key. ':
    'Units with Unit name 0 and Random name set '+(group-1)+' draw from this pool. Replace entries to change the selection. ')+
    'Edits to existing names follow the editor’s language setting. Use Save to write changes.';
  const all=detail.querySelector('.all-langs');
  all.checked=ed.allLanguages;
  all.disabled=ed.ctx.readOnly();
  all.onchange=()=>{ed.allLanguages=all.checked;};
  const rows=detail.querySelector('[data-rows]'), find=detail.querySelector('[data-find]'), error=detail.querySelector('[role=alert]');
  const filter=()=>{
    const q=find.value.trim().toLowerCase().replace(/^#/,'');
    for(const row of rows.children)row.hidden=!row.dataset.search.includes(q);
  };
  find.oninput=filter;
  for(const id of entries){
    const name=read(id)??'', row=document.createElement('div');
    row.dataset.search=id+' '+name.toLowerCase();
    row.innerHTML='<div class="data-actions"><span style="min-width:5em"></span><input type="text" style="flex:1;min-width:6em"><button type="button">Set</button><small class="muted"></small></div>';
    row.querySelector('span').textContent='#'+id+(ed.renames.has(nameKey(id))?' ●':'');
    const input=row.querySelector('input'), set=row.querySelector('button');
    input.setAttribute('aria-label','Name #'+id);
    input.placeholder=used.has(id)?'Referenced slot':'Free slot';
    input.value=name;
    if(group<2)row.querySelector('small').textContent=(used.get(id)||0)+' battle rows';
    input.disabled=ed.ctx.readOnly();
    input.oninput=()=>{set.disabled=input.disabled||input.value===name;};
    input.oninput();
    input.onkeydown=e=>{if(e.key==='Enter'&&!e.isComposing){e.preventDefault();set.click();}};
    set.onclick=()=>{
      try{
        if(group===1 && !confirm('Change this shared name everywhere it is used?'))return;
        const q=find.value, y=detail.scrollTop;
        write(ed,id,validName(input.value),true);
        onChange();
        const next=detail.querySelector('[data-find]');
        if(next){next.value=q;next.oninput();detail.scrollTop=y;}
      }catch(e){error.textContent=e.message;error.scrollIntoView({block:'nearest'});}
    };
    rows.append(row);
  }
}
