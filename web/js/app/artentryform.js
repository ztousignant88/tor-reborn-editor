import { createPicker } from '../ui/picker.js';
import { abilityArt, itemArt } from '../ui/iconart.js';
import { rgbaCanvas } from '../ui/texcanvas.js';
import { canCreateFrom, newEntryArtPlan } from '../game/artnewentry.js';
import { weaponArtProfile, weaponSheetPNG } from '../game/artweapon.js';
import { sampleAction } from '../game/sceneanimations.js';
import { parseXlce } from '../lib/pakd.js';

const choices = {
  'new-ability': [['effect','Spell'],['skill','Skill']],
  'new-equipment': [['commodity','Item'],['armament','Equipment']],
};
const sources = {effect:'spell',skill:'skill',commodity:'commodity',armament:'arms'};

export function entryArtForm(importer,host) {
  const tables = importer.viewer.ctx.tables();
  const lang = () => importer.viewer.ctx.lang?.() ?? 'en-us';
  host.innerHTML = `<div class="art-import-fields">
    <label>Entry type<select data-entry-kind></select></label>
    <label>Copy game rules from<span data-entry-donor></span></label>
    <label>Name<input data-entry-name maxlength="80" required></label>
    <label>Description<textarea data-entry-description maxlength="1000" rows="3" required></textarea></label>
    <label>Icon<select data-entry-icon-source><option value="base">Copy the base icon</option><option value="png">Import my own icon</option></select></label>
    <label data-entry-upload-icon hidden>64 × 64 icon PNG<input data-entry-icon type="file" accept="image/png,.png"></label>
    </div>
    <label data-entry-book-row class="check"><input data-entry-book type="checkbox" checked> Create a spellbook for the new spell</label>
    <p data-entry-rule class="hint"></p>
    <section data-weapon-options hidden>
      <div class="art-import-fields">
        <label>Battle sprite<select data-weapon-source><option value="base">Copy the base sprite and animation</option><option value="png">Import my own animated weapon sheet</option></select></label>
        <label data-weapon-png-row hidden>Weapon sheet PNG<input data-weapon-png type="file" accept="image/png,.png"></label>
        <label data-weapon-colour-row hidden>Sprite PNG colours<select data-sprite-colour-mode>
          <option value="indexed">Keep native indexed colour slots</option><option value="remap">Convert to the base weapon palette</option>
        </select></label>
      </div>
      <p data-weapon-size class="hint"></p>
      <button data-weapon-export type="button">Export base weapon sheet</button>
    </section>
    <button data-build type="button">Build and preview</button>`;
  const $ = selector=>host.querySelector(selector);
  const type = $('[data-entry-kind]'), icon = $('[data-entry-icon-source]');
  const weapon = $('[data-weapon-source]'), weaponOptions = $('[data-weapon-options]');
  let profile = null;
  for (const [value,label] of choices[importer.mode]) type.add(new Option(label,value));
  const syncWeapon = () => {
    $('[data-weapon-png-row]').hidden = weapon.value!=='png';
    $('[data-weapon-colour-row]').hidden = weapon.value!=='png';
  };
  const syncDonor = () => {
    profile = null;
    weaponOptions.hidden = true;
    const selected = importer.entryArtSelection;
    if (selected?.kind === 'armament' && selected.donor !== null) {
      try {
        profile = weaponArtProfile(tables.dat.pakd,tables.tables.armament.row(selected.donor));
      } catch(error) {
        importer.status(error.message,true);
      }
    }
    if (profile) {
      weaponOptions.hidden = false;
      const {width,height} = profile.sheet;
      $('[data-weapon-size]').textContent = `${width} × ${height}. Use the exported layout to keep the native frame positions and hand anchors.`;
    }
    syncWeapon();
  };
  const list = () => {
    const kind=type.value, current=tables.tables[kind];
    const spellCount=kind==='effect' ? parseXlce(tables.dat.pakd.entries[51].data).count : Infinity;
    const items=(tables.lists[sources[kind]] ?? []).flatMap(entry=>{
      const id=kind==='commodity' ? entry.id-1000 : entry.id;
      if (id<1 || id>=current.count || id>=spellCount || !canCreateFrom(kind,current.row(id),tables.tables.effect) || !entry.name) return [];
      const art=()=>kind==='armament'||kind==='commodity' ?
        itemArt(kind,current.row(id),lang()) : abilityArt(kind,id,tables,lang());
      return [{id,name:entry.name,art}];
    });
    const choose = item => { importer.entryArtSelection={kind,donor:item?.id??null,donorName:item?.name??''}; };
    choose(items[0]);
    $('[data-entry-donor]').replaceChildren(createPicker({
      options:items,value:items[0]?.id??0,emptyLabel:'Choose a base',allowRaw:false,
      onChange:value=>{choose(items.find(entry=>entry.id===Number(value)));importer.invalidate();syncDonor();},
    }));
    $('[data-entry-book-row]').hidden=kind!=='effect';
    $('[data-entry-rule]').textContent=kind==='skill' ?
      'Choose a skill with a table-driven effect. The workflow copies its class permissions and gives the linked effect its own entry.' :
      kind==='effect' ? 'Copies spell rules, class access, and existing cast visuals. Custom visuals can be edited after creation in Spells & Abilities.' :
      'Copies item rules, equipment requirements, and any effects. Equipment with a held sprite can preview its native attack.';
    $('[data-build]').disabled=!items.length;
    syncDonor();
  };
  type.onchange=()=>{importer.invalidate();list();};
  icon.onchange=()=>{importer.invalidate();$('[data-entry-upload-icon]').hidden=icon.value!=='png';};
  weapon.onchange=()=>{importer.invalidate();syncWeapon();};
  for (const field of host.querySelectorAll('input,textarea,[data-sprite-colour-mode]')) {
    field.addEventListener(field.matches('input[type=file],input[type=checkbox],select')?'change':'input',()=>importer.invalidate());
  }
  $('[data-weapon-export]').onclick=async()=>{
    if (!profile) return;
    try {
      const url=URL.createObjectURL(new Blob([await weaponSheetPNG(profile)],{type:'image/png'}));
      const link=document.createElement('a');
      link.href=url;
      link.download=`weapon-${importer.entryArtSelection.donor}-sheet.png`;
      link.click();
      setTimeout(()=>URL.revokeObjectURL(url),30000);
    } catch(error) {
      importer.status(error.message,true);
    }
  };
  $('[data-build]').onclick=()=>importer.build();
  list();
  importer.status('Choose a base entry, enter the in-game text, then build a preview.');
}

