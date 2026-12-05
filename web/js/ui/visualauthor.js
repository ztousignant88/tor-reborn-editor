import {bindingAt,bindVisual,rootOf,visualPath,VISUAL_CALL_LIMIT} from '../game/visualauthor.js';
import {loadSpellEffects} from '../game/spelleffects.js';

function element(tag,text){
  const node=document.createElement(tag);
  if(text!==undefined)node.textContent=text;
  return node;
}
function button(text,click){
  const node=element('button',text); node.type='button'; node.className='ghost'; node.onclick=click; return node;
}
function labeled(text,control){
  const label=element('label',text+' '); label.append(control);return label;
}
function phase(meta,page){
  const names=[];
  if(meta.initialPage===page)names.push('Start');
  meta.cuePages.forEach((p,i)=>{if(p===page)names.push('Cue '+(i+1));});
  if(meta.resultPage===page)names.push('Impact');
  if(meta.finishPage===page)names.push('Finish');
  return names.join(' / ')||'Page '+page;
}
let catalogue;
async function donors(){
  catalogue??=fetch('data/spell-visual-donors.json').then(r=>{if(!r.ok)throw Error('Could not load the stock visual catalog');return r.json();}).catch(err=>{catalogue=null;throw err;});
  return catalogue;
}
const key=b=>b.animation+'/'+b.variant;

