import { displayLabel, labelHelp } from '../ui/research-label.js';
import { ACTIVE_SKILL_STATES, TABLE_PAGES, mappedTable, mappedValue, changeMappedRow, recordIds, skillsByActiveState, statusGlyph } from '../game/rule-tables.js';
import { touchBattleData } from '../game/battledata.js';
import { abilityIcon, statusIcon } from '../game/icons.js';
import { itemOptionArt, missingIcon } from '../ui/iconart.js';
import { textureCanvas } from '../ui/texcanvas.js';
import { view } from '../lib/pakd.js';

const FIRST = 40000;
const STRIDE = 1000;
function categoriesFor(section) {
  return TABLE_PAGES.flatMap((page, i) => page.section === section ? [[page.title, FIRST + i * STRIDE]] : []);
}
export const mappedCategories = categoriesFor(undefined);
export const aiCategories = categoriesFor('ai');

function pageFor(selection) {
  if (selection < FIRST) return null;
  const page = TABLE_PAGES[Math.floor((selection-FIRST)/STRIDE)];
  if (!page) return null;
  const local = (selection-FIRST)%STRIDE;
  return { page, id:local-1, base:selection-local };
}
function node(tag,text,css) {
  const el=document.createElement(tag);
  if (text!==undefined) el.textContent=text;
  if (css) el.className=css;
  return el;
}

async function rowArt(ed, kind, id, row, skills) {
  const lang = ed.ctx.lang?.();
  if (kind === 'item') {
    const item = view(row).getUint16(0, true);
    return item ? itemOptionArt(ed.ctx.tables(), item, lang) : null;
  }
  if (kind === 'status') {
    const texture = await statusIcon(statusGlyph(id, row), lang);
    return texture ? textureCanvas(texture, 0.5) : null;
  }
  for (const skill of skills ?? []) {
    const texture = await abilityIcon('skill', skill, ed.ctx.tables(), lang);
    if (texture) return textureCanvas(texture, 0.5);
  }
  const fallback = missingIcon();
  fallback.title = 'No native skill icon is available for this state.';
  return fallback;
}

export function mappedList(ed,list,selection,filter,onSelect) {
  const selected=pageFor(selection);
  if (!selected) return false;
  const {page,id,base}=selected;
  try {
    const table=mappedTable(ed,page);
    const query=filter.trim().toLowerCase();
    let matches=0;
    const names=page.names?.(ed,table);
    const stateSkills = page.art === 'skill-state' ? skillsByActiveState(ed.tables) : null;
    for (const index of recordIds(page,table)) {
      const row=page.ids ? undefined : table.row(index);
      const name=page.name(ed,index,row,names);
      if (query && !name.toLowerCase().includes(query) && query!==String(index) && query!=='#'+index) continue;
      const button=node('button',undefined,'data-item others-entry rule-entry'+(index===id?' active':''));
      button.type='button'; button.dataset.index=String(base+index+1);
      if (page.art) {
        button.classList.add('with-art');
        const art=node('span',undefined,'thumb');
        art.setAttribute('aria-hidden','true');
        button.append(art);
        rowArt(ed,page.art,index,row,stateSkills?.get(index)).then(canvas=>{
          if (canvas && art.isConnected) art.append(canvas);
        }).catch(()=>{});
      }
      button.append(node('span',name,'data-name'),node('span','#'+index,'picker-id'));
      button.onclick=()=>onSelect(base+index+1);
      list.append(button); matches++;
    }
    if (!matches) list.append(node('p','No matching entries.','muted'));
  } catch (error) { list.append(node('p',error.message,'error')); }
  return true;
}