async function readPNG(field,limit) {
  const file=field.files[0];
  if (!file) throw new Error('Choose a PNG for the selected artwork option.');
  if (file.size>limit*1024*1024) throw new Error(`The PNG exceeds ${limit} MB.`);
  return new Uint8Array(await file.arrayBuffer());
}

export async function buildEntryFromForm(importer,info) {
  const $=selector=>importer.$(selector);
  const {kind,donor,donorName}=importer.entryArtSelection;
  if (!donor) throw new Error('Choose a populated base entry.');
  const iconPNG=$('[data-entry-icon-source]').value==='png' ? await readPNG($('[data-entry-icon]'),2) : null;
  const weaponPNG=!$('[data-weapon-options]').hidden && $('[data-weapon-source]').value==='png' ?
    await readPNG($('[data-weapon-png]'),32) : null;
  return newEntryArtPlan({
    kind,donor,donorName,iconPNG,weaponPNG,book:kind==='effect'&&$('[data-entry-book]').checked,
    name:$('[data-entry-name]').value,description:$('[data-entry-description]').value,
    known:info.customIcons,colourMode:$('[data-sprite-colour-mode]').value,
    bodyPalette:importer.viewer.ctx.tables().palette(0),
  },{progress:message=>importer.status(message)});
}

export function renderWeaponMotion(importer,motion) {
  const box=document.createElement('details');
  box.dataset.characterMotion='';
  box.open=true;
  box.innerHTML=`<summary>Review weapon animation</summary><div class="art-import-fields">
    <label>Facing<select aria-label="Weapon preview facing"></select></label>
    <label class="check"><input type="checkbox" data-play checked> Play</label>
    <button type="button" data-step>Next pose</button>
    </div><div class="art-motion-pair"><div><b>Base weapon</b><br><canvas></canvas></div>
    <div><b>New weapon</b><br><canvas></canvas></div></div><p class="hint" data-motion-label></p>`;
  const facing=box.querySelector('select'), play=box.querySelector('[data-play]');
  motion.directions.forEach((supported,i)=>{
    if (supported) facing.add(new Option('Direction '+(i+1),i));
  });
  const label=box.querySelector('[data-motion-label]');
  label.textContent=motion.label+' · Native weapon and body motion';
  importer.$('[data-options]').append(box);
  const resources=[motion.before,motion.after], previews=[...box.querySelectorAll('canvas')];
  for (const canvas of previews) { canvas.width=320; canvas.height=240; }
  let tick=0, previous=performance.now();
  const draw=()=>{
    const direction=Number(facing.value);
    for (const [i,resource] of resources.entries()) {
      const g=previews[i].getContext('2d');
      g.clearRect(0,0,320,240);
      const length=resource.definition.slots[direction].length;
      const state=sampleAction(resource.definition,direction,tick%Math.max(1,length));
      const frame=state&&!state.hidden&&resource.rgbaFrames[state.frame];
      if (!frame) continue;
      const image=frame.canvas??=rgbaCanvas(frame.width,frame.height,frame.rgba);
      g.imageSmoothingEnabled=false;
      g.drawImage(image,Math.round(160-2*frame.width*frame.pivotX),Math.round(190-2*frame.height*(1-frame.pivot)),
        2*frame.width,2*frame.height);
    }
  };
  facing.onchange=()=>{tick=0;draw();};
  box.querySelector('[data-step]').onclick=()=>{
    play.checked=false;
    const track=motion.after.definition.slots[Number(facing.value)];
    tick=track.commands.find(command=>command.tick>tick%Math.max(1,track.length) && command.op===0)?.tick??0;
    draw();
  };
  const loop=now=>{
    if (!importer.dialog.open || !box.isConnected) return;
    if (play.checked) tick+=(now-previous)*.06;
    previous=now;
    if (box.open) draw();
    importer.motionRAF=requestAnimationFrame(loop);
  };
  draw();
  importer.motionRAF=requestAnimationFrame(loop);
}
