import { displayLabel, labelHelp, pspSection } from '../ui/research-label.js';
import { PSP_GROUP } from '../game/legacyfields.js';
import {knownFlag} from '../game/storyflags.js';

const menuNames = [
  'Shared windows','Shared windows','Item icons','Cutscene text boxes','Battle display','Army status','Organize army','Battle preparation','Shop','Warren Report',
  'Data installation','Title','Options','Name entry','World map','Battle results','Network','Birthday','Key layout','Startup logos',
  'Battle action name','Shared battle interface','Battle fortune','Game over','Battle merits','Battle results','Battle results','Battle results','Battle results','Battle results',
  'Battle touch areas','Character creation','Command menu','Command menu','Command menu','Confirmation window','Organize army','Element selection','Gallery','Name entry',
  'Loading icon','Command menu','Mouse cursors','Movie','Name window','Notices','Movie','Class list','Army windows','Unit details',
  'Unit details','Unit list','Save or load','Save or load','Shop upgrades','Credits','Command menu','Command menu','Tarot cards','Developer test',
  'Developer test','Developer test','Developer test','Title background','Warren Report','Warren Report','Turn order','Turn order','Developer test'
];
const layoutFiles=["mn_common", "mn_commonwin", "mn_itemicon", "mn_event", "mn_bt_main", "mn_status", "mn_organize", "mn_at_organize", "mn_shop2", "mn_warrenreport", "mn_datainstall", "mn_title", "mn_option", "mn_input", "mn_world", "mn_bt_result", "mn_network", "mn_birthday", "mn_key_layout", "mn_advertise", "mn_battle_action_header", "mn_bt_common", "mn_bt_fortune", "mn_bt_gameover", "mn_bt_merits", "mn_bt_result_bonus", "mn_bt_result_exp", "mn_bt_result_item", "mn_bt_result_skill", "mn_bt_result_total_exp", "mn_bt_touch_area", "mn_chrmake", "mn_command", "mn_command_menu", "wGmf", "mn_commonwin_confirm", "mn_common_organize", "mn_element", "mn_gallery", "mn_input2", "mn_loading_icon", "mn_main_category_list", "mn_mouse_cursor", "mn_movie", "mn_name_window", "mn_notice", "mn_opmovie", "mn_organize_class_list", "mn_organize_dialogs", "mn_organize_unit_detail", "mn_organize_unit_detail_lists", "mn_organize_unit_list", "mn_save_load", "mn_save_load_progress_icon", "mn_shop_upgrade", "mn_staffroll", "mn_sub_category_list", "mn_sub_command_menu", "mn_tarot", "mn_test_act_command_menu", "mn_test_command_menu", "mn_test_icon_viewer", "mn_test_texture_viewer", "mn_title_bg", "mn_warrenreport_world", "mn_wr_LineCheck", "mn_wt_list", "mn_wt_list_cursor", "test_command_data"];
const flags=Array.from({length:2198},(_,id)=>({id,name:knownFlag(id)})).filter(e=>e.name);
const pages=[
  {base:60000,title:'Story flags',about:'Browse named flags used by scene conditions and report actions. Unidentified flag IDs can still be in use.',rows:flags},
  {base:63000,title:'Menu layouts',about:'Part numbers in menu/menu_layout.dat, grouped here by the screen names found in the archive.',rows:menuNames.map((name,id)=>({name:name+' · '+layoutFiles[id],id}))}
];
export const referenceCategories=pages.map(p=>[p.title,p.base,p.rows.length]);
function node(type,text,cls) {const el=document.createElement(type);el.textContent=text;if(cls)el.className=cls;return el;}
function pageFor(value) {return pages.find(p=>value>=p.base && value<p.base+3000);}
const isPspFlag=row=>row.name.startsWith(PSP_GROUP+' · ');
export function referenceList(host,selected,query,onSelect) {
  const p=pageFor(selected);
  if (!p) return false;
  const words=query.toLowerCase().trim().split(/\s+/);
  const rows=p.rows.filter(r=>words.every(w=>(r.name+' #'+r.id).toLowerCase().includes(w)));
  host.append(node('h3',p.title,'rule-topic'));
  const legacy=rows.filter(isPspFlag);
  const regular=rows.filter(r=>!isPspFlag(r));
  const appendRow=(parent,r)=>{
    const key=p.base+r.id+1;
    const button=node('button','','others-entry data-item rule-entry'+(key===selected?' active':''));
    button.type='button';button.dataset.index=key;
    const name=isPspFlag(r)?r.name.slice(PSP_GROUP.length+3):r.name;
    button.append(node('span',p.base===60000?displayLabel(name):name,'data-name'),node('span','#'+r.id,'picker-id'));
    if (p.base===60000) button.title=labelHelp(r.name);
    button.onclick=()=>onSelect(key);parent.append(button);
  };
  for(const r of regular)appendRow(host,r);
  if(legacy.length){
    if(!regular.length){
      const hint=node('p','Matching PSP flags are hidden in Settings.','muted');
      hint.dataset.pspHiddenMessage='';
      host.append(hint);
    }
    const section=pspSection();
    for(const r of legacy)appendRow(section,r);
    host.append(section);
  }
  if (!rows.length) host.append(node('p','No matching entries.','muted'));
  return true;
}
export function referenceDetail(host,selected) {
  const p=pageFor(selected);if (!p) return false;
  const r=p.rows.find(r=>p.base+r.id+1===selected);
  const title=r?.name??p.title;
  const heading=node('h1',p.base===60000?displayLabel(title):title);
  if(p.base===60000) heading.title=labelHelp(title);
  host.replaceChildren();
  if(r && isPspFlag(r)){
    const section=node('div','');
    section.dataset.pspSection='';
    host.append(section);
    host=section;
  }
  host.append(heading,node('p',r?p.title+' · #'+r.id:p.about));
  if (r) {
    const info=p.base===63000?'Archive part '+r.id+' in menu/menu_layout.dat.':isPspFlag(r)?
      'Stock Reborn does not use this flag. A mod restoring the PSP behavior can read it here.':
      'Use this flag ID in a story condition or a Warren Report read action.';
    host.append(node('p',info));
  }
  return true;
}