export function mappedDetail(ed,detail,selection) {
  const selected=pageFor(selection);
  if (!selected) return false;
  const {page,id}=selected;
  detail.replaceChildren();
  try {
    const table=mappedTable(ed,page);
    if (id<0 || !recordIds(page,table).includes(id)) {
      detail.append(node('h1',page.title),node('p',page.about),node('p','Select an entry from the list.','muted'));
      return true;
    }
    const row=page.ids ? undefined : table.row(id);
    detail.append(node('h1',page.name(ed,id,row,page.names?.(ed,table))),node('p',page.title+' · #'+id,'muted'),node('p',page.about));
    if (page === ACTIVE_SKILL_STATES) {
      const sources = skillsByActiveState(ed.tables).get(id);
      if (sources?.size) {
        const actions = node('div', undefined, 'data-actions');
        for (const skill of sources) {
          const source = node('button', ed.name('skill', skill) || 'Skill #' + skill, 'ghost');
          source.type = 'button';
          source.onclick = () => ed.openSkill(skill);
          actions.append(source);
        }
        detail.append(node('h2', 'Granted by'), actions);
      }
    }
    if (page.entry === 49 && id >= 50 && ed.menuMods?.value?.levelCap99) {
      detail.append(node('p','Raise player level cap to 99 generates this threshold when you apply the project. Earlier thresholds remain editable.'));
      return true;
    }
    const fields=page.fields(id,row);
    const initial=fields.map(f=>mappedValue(table,id,f));
    const inputs=[];
    const box=node('fieldset',undefined,'others-settings');
    box.disabled=!!ed.ctx.readOnly?.();
    const grid=node('div',undefined,'ai-editor-grid'); box.append(grid);
    for (const [i,f] of fields.entries()) {
      const label=node('label',undefined,'field'); label.append(node('span',displayLabel(f.label),'field-label'));
      label.title=labelHelp(f.label, f.notes);
      const input=node(f.choices ? 'select' : 'input');
      if (f.choices) {
        for (const [key,title] of f.choices) {
          const option=new Option(displayLabel(title),key);
          option.title=labelHelp(title);
          input.add(option);
        }
        if (!f.choices.some(([key])=>key===initial[i])) input.add(new Option('Stored value '+initial[i],initial[i]));
      } else {
        input.type='number'; input.step='1'; input.min=f.min ?? (f.signed ? f.size===2 ? -32768 : -128 : 0); input.max=f.max??(f.size===2?(f.signed?32767:65535):f.signed?127:255);
      }
      input.value=initial[i];
      if (f.choices) {
        const updateHelp=()=>{input.title=[label.title,input.selectedOptions[0]?.title].filter(Boolean).join('\n');};
        input.addEventListener('change',updateHelp);
        updateHelp();
      } else if (label.title) input.title=label.title;
      inputs.push(input); label.append(input); grid.append(label);
    }
    const apply=node('button','Apply row changes'); apply.type='button'; apply.disabled=true;
    const error=node('p','','error'); error.setAttribute('role','alert');
    box.oninput=box.onchange=()=>{apply.disabled=inputs.every((input,i)=>input.value===String(initial[i]));};
    apply.onclick=()=>{
      if(ed.ctx.readOnly?.()) return;
      try {
        const values=inputs.map(input=>input.value.trim()===''?NaN:Number(input.value));
        const changes = [...new Set(fields.map(field => field.row ?? id))].map(index => {
          const resolve = () => mappedTable(ed,page).row(index);
          return {resolve,before:resolve().slice()};
        });
        if(changeMappedRow(ed,page,id,fields,values,initial)) {
          ed.rememberDataBytes(changes.map(change => ({...change,after:change.resolve().slice()})));
          if (page.file!=='menu') touchBattleData();
          ed.ctx.onChange(); const list=ed.root.querySelector('#data-list'), top=list.scrollTop;
          ed.renderList(); list.scrollTop=top;
          mappedDetail(ed,detail,selection);
        }
      } catch(e) { error.textContent=e.message; }
    };
    box.append(apply,error); detail.append(box,node('p','Apply the row changes, then Save the project.','muted'));
  } catch (e) { detail.append(node('p',e.message,'error')); }
  return true;
}