export async function openVisualAuthor(editor,host,id,row) {
  const banks=editor.visualBanks, viewer=editor.effectViewer, table=editor.tables.effect;
  const [base,catalog]=await Promise.all([loadSpellEffects(),donors()]);
  if(!host.isConnected)return;
  const title=element('h2','Customize visual'), sourcePicker=element('select'), route=element('select');
  const status=element('p'), usage=element('p'), timeline=element('div'), actions=element('div'), toolbar=element('div');
  status.setAttribute('role','status');
  actions.className=toolbar.className='data-actions';
  const binding=bindingAt(row), choices=new Map(), components=new Map(), own=element('optgroup'), spare=element('optgroup');
  own.label='Spells and abilities'; spare.label='Stock animations with no action binding';
  const pick=(group,b,label)=>{
    const value=key(b);
    if(!choices.has(value)){choices.set(value,b);group.append(new Option(label+' · '+value,value));}
  };
  const named=element('optgroup'); named.label='Project animations';
  for(const records of Object.values(banks.names))for(const entry of Object.values(records))pick(named,entry,entry.name);
  pick(own,binding,(editor.name('effect',id)||'Effect #'+id)+' · current');
  for(let i=0;i<table.count;i++){
    const src=table.row(i), name=editor.name('effect',i)||'Effect #'+i;
    for(const [at,suffix] of [[0x84,''],[0xae,' (alternate)']]){
      const b=bindingAt(src,at);
      if(b.animation>=788)continue;
      pick(own,b,name+suffix);
      if(src[at+3]<128)pick(own,{...b,variant:src[at+3]},name+suffix+' (XL)');
    }
  }
  for(const c of catalog.candidates)pick(spare,c,(c.look||c.key)+' · '+c.key+' sequence '+c.id);
  sourcePicker.append(named,own,spare);sourcePicker.value=key(binding);
  const extra=element('optgroup'); extra.label='Additional sequences in this bank';sourcePicker.append(extra);
  for(const [value,text] of [['matching','Primary and matching alternate'],['primary','Primary only'],['all','All versions, including XL']])route.add(new Option(text,value));
  for(const [k,label] of Object.entries(catalog.components??{}))components.set(k,label);
  for(const [n,m] of base.lib.metas)for(const s of m.schedulers)for(const e of s.events??[])
    if(e.type===13 && base.lib.metas.has(e.args[0])){
      const k=e.args[0]+'/'+e.args[2];if(!components.has(k))components.set(k,'Common '+k);
    }
  const visualName=element('input');visualName.maxLength=80;visualName.value=((editor.name('effect',id)||'Effect '+id)+' custom').slice(0,80);
  toolbar.append(labeled('Source animation',sourcePicker),labeled('Apply to',route),labeled('New visual name',visualName));
  const edits=new Map(), history=[];
  let meta, donor, draft, generation=0, sourceVersion=0, ready=false, compare=false, transport;
  const copy=button('Create from same and assign',()=>commit(true));
  const use=button('Assign source animation',()=>commit(false));
  const original=button('Compare with original',()=>{compare=!compare;original.textContent=compare?'Show draft':'Compare with original';preview();});
  const undo=button('Undo cue edit',()=>{if(!history.length)return;edits.clear();for(const [k,v] of history.pop())edits.set(k,v);draw();preview();});
  actions.append(copy,use,original,undo);
  host.replaceChildren(title,toolbar,usage,timeline,actions,status);
  function modify(track,i,list){
    history.push(structuredClone(edits));
    compare=false;original.textContent='Compare with original';
    if(!edits.has(track))edits.set(track,new Map());
    edits.get(track).set(i,list);draw();preview();
  }
  function draw(){
    timeline.replaceChildren();undo.disabled=!history.length;
    let count=0;
    const pageCalls=new Map();
    for(const s of meta.schedulers){
      const track=s.page+'/'+s.id;
      for(const [i,e] of (s.events??[]).entries()){
        if(e.type!==13)continue;
        const calls=edits.get(track)?.get(i)?.length??1;
        pageCalls.set(s.page,(pageCalls.get(s.page)??0)+calls);
      }
    }
    for(const s of meta.schedulers){
      const track=s.page+'/'+s.id, trackBox=element('div');
      const calls=pageCalls.get(s.page)??0;
      const addButton=(label,click)=>{
        const control=button(label,click);
        control.disabled=calls>=VISUAL_CALL_LIMIT;
        return control;
      };
      for(const [i,e] of (s.events??[]).entries()){
        if(e.type!==13)continue;
        count++;
        const list=edits.get(track)?.get(i)??[{time:e.time,child:e.args[0],selector:e.args[2]}];
        for(const [j,call] of list.entries()){
          const line=element('div');line.className='data-actions';
          const opts=element('select'), t=element('input'); opts.dataset.component='';opts.setAttribute('aria-label','Component');
          t.type='number';t.min='0';t.max=String(Math.max(e.time,s.end-s.start));t.value=String(call.time);t.style.width='6em';
          const value=call.child+'/'+call.selector;
          if(!components.has(value))components.set(value,'Common '+value);
          for(const [v,name] of components)opts.add(new Option(name,v));
          opts.value=value;
          const replace=c=>list.map((v,k)=>k===j?c:v);
          opts.onchange=()=>{const [child,selector]=opts.value.split('/').map(Number);modify(track,i,replace({...call,child,selector}));};
          t.onchange=()=>{if(t.value===''||!t.reportValidity())return;modify(track,i,replace({...call,time:Number(t.value)}));};
          line.append(labeled('Component',opts),labeled('Tick',t),addButton('Duplicate',()=>modify(track,i,[...list.slice(0,j+1),{...call},...list.slice(j+1)])),button('Remove',()=>modify(track,i,list.filter((_,k)=>k!==j))));
          trackBox.append(line);
        }
      }
      const seed=s.events?.findIndex(e=>e.type===13)??-1;
      if(seed>=0){
        const e=s.events[seed], first={time:e.time,child:e.args[0],selector:e.args[2]};
        trackBox.append(addButton('Add component',()=>modify(track,seed,[...(edits.get(track)?.get(seed)??[first]),{...first}])));
        timeline.append(element('h3',phase(meta,s.page)+' · track '+s.id+' · starts at tick '+s.start),
          element('small',`${calls}/${VISUAL_CALL_LIMIT} visual calls on this page`),trackBox);
      }
    }
    if(!count)timeline.append(element('p','This sequence has no child cues. You can copy or assign its complete animation.'));
  }
  async function preview(){
    const seq=++generation;
    ready=false;copy.disabled=use.disabled=true;
    if(!meta)return;
    try{
      status.textContent='Building preview…';
      const local=await banks.draft(donor,edits,table);
      if(seq!==generation||!host.isConnected)return;
      const proposed=bindVisual(row,local.binding,base.indices,route.value);
      const overlay=await banks.bank(compare?undefined:local);
      if(seq!==generation||!host.isConnected)return;
      viewer.bankOverride=overlay;
      if(viewer.plan&&viewer.view)transport={tick:viewer.tick,playing:viewer.playing,camera:{yaw:viewer.view.yaw,pitch:viewer.view.pitch,zoom:viewer.view.zoom,radius:viewer.view.radius,target:[...viewer.view.target],unitsPerPx:viewer.view.unitsPerPx}};
      await viewer.select(id,compare?row:proposed);
      if(seq!==generation||!host.isConnected)return;
      if(viewer.plan&&transport){Object.assign(viewer.view,transport.camera);viewer.tick=Math.min(transport.tick,viewer.duration-1);viewer.playing=transport.playing;viewer.draw();viewer.schedule();}
      draft=local; ready=true;copy.disabled=false;use.disabled=edits.size>0;
      const display=viewer.plan?(compare?'Showing the current spell. ':'Showing the draft. '):'The 3D preview is unavailable. ';
      status.textContent=display+'New animation binding '+key(draft.binding)+'. Save the project after assigning it.';
      if(viewer.plan&&[...viewer.plan.parts.values()].some(p=>p.kind===208))status.textContent+=' Character tints are previewed as a white flash.';
    }catch(error){
      if(seq!==generation||!host.isConnected)return;
      status.textContent=error.message;
      if(!edits.size){
        try{bindVisual(row,donor,base.indices,route.value);ready=true;use.disabled=false;}
        catch{/* The original route error is already visible. */}
      }
    }
  }
  async function select(){
    const seq=++sourceVersion;++generation;ready=false;copy.disabled=use.disabled=true;
    edits.clear();history.length=0;meta=null;timeline.replaceChildren();
    const selection=choices.get(sourcePicker.value);
    try{
      const file=await banks.file(selection.animation);
      if(seq!==sourceVersion||!host.isConnected)return;
      donor=selection;const root=rootOf(base.indices,donor);meta=file.lib.metas.get(root);
      if(!meta)throw Error('This animation does not resolve in the selected project');
      const users=[];
      for(let i=0;i<table.count;i++){
        const action=table.row(i);
        const matches=[0x84,0xae].some(at=>{
          const b=bindingAt(action,at);
          if(visualPath(b.animation)!==file.path)return false;
          return rootOf(base.indices,b)===root || (action[at+3]<128 && rootOf(base.indices,{...b,variant:action[at+3]})===root);
        });
        if(matches)users.push(editor.name('effect',i)||'Effect #'+i);
      }
      usage.textContent=users.length?'Used by '+users.length+' ability '+(users.length===1?'row':'rows')+' in this project, including '+users.slice(0,3).join(', ')+'.':'No spell or ability in this project selects this sequence.';
      usage.title=users.join(', ');
      const bankKey=file.path.endsWith('c_all.efz')?'common':file.path.split('/').pop().slice(0,-4);
      for(const n of file.lib.metas.keys())if(n>(catalog.stockMax[bankKey]??Infinity)){
        // The public binding used to allocate the sequence can also be used to find it again.
        const variant=n-root+donor.variant;
        if(variant>=0&&variant<=255)pick(extra,{animation:donor.animation,variant},'Sequence '+n+' · '+bankKey);
      }
      draw();await preview();
    }catch(err){if(seq===sourceVersion&&host.isConnected)status.textContent=err.message;}
  }
  function commit(makeCopy){
    if(!ready||!host.isConnected||editor.selected!==id||editor.kind.key!=='effect')return;
    try{
      const target=bindVisual(row,makeCopy?draft.binding:donor,base.indices,route.value);
      if(makeCopy)banks.commit(draft,visualName.value);
      row.set(target);++generation;editor.ctx.onChange();editor.renderDetail();
    }catch(err){status.textContent=err.message;}
  }
  sourcePicker.onchange=select;route.onchange=()=>preview();
  await select();
}
