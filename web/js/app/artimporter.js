import {PORTRAIT_SIZE_HELP}from '../ui/portraithelp.js';
import {newCharacterPlan,CHARACTER_TYPES}from '../game/artnewcharacter.js';
import {characterProfile,characterImportPlan}from '../game/artcharacterimport.js';
import {packageImportPlan}from '../game/artpackageimport.js';
import {actorNames}from '../game/unitsprites.js';
import {artFiles}from '../game/artassets.js';
import {appearanceImportPlan,indexedImportPlan,stageArtImport}from '../game/artimport.js';
import {artPixels}from '../ui/artpixels.js';
import {canImportTexture,textureImportPlan}from '../game/artcolour.js';
import {spriteHelperPlan}from '../game/arthelpers.js';
import {actionImages,sampleAction}from '../game/sceneanimations.js';
import {BODY_ACTION_NAMES}from '../game/battleactions.js';
import {rgbaCanvas}from '../ui/texcanvas.js';
import {isPortraitAsset,portraitFitNote}from '../game/artportraitfit.js';
import {ICON_BANKS,iconArchivePath,newIconPlan}from '../game/customicons.js';
const fitOptions=`${PORTRAIT_SIZE_HELP}<label>Oversized portraits<select data-portrait-fit aria-label="Oversized portrait adjustment"><option value="off">Keep original detail; ask if too large</option><option value="detail">Reduce fine detail if needed</option><option value="shrink">Shrink inside canvas if needed</option></select></label><p class="hint">Only portraits above the game’s 160 KiB compressed limit are adjusted. The preview shows the supplied PNG beside the adjusted rebuilt image. Source PNGs and native canvas dimensions stay unchanged.</p>`;
const spriteColourOptions=`<label>Sprite PNG colours<select data-sprite-colour-mode aria-label="Sprite PNG colour mode"><option value="indexed">Keep native indexed colour slots</option><option value="remap">Convert to the native palette and preview</option></select></label>`;
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const entryModes=['new-ability','new-equipment'];
const stem=p=>p.split('/').pop().replace(/\.dat$/i,'').replace(/\d\d$/,'');
export class ArtImporter{
 constructor(viewer){this.viewer=viewer;this.busy=false;this.plan=null;this.dialog=document.createElement('dialog');this.dialog.className='art-import-dialog';this.dialog.setAttribute('aria-labelledby','art-import-title');document.body.append(this.dialog);
  this.dialog.addEventListener('close',()=>this.stopMotion());this.dialog.addEventListener('keydown',e=>{if(e.key!=='Escape')e.stopPropagation();});this.dialog.addEventListener('cancel',e=>{if(this.busy)e.preventDefault();});}
 $(s){return this.dialog.querySelector(s);}
 async open(mode){if(this.busy)return;this.stopMotion();this.characterGeneration=(this.characterGeneration??0)+1;this.plan=null;this.mode=mode;this.colour=mode==='png'&&this.viewer.selected?.kind==='texture';
  this.dialog.innerHTML=`<header class="art-heading"><div><h2 id="art-import-title">${mode==='new-ability'?'Create skill or spell':mode==='new-equipment'?'Create item or equipment':mode==='new-class'?'Create new class':mode==='new-icon'?'Add a new icon':mode==='new-character'?'Create an independent character':mode==='character'?'Import a character':mode==='batch'?'Generate character helpers':mode==='package'?'Import an art package':mode==='appearance'?'Import an existing appearance':mode==='helper'?'Build artwork from a sprite':this.colour?'Import portrait / icon PNG':'Import indexed sprite PNG'}</h2><p>${entryModes.includes(mode)?'Copy a base entry and preview your artwork before saving':mode==='new-class'?'Preview and save a new class to your project':mode==='new-icon'?'Preview, then add the icon to your project':'Preview → rebuild → save as a new project'}</p></div><button data-close>Close</button></header><div class="art-import-content"><div data-options></div><p data-status role="status"></p><div data-compare class="art-compare"></div><div data-summary></div><section data-save hidden><label>New project name<input data-name aria-label="Art import project name" maxlength="60" value="${mode==='new-ability'?'Art - New ability':mode==='new-equipment'?'Art - New equipment':mode==='new-class'?'Art - New class':mode==='new-icon'?'Art - Custom icons':mode==='new-character'?'Art - New character':mode==='character'?'Art - Character import':mode==='batch'?'Art - Character helpers':mode==='package'?'Art - Package import':mode==='appearance'?'Art - Warrior Pumpkin test':mode==='helper'?'Art - Generated menu art':this.colour?'Art - Image import':'Art - Sprite import'}"></label><p class="hint">Creates a separate project. It does not change the game or switch the currently open project. Use Files → Load project, then Apply project to the game when ready.</p><button data-stage>Save import project</button></section></div>`;
  this.$('[data-close]').onclick=()=>this.dialog.close();this.$('[data-stage]').onclick=()=>this.save();this.dialog.showModal();
  const options=this.$('[data-options]');
  if(mode==='new-icon'){
   const selected = this.viewer.$('[data-category]').value;
   const choices = Object.entries(ICON_BANKS).map(([id, bank]) =>
    `<option value="${id}" ${bank.category===selected?'selected':''}>${bank.label}</option>`).join('');
   options.innerHTML=`<div class="art-import-fields"><label>Icon type<select data-icon-bank>${choices}</select></label>
    <label>Icon name<input data-icon-label maxlength="80"></label>
    <label>Icon PNG<input data-file type="file" accept="image/png,.png"></label></div>
    <p class="hint">Use a complete 64 × 64 PNG with transparency where needed. The editor finds a free slot and shows the rebuilt icon before saving.</p>
    <button data-build>Build icon preview</button>`;
   this.$('[data-build]').onclick=()=>this.build();
   for(const input of options.querySelectorAll('input,select'))input.onchange=()=>this.invalidate();
  }else if(entryModes.includes(mode)){
   try { const {entryArtForm}=await import('./artentryform.js');entryArtForm(this,options); }
   catch(e){this.status(e.message,true);}
  }else if(mode==='new-class'){
   try { const {classForm}=await import('./artclassform.js'); await classForm(this,options); }
   catch(e){this.status(e.message,true);}
  }else if(mode==='new-character'){await this.newCharacterOptions(options);
  }else if(mode==='character'||mode==='batch'){await this.characterOptions(options);
  }else if(mode==='package'){
   options.innerHTML=`<label>Exported art package<input type="file" data-file accept="application/zip,.zip" aria-label="Art package ZIP"></label><p class="hint">Choose a ZIP from Export archive package or Export character package, with edited PNGs and the original manifest. Keep native canvas dimensions and indexed sprite palette slots. The current saved source must match the export. Each edited image can be reviewed before saving a new project.</p>${spriteColourOptions}${fitOptions}<button data-build>Build import preview</button>`;this.$('[data-build]').onclick=()=>this.build();this.$('[data-file]').onchange=()=>this.invalidate();this.$('[data-sprite-colour-mode]').onchange=()=>this.invalidate();this.$('[data-portrait-fit]').onchange=()=>this.invalidate();
  }else if(mode==='appearance'){
   this.status('Reading character list…');try{const files=await artFiles('characters'),bases=files.filter(f=>!/[0-9]{2}\.dat$/i.test(f.path)),choices=bases.map(f=>`<option value="${esc(stem(f.path))}">${esc(stem(f.path).replace(/_/g,' '))}</option>`).join('');
    options.innerHTML=`<div class="art-import-fields"><label>Replace appearance<select data-target aria-label="Replace appearance">${choices}</select></label><label>Donor appearance<select data-donor aria-label="Donor appearance">${choices}</select></label></div><label class="check"><input data-both type="checkbox" checked> For Warrior, replace both male and female artwork</label><label class="check"><input data-portraits type="checkbox" checked> Include linked object portrait variants</label><label class="check"><input data-menus type="checkbox" checked> Include matching small menu faces</label><label class="check"><input data-menu-poses type="checkbox" checked> Build linked standing menu pictures (Warrior pilot)</label><p class="hint">The donor must fit the same native animation family and sheet dimensions. This transfers art into the existing resource slots; it does not change class rules. Warrior standing pictures used by the menu are generated from the donor pose. Cutscene copies are separate.</p><button data-build>Build import preview</button>`;
    const current=stem(this.viewer.archive?.path??'');this.$('[data-target]').value=bases.some(f=>stem(f.path)===current)?current:'Warrior_m';this.$('[data-donor]').value='Pumpkin';this.$('[data-build]').onclick=()=>this.build();for(const input of options.querySelectorAll('input,select'))input.onchange=()=>this.invalidate();this.status('Choose the target and donor, then build the preview.');
   }catch(e){this.status(e.message,true);}
  }else if(mode==='helper'){
   if(!canImportTexture(this.viewer.selected)){this.status('Select a portrait, icon, standing menu picture, aura or uncompressed mask first.',true);return;}
   const files=await artFiles('characters'),bases=files.filter(f=>!/[0-9]{2}\.dat$/i.test(f.path)),choices=bases.map(f=>`<option value="${esc(stem(f.path))}">${esc(stem(f.path).replace(/_/g,' '))}</option>`).join('');
   options.innerHTML=`<div class="art-import-fields"><label>Source sprite<select data-actor aria-label="Helper source sprite">${choices}</select></label><label>Build<select data-helper-mode aria-label="Sprite helper output"><option value="standing">Standing menu picture</option><option value="face">Small face icon</option><option value="aura">Aura silhouette</option><option value="mask">Mask silhouette (experimental)</option></select></label><label>Native pose frame<input data-frame aria-label="Native pose frame" type="number" min="0" max="255" value="0"></label><label>Palette<select data-palette aria-label="Helper palette">${(this.viewer.ctx.tables()?.palettes??[]).map((_,i)=>`<option value="${i}">${i} · ${['Player','Bakram','Galgastan'][i]??'Palette'}</option>`).join('')}</select></label><label>Zoom<input data-scale aria-label="Helper zoom" type="number" min="0.1" max="8" step="0.1" value="${Math.max(1,Math.min(4,this.viewer.selected.height/128))}"></label><label>Horizontal offset<input data-dx aria-label="Helper horizontal offset" type="number" min="-1024" max="1024" value="0"></label><label>Vertical offset<input data-dy aria-label="Helper vertical offset" type="number" min="-1024" max="1024" value="0"></label><label>Face crop (%)<input data-crop aria-label="Face crop percent" type="number" min="10" max="100" value="42"></label><label>Aura blur<input data-blur aria-label="Aura blur" type="number" min="0" max="16" value="4"></label></div><p class="hint">Frame 0 is the usual front standing pose; frame 4 is the usual back pose for humanoids. Review the generated crop before saving. Aura generation follows the observed red/alpha convention. Mask generation is experimental and keeps the template’s red/green channels.</p><button data-build>Build artwork preview</button>`;
   const name=this.viewer.selected.name,actor=this.viewer.archive?.path.startsWith('object/')?stem(this.viewer.archive.path):name.replace(/_(aura|mask)$/i,'');let inferred=bases.find(f=>stem(f.path).toLowerCase()===actor.toLowerCase())?.path;
   const face=/^com_unit_face_(.+)_([0-9]{2})$/i.exec(name),classArt=/^com_class00_(?:face|unit)([0-9]{4})_00$/i.exec(name);
   if(face){inferred=bases.find(f=>stem(f.path).toLowerCase()===face[1].toLowerCase())?.path;const p=Number(face[2]);if(p<(this.viewer.ctx.tables()?.palettes?.length??0))this.$('[data-palette]').value=p;}
   if(classArt){const names=await actorNames(),table=this.viewer.ctx.tables()?.tables.class,id=Number(classArt[1]);if(table)for(let i=1;i<table.count&&!inferred;i++){const r=table.row(i),v=new DataView(r.buffer,r.byteOffset,r.byteLength);for(const [iconAt,actorAt]of [[0x98,0x90],[0x99,0x92]])if(r[iconAt]===id&&v.getUint16(actorAt,true)){const match=names[v.getUint16(actorAt,true)-1];inferred=bases.find(f=>stem(f.path)===match)?.path;}}}
   this.$('[data-actor]').value=inferred?stem(inferred):'Pumpkin';this.$('[data-helper-mode]').value=/_aura/i.test(name)?'aura':/_mask/i.test(name)?'mask':/face|icon/i.test(name)?'face':'standing';this.$('[data-build]').onclick=()=>this.build();for(const input of options.querySelectorAll('input,select'))input.onchange=()=>this.invalidate();
  }else{
   if(!this.viewer.selected||(this.viewer.selected.kind!=='indexed'&&!canImportTexture(this.viewer.selected))){this.status('Select an indexed sprite sheet or supported full-colour texture first.',true);return;}
   options.innerHTML=`<p><b>${esc(this.viewer.archive.path)}</b><br>${this.viewer.selected.width} × ${this.viewer.selected.height}${this.colour?' · full-colour texture':' · selected palette '+esc(this.viewer.$('[data-palette]').value)}</p><label>${this.colour?'Image PNG':'Sprite PNG'}<input type="file" data-file accept="image/png,.png" aria-label="${this.colour?'Image PNG':'Sprite PNG'}"></label><p class="hint">${this.colour?'Import a PNG at the native dimensions. Transparent pixels stay transparent. Review the imported image beside the decoded rebuilt result; BC7 compression can change colours.':'Use an 8-bit indexed PNG with the same size and palette-slot order as the exported sheet. Frame layout is preserved; masks and aura textures can be generated separately with the sprite helper.'}</p>${this.colour?'':spriteColourOptions}${this.colour&&isPortraitAsset(this.viewer.archive.path,this.viewer.selected)?fitOptions:''}<button data-build>Build import preview</button>`;this.$('[data-build]').onclick=()=>this.build();this.$('[data-file]').onchange=()=>this.invalidate();if(this.$('[data-portrait-fit]'))this.$('[data-portrait-fit]').onchange=()=>this.invalidate();if(this.$('[data-sprite-colour-mode]'))this.$('[data-sprite-colour-mode]').onchange=()=>this.invalidate();
  }
 }
 async newCharacterOptions(options){
  this.status('Reading body sheets…');try{
   const tables=this.viewer.ctx.tables();
   options.innerHTML=`<div class="art-import-fields"><label>Character name<input data-character-name aria-label="New character name" maxlength="80" value="New character"></label><label>Character type<select data-character-type aria-label="New character type">${CHARACTER_TYPES.map(t=>`<option value="${t.id}">${esc(t.label)}</option>`).join('')}</select></label><label data-other-appearance style="display:none">Copy saved appearance<select data-actor aria-label="New character base appearance"></select></label><input type="hidden" data-template value="160"><label>Starting class<select data-class aria-label="New character starting class">${tables.lists.class.filter(c=>c.id>0).map(c=>`<option value="${c.id}">${esc(c.name)}</option>`).join('')}</select></label><label>Palette<select data-palette aria-label="New character palette">${tables.palettes.map((_,i)=>`<option value="${i}">${i===0?'Normal class / faction colours':'Palette '+i}</option>`).join('')}</select></label></div><p class="hint">Pick the type of character you are making. The type sets the body layout your PNGs are drawn for (body sheet sizes below) and the game’s own character sheet for that body: race, movement such as flight, animation type and base stats. Other copies any saved appearance with its own sheet. The name is saved with the project for editor lists; battle names still use the game’s name settings. After loading the new project, Import character can change this entry’s PNGs and generate its helpers.</p><p class="hint">The existing class keeps its class-change and hiring picture. This creates a character appearance, not a new class or hiring rule.</p><button data-build>Build new character preview</button>`;
   const current=stem(this.viewer.archive?.path??'');const known=CHARACTER_TYPES.find(t=>t.actor&&t.actor.toLowerCase()===current.toLowerCase());this.$('[data-character-type]').value=known?.id??'human_m';this.$('[data-class]').value='1';
   // optional: start with your own art (body sheets sized for the chosen base, portrait, colours)
   const art=document.createElement('details');art.className='new-character-art';art.open=true;art.innerHTML=`<summary>Start with your own art (optional)</summary><p class="hint">Pick PNGs here and the new character is created with them straight away, through the same checks as Import character. Leave empty to copy the base appearance as it is.</p><div data-new-art-inputs></div>`;options.append(art);
   this.$('[data-build]').onclick=()=>this.build();for(const input of options.querySelectorAll('input,select'))input.onchange=()=>this.invalidate();
   const type=this.$('[data-character-type]'),other=this.$('[data-other-appearance]');
   type.onchange=()=>{const t=CHARACTER_TYPES.find(x=>x.id===type.value);other.style.display=t.actor?'none':'';this.invalidate();this.loadNewCharacterArt();};
   this.$('[data-actor]').onchange=()=>{this.invalidate();this.loadNewCharacterArt();};await this.loadNewCharacterArt();
  }catch(e){this.status(e.message,true);}
 }
 helperSheetInputs(profile) {
  const slots = profile.helpers.filter(helper => helper.sheet >= 0);
  if (!slots.length) return '';
  return `<fieldset style="grid-column:1/-1" data-custom-helper-options>
   <legend>Aura and mask sheets</legend>
   <label class="check"><input type="checkbox" data-own-helpers aria-label="Use my own aura and mask sheets"> Use my own aura and mask sheets</label>
   <div data-helper-sheets hidden><div class="art-import-fields">
    ${slots.map(helper => `<label>${helper.type === 'aura' ? 'Aura' : 'Mask'} sheet ${helper.sheet + 1} · ${helper.width} × ${helper.height}<input type="file" accept="image/png,.png" data-helper-png="${helper.type}" data-helper-sheet="${helper.sheet}" aria-label="${helper.type === 'aura' ? 'Aura' : 'Mask'} sheet ${helper.sheet + 1}"></label>`).join('')}
   </div><p class="hint">Use PNGs at the displayed native dimensions. Keep all RGBA channels from the exported aura or mask, including outline and control colours. Automatic aura and mask generation is disabled while this option is selected. Unselected helper sheets keep their existing artwork. Enable helper artwork when exporting to obtain the templates.</p></div>
  </fieldset>`;
 }
 bindHelperInputs() {
  const toggle = this.$('[data-own-helpers]');
  if (toggle) toggle.onchange = () => {
   this.invalidate();
   this.syncHelperInputs();
  };
  this.syncHelperInputs();
 }
 syncHelperInputs() {
  const toggle = this.$('[data-own-helpers]');
  const own = !!toggle?.checked;
  const sheets = this.$('[data-helper-sheets]');
  if (sheets) sheets.hidden = !own;
  for (const input of this.dialog.querySelectorAll('[data-helper-png]')) input.disabled = this.busy || !own;
  for (const selector of ['[data-new-aura]', '[data-aura]', '[data-masks]']) {
   const input = this.$(selector);
   if (input) input.disabled = this.busy || own;
  }
 }
 async readHelperInputs(read) {
  if (!this.$('[data-own-helpers]')?.checked) return {};
  const auraPNGs = [], maskPNGs = [];
  for (const input of this.dialog.querySelectorAll('[data-helper-png]')) {
   const png = await read(input);
   if (png) (input.dataset.helperPng === 'aura' ? auraPNGs : maskPNGs)[Number(input.dataset.helperSheet)] = png;
  }
  if (!auraPNGs.some(Boolean) && !maskPNGs.some(Boolean)) throw new Error('Choose at least one custom aura or mask PNG, or turn off Use my own aura and mask sheets.');
  return {auraPNGs, maskPNGs, aura: false, masks: false};
 }
 async loadNewCharacterArt(){this.faceBox=null;const gen=this.characterGeneration=(this.characterGeneration??0)+1,host=this.$('[data-new-art-inputs]');if(!host)return;
  const build=this.$('[data-build]'),actors=this.$('[data-actor]');
  const chosen=CHARACTER_TYPES.find(t=>t.id===this.$('[data-character-type]').value);
  const current=()=>gen===this.characterGeneration&&this.dialog.open;
  let ready=false;
  host.textContent=chosen.actor?'Reading body sheets…':'Reading saved appearances…';
  build.disabled=true;
  try{
   let files;
   if(chosen.actor){
    actors.replaceChildren(new Option(chosen.actor,chosen.actor));
    files=[{path:'object/'+chosen.actor+'.dat'}];
   }else{
    files=await artFiles('characters');
    if(!current())return;
    const previous=actors.value;
    actors.replaceChildren(...files.filter(f=>!/[0-9]{2}\.dat$/i.test(f.path)).map(f=>new Option(stem(f.path).replace(/_/g,' '),stem(f.path))));
    if([...actors.options].some(option=>option.value===previous))actors.value=previous;
   }
   const actor=actors.value,{poseGroup}=await import('../game/actorposes.js'),{NEW_CHARACTER_FAMILIES,LARGE_MONSTER_CLASS,appearanceSheets}=await import('../game/artnewcharacter.js');
   const family=poseGroup(actor);
   if(!(family in NEW_CHARACTER_FAMILIES))throw Error(`${actor} uses animation family ${family}. Choose a humanoid, large flying monster or large monster body.`);
   const [profile,sheets]=await Promise.all([characterProfile(actor,{files}),chosen.sheet==null?appearanceSheets(actor):[]]);
   if(!current())return;
   this.$('[data-template]').value=String(chosen.sheet??sheets.at(-1)??160);
   const cls=this.$('[data-class]');
   const typeCls=chosen?.cls;if(cls && this.mode!=='new-class')cls.value=typeCls!=null&&[...cls.options].some(o=>o.value===String(typeCls))?String(typeCls):family===8?String(LARGE_MONSTER_CLASS):(cls.value===String(LARGE_MONSTER_CLASS)?'1':cls.value);
   const palettes=this.viewer.ctx.tables()?.palettes??[];
   host.innerHTML=`<p><b>${esc(profile.actor)}</b> · ${esc(NEW_CHARACTER_FAMILIES[family])} · ${profile.sheets.length} body sheets</p><div class="art-import-fields">${profile.sheets.map((a,i)=>`<label>Body sheet ${i+1} · ${a.width} × ${a.height}<input type="file" data-new-body="${i}" accept="image/png,.png" aria-label="New character body sheet ${i+1}"></label>`).join('')}${this.helperSheetInputs(profile)}<label>Dialogue portrait<input type="file" data-new-portrait accept="image/png,.png" aria-label="New character portrait"></label><label>Sprite colours<select data-new-colour-mode aria-label="New character sprite colours"><option value="remap">Map RGB / RGBA to native palette</option><option value="indexed">Native indexed palette slots</option></select></label><label>Match colours to palette<select data-new-art-palette aria-label="Palette the body colours are matched to">${palettes.map((_,i)=>`<option value="${i}">${i} · ${['Player','Bakram','Galgastan'][i]??'Palette'}</option>`).join('')}</select></label></div><label class="check"><input type="checkbox" data-new-faces checked> Generate small faces from the body</label> <label class="check"><input type="checkbox" data-new-aura checked> Generate aura silhouettes</label>${fitOptions}<p class="hint">Use the same number for the character's Palette above so the game shows the colours you matched to. Body sheets must be at the sizes shown, laid out like the base's exported sheets.</p>`;
   for(const el of host.querySelectorAll('input,select'))el.onchange=()=>this.invalidate();this.bindHelperInputs();
   const pal=this.$('[data-palette]'),artPal=this.$('[data-new-art-palette]');if(pal&&artPal){artPal.value=pal.value;artPal.onchange=()=>{pal.value=artPal.value;this.invalidate();};}
   ready=true;this.status('Choose your PNGs and build the preview.');
  }catch(e){if(current()){host.replaceChildren();this.status(e.message,true);}}
  finally{if(current())build.disabled=!ready;}
 }
 async characterOptions(options){
  this.status('Reading character list…');try{const files=await artFiles('characters'),bases=files.filter(f=>!/[0-9]{2}\.dat$/i.test(f.path));
   options.innerHTML=`<div class="art-import-fields"><label>Character to replace<select data-actor aria-label="Character import target">${bases.map(f=>`<option value="${esc(stem(f.path))}">${esc(stem(f.path).replace(/_/g,' '))}</option>`).join('')}</select></label><label>Sprite palette<select data-palette aria-label="Character import palette">${(this.viewer.ctx.tables()?.palettes??[]).map((_,i)=>`<option value="${i}">${i} · ${['Player','Bakram','Galgastan'][i]??'Palette'}</option>`).join('')}</select></label><label>Standing pose frame<input data-frame aria-label="Character standing frame" type="number" min="0" max="1023" placeholder="Automatic"></label><label>Face crop (%)<input data-crop aria-label="Character face crop percent" type="number" min="10" max="100" value="42"></label><label>Aura blur<input data-blur aria-label="Character aura blur" type="number" min="0" max="16" value="4"></label></div><div data-character-inputs></div><fieldset><legend>Generate linked helper artwork</legend><label class="check"><input data-faces type="checkbox" checked> Small face icons, including faction palettes</label><label class="check"><input data-pictures type="checkbox" checked> Class-change and hiring standing pictures</label><label class="check"><input data-aura type="checkbox" checked> Aura silhouettes</label><label class="check"><input data-masks type="checkbox" checked> Alpha masks: the outline the game draws the body through (rebuilt from the new body)</label></fieldset><p class="hint">Updates all existing numbered object copies and linked menu images together. Helpers use the imported body sheets, or the current saved body in helper mode. Native dimensions and animation positions must be kept. The game shows the body only inside its mask, so keep masks on when the outline changes; native red/green data is kept. Other character slots and embedded cutscene copies are separate.</p><button data-build disabled>Build character preview</button>`;
   const current=stem(this.viewer.archive?.path??''),target=this.$('[data-actor]');target.value=bases.some(f=>stem(f.path)===current)?current:'Warrior_m';this.$('[data-build]').onclick=()=>this.build();for(const input of options.querySelectorAll('input,select'))input.onchange=()=>this.invalidate();target.onchange=()=>this.loadCharacterInputs(files);await this.loadCharacterInputs(files);
  }catch(e){this.status(e.message,true);}
 }
 async loadCharacterInputs(files){this.faceBox=null;const gen=this.characterGeneration=(this.characterGeneration??0)+1;this.invalidate();this.$('[data-build]').disabled=true;this.$('[data-character-inputs]').replaceChildren();this.status('Reading native body sheet sizes…');try{const profile=await characterProfile(this.$('[data-actor]').value,{files});if(gen!==this.characterGeneration||!['character','batch'].includes(this.mode))return;
   const input=this.$('[data-character-inputs]');input.innerHTML=`<p><b>${esc(profile.actor)}</b> · ${profile.paths.length} related object files · ${profile.sheets.length} body sheets</p>${this.mode==='character'?`<div class="art-import-fields">${profile.sheets.map((a,i)=>`<label>Body sheet ${i+1} · ${a.width} × ${a.height}<input type="file" data-body="${i}" accept="image/png,.png" aria-label="Character body sheet ${i+1}"></label>`).join('')}${this.helperSheetInputs(profile)}<label>Dialogue portrait (optional)<input type="file" data-portrait accept="image/png,.png" aria-label="Character dialogue portrait"></label><label>Body PNG colours<select data-colour-mode aria-label="Character body colour mode"><option value="indexed">Native indexed palette slots</option><option value="remap">Map RGB / RGBA to native palette</option></select></label></div><label class="check"><input data-portrait-all type="checkbox" checked> Use the supplied portrait for all existing portrait variants</label><p class="hint">Body sheets and portrait are optional individually; choose at least one. Use exported native sheet layouts. Mapping RGB / RGBA colours keeps the existing palette and makes transparency binary; inspect the converted preview. Without a portrait, existing dialogue portraits are kept.</p>${fitOptions}`:'<p class="hint">Generates the selected helper pictures from this character’s current saved body art. It does not replace the body sheets or dialogue portraits.</p>'}`;
   for(const el of input.querySelectorAll('input,select'))el.onchange=()=>this.invalidate();this.bindHelperInputs();this.$('[data-build]').disabled=false;this.status('Choose inputs and helper outputs, then build the preview.');
  }catch(e){if(gen===this.characterGeneration)this.status(e.message,true);}
 }
 invalidate(){this.stopMotion();this.$('[data-fit-offer]')?.remove();this.$('[data-sprite-offer]')?.remove();this.$('[data-character-motion]')?.remove();this.$('[data-review]')?.remove();this.plan=null;this.$('[data-save]').hidden=true;this.$('[data-summary]').replaceChildren();this.$('[data-compare]').replaceChildren();this.status('Settings changed. Build a new preview.');}
 status(s,error=false){this.$('[data-status]').textContent=s;this.$('[data-status]').classList.toggle('error',error);}
 controls(disabled){for(const x of this.dialog.querySelectorAll('button,input,select,textarea'))x.disabled=disabled;this.syncHelperInputs();}
 /** Small face icons: the pose they are cut from, a box to drag and size, live and generated icons. */
 renderFacePanel(plan){this.$('[data-face-panel]')?.remove();const f=plan.face;if(!f)return;
  const panel=document.createElement('section');panel.dataset.facePanel='';panel.className='face-panel';
  const iw=f.icon?.width??32,ih=f.icon?.height??32,start=f.box??f.auto,box={...start},S=Math.max(1,Math.min(4,Math.floor(300/f.pose.height)));
  panel.innerHTML=`<h3>Small face icons</h3><p class="hint">The menu face icons are cut from this box on the standing pose and scaled to fit the ${iw} × ${ih} icon. Drag the box over the head and size it with the slider, then <b>Update faces</b>.${f.box?' Using your box.':' Showing the automatic box.'}</p><div class="face-panel-row"><canvas data-face-pose aria-label="Standing pose with the face box; drag to move it"></canvas><div><p class="hint">Preview</p><canvas data-face-live></canvas><p class="hint">Generated</p><div data-face-made class="face-made"></div></div></div><label>Box size <input type="range" data-face-size min="30" max="300" value="100" aria-label="Face box size"></label><div><button type="button" data-face-update>Update faces</button> <button type="button" class="ghost" data-face-auto>Automatic box</button></div>`;
  const summary=this.$('[data-summary]');summary.before(panel);
  const poseCanvas=panel.querySelector('[data-face-pose]'),live=panel.querySelector('[data-face-live]'),size=panel.querySelector('[data-face-size]'),src=rgbaCanvas(f.pose.width,f.pose.height,f.pose.rgba);
  poseCanvas.width=f.pose.width*S;poseCanvas.height=f.pose.height*S;live.width=iw*3;live.height=ih*3;const base={w:start.w,h:start.h};
  const draw=()=>{const g=poseCanvas.getContext('2d');g.imageSmoothingEnabled=false;g.clearRect(0,0,poseCanvas.width,poseCanvas.height);g.drawImage(src,0,0,poseCanvas.width,poseCanvas.height);g.strokeStyle='#ffd166';g.lineWidth=2;g.strokeRect(box.x*S,box.y*S,box.w*S,box.h*S);
   const l=live.getContext('2d');l.imageSmoothingEnabled=false;l.clearRect(0,0,live.width,live.height);const k=Math.min((iw-4)/box.w,(ih-4)/box.h)*3;l.drawImage(src,box.x,box.y,box.w,box.h,(live.width-box.w*k)/2,(live.height-box.h*k)/2,box.w*k,box.h*k);};
  let drag=null;poseCanvas.onpointerdown=e=>{const r=poseCanvas.getBoundingClientRect(),px=(e.clientX-r.left)*f.pose.width/r.width,py=(e.clientY-r.top)*f.pose.height/r.height;drag={dx:px-box.x,dy:py-box.y,inside:px>=box.x&&px<=box.x+box.w&&py>=box.y&&py<=box.y+box.h};if(!drag.inside){drag.dx=box.w/2;drag.dy=box.h/2;}poseCanvas.setPointerCapture(e.pointerId);poseCanvas.onpointermove(e);};
  poseCanvas.onpointermove=e=>{if(!drag)return;const r=poseCanvas.getBoundingClientRect(),px=(e.clientX-r.left)*f.pose.width/r.width,py=(e.clientY-r.top)*f.pose.height/r.height;box.x=Math.round(Math.max(-box.w/2,Math.min(f.pose.width-box.w/2,px-drag.dx)));box.y=Math.round(Math.max(-box.h/2,Math.min(f.pose.height-box.h/2,py-drag.dy)));draw();};
  poseCanvas.onpointerup=()=>{drag=null;};
  size.oninput=()=>{const cx=box.x+box.w/2,cy=box.y+box.h/2,k=Number(size.value)/100;box.w=Math.max(4,Math.round(base.w*k));box.h=Math.max(4,Math.round(base.h*k));box.x=Math.round(cx-box.w/2);box.y=Math.round(cy-box.h/2);draw();};
  panel.querySelector('[data-face-update]').onclick=()=>{const x0=Math.max(0,box.x),y0=Math.max(0,box.y);this.faceBox={x:x0,y:y0,w:Math.min(f.pose.width,box.x+box.w)-x0,h:Math.min(f.pose.height,box.y+box.h)-y0};this.build();};
  panel.querySelector('[data-face-auto]').onclick=()=>{this.faceBox=null;this.build();};
  draw();
  const made=panel.querySelector('[data-face-made]');const pal=this.viewer.ctx.tables()?.palette(0);for(const p of (plan.previews??[]).filter(p=>/com_unit_face_/i.test(p.label)).slice(0,8)){try{const c=rgbaCanvas(p.after.width,p.after.height,artPixels(p.after,p.palette??pal),3);c.title=p.label;made.append(c);}catch(e){console.warn('face preview:',e);}}
 }
 async buildCharacterAppearance(fitPortraits){
    const pngBytes=async input=>{const file=input?.files?.[0];if(!file)return null;if(file.size>32*1024*1024)throw new Error('PNG exceeds the 32 MB import limit');return new Uint8Array(await file.arrayBuffer());};
    const bodyPNGs=await Promise.all([...this.dialog.querySelectorAll('[data-new-body]')].map(pngBytes)),portraitPNG=await pngBytes(this.$('[data-new-portrait]')),tables=this.viewer.ctx.tables(),artPi=Number(this.$('[data-new-art-palette]')?.value??this.$('[data-palette]').value);
    const helpers=await this.readHelperInputs(pngBytes);
    const art=bodyPNGs.some(Boolean)||portraitPNG||helpers.auraPNGs?.some(Boolean)||helpers.maskPNGs?.some(Boolean)?{bodyPNGs,portraitPNG,portraitAll:true,fitPortraits,colourMode:this.$('[data-new-colour-mode]')?.value??'remap',palette:tables?.palette(artPi),paletteFor:i=>tables?.palette(i),classes:tables?.tables.class,faceBox:this.faceBox??null,faces:this.$('[data-new-faces]')?.checked??true,pictures:false,aura:this.$('[data-new-aura]')?.checked??true,masks:bodyPNGs.some(Boolean),...helpers}:null;
    if(this.mode==='new-class' && (!bodyPNGs.some(Boolean) || (!bodyPNGs.every(Boolean) && !this.$('[data-keep-body]').checked)))
     throw new Error('Supply the body sheets for standing, walking and actions. To mix custom and base art, select the option to keep the base sheets you leave empty.');
    return newCharacterPlan({name:this.$('[data-character-name]').value,actor:this.$('[data-actor]').value,baseTemplate:Number(this.$('[data-template]').value),classId:Number(this.$('[data-class]').value),palette:Number(this.$('[data-palette]').value),art,progress:s=>this.status(s)});
 }
 async build(){if(this.busy)return;this.$('[data-fit-offer]')?.remove();this.$('[data-sprite-offer]')?.remove();this.busy=true;this.stopMotion();this.$('[data-character-motion]')?.remove();this.controls(true);this.plan=null;this.$('[data-save]').hidden=true;this.$('[data-review]')?.remove();this.$('[data-compare]').replaceChildren();this.$('[data-summary]').replaceChildren();this.status('Rebuilding art…');
  try{
   const {source}=await import('../game/source.js'),info=await source.info();this.buildSource={project:info.project??null,dataRoot:info.dataRoot};
   const fitPortraits=this.$('[data-portrait-fit]')?.value??'off';let plan;if(entryModes.includes(this.mode)){
    if(!info.artEntryVersion)throw new Error('Restart the updated editor to create skills, spells, or items.');
    const {buildEntryFromForm}=await import('./artentryform.js');
    plan=await buildEntryFromForm(this,info);
   }else if(this.mode==='new-icon'){
    if(!info.customIconVersion)throw new Error('Restart the updated editor to add new icons');
    const file=this.$('[data-file]').files[0];
    if(!file)throw new Error('Choose an icon PNG');
    if(file.size>2*1024*1024)throw new Error('The icon PNG exceeds 2 MB');
    plan=await newIconPlan({bank:this.$('[data-icon-bank]').value,label:this.$('[data-icon-label]').value,
      png:new Uint8Array(await file.arrayBuffer()),known:info.customIcons,tables:this.viewer.ctx.tables()?.tables,
      progress:s=>this.status(s)});
   }else if(this.mode==='new-character'){
    if(!info.customCharacterVersion)throw new Error('Restart the updated editor server to create new characters');
    plan=await this.buildCharacterAppearance(fitPortraits);
   }else if(this.mode==='new-class'){
    if(!info.classImportVersion)throw new Error('Restart the updated editor to create classes.');
    const mode=this.$('[data-class-look]').value, donor=Number(this.$('[data-class]').value);
    const character=mode==='saved' ? info.customCharacters?.find(c=>c.template===Number(this.$('[data-saved-character]').value)) : null;
    if(mode==='saved' && !character)throw new Error('Select an appearance saved in this project.');
    const {newClassPlan}=await import('../game/artnewclass.js');
    plan=await newClassPlan({name:this.$('[data-character-name]').value,female:this.$('[data-female-name]').value,
     description:this.$('[data-class-description]').value,donor,donorName:this.viewer.ctx.tables().className(donor),
     previewSprite:async(actor,palette)=>{
      const {loadActorFrame}=await import('../game/unitsprites.js');
      return loadActorFrame(actor,this.viewer.ctx.tables().palette(palette===255?0:palette));
     },character,makeAppearance:mode==='import'?()=>this.buildCharacterAppearance(fitPortraits):null,
     shareMark:this.$('[data-share-mark]').checked,progress:s=>this.status(s)});
   }else if(this.mode==='character'||this.mode==='batch'){
    const bytes=async input=>{const file=input?.files?.[0];if(!file)return null;if(file.size>32*1024*1024)throw new Error('PNG exceeds the 32 MB import limit');return new Uint8Array(await file.arrayBuffer());},tables=this.viewer.ctx.tables(),pi=Number(this.$('[data-palette]').value);
    plan=await characterImportPlan({actor:this.$('[data-actor]').value,bodyPNGs:await Promise.all([...this.dialog.querySelectorAll('[data-body]')].map(bytes)),portraitPNG:await bytes(this.$('[data-portrait]')),portraitAll:this.$('[data-portrait-all]')?.checked??true,fitPortraits,colourMode:this.$('[data-colour-mode]')?.value??'indexed',palette:tables?.palette(pi),paletteFor:i=>tables?.palette(i),classes:tables?.tables.class,faceBox:this.faceBox??null,faces:this.$('[data-faces]').checked,pictures:this.$('[data-pictures]').checked,aura:this.$('[data-aura]').checked,masks:this.$('[data-masks]').checked,frame:this.$('[data-frame]').value===''?null:Number(this.$('[data-frame]').value),headFraction:Number(this.$('[data-crop]').value)/100,blur:Number(this.$('[data-blur]').value),...await this.readHelperInputs(bytes),batchOnly:this.mode==='batch',progress:s=>this.status(s)});
   }else if(this.mode==='package'){const file=this.$('[data-file]').files[0];if(!file)throw new Error('Choose an exported art ZIP');if(file.size>128*1024*1024)throw new Error('Art ZIP exceeds the 128 MB import limit');plan=await packageImportPlan(new Uint8Array(await file.arrayBuffer()),{palette:i=>this.viewer.ctx.tables()?.palette(i),fitPortraits,colourMode:this.$('[data-sprite-colour-mode]')?.value??'indexed',progress:s=>this.status(s)});}
   else if(this.mode==='appearance')plan=await appearanceImportPlan({target:this.$('[data-target]').value,donor:this.$('[data-donor]').value,bothWarriors:this.$('[data-both]').checked,portraits:this.$('[data-portraits]').checked,menuFaces:this.$('[data-menus]').checked,menuPoses:this.$('[data-menu-poses]').checked,palette:this.viewer.ctx.tables()?.palette(0),progress:s=>this.status(s)});
   else if(this.mode==='helper')plan=await spriteHelperPlan(this.viewer.archive,this.viewer.selected,{actor:this.$('[data-actor]').value,frame:Number(this.$('[data-frame]').value),palette:this.viewer.ctx.tables()?.palette(Number(this.$('[data-palette]').value)),mode:this.$('[data-helper-mode]').value,scale:Number(this.$('[data-scale]').value),dx:Number(this.$('[data-dx]').value),dy:Number(this.$('[data-dy]').value),headFraction:Number(this.$('[data-crop]').value)/100,blur:Number(this.$('[data-blur]').value),progress:s=>this.status(s)});
   else{const file=this.$('[data-file]').files[0];if(!file)throw new Error('Choose a sprite PNG');if(file.size>32*1024*1024)throw new Error('PNG exceeds the 32 MB import limit');const png=new Uint8Array(await file.arrayBuffer());plan=this.colour?await textureImportPlan(this.viewer.archive,this.viewer.selected,png,{fitPortraits,progress:s=>this.status(s)}):await indexedImportPlan(this.viewer.archive,this.viewer.selected,png,this.viewer.palette(),{colourMode:this.$('[data-sprite-colour-mode]')?.value??'indexed'});}
   this.plan=plan;if(plan.motion)this.renderMotion(plan.motion);
   if(plan.weaponMotion){const {renderWeaponMotion}=await import('./artentryform.js');renderWeaponMotion(this,plan.weaponMotion);}this.$('[data-review]')?.remove();const palette=this.mode==='png'?this.viewer.palette():this.viewer.ctx.tables()?.palette(0);
   if(plan.previews?.length){const label=document.createElement('label');label.dataset.review='';label.innerHTML=`Edited image<select aria-label="Edited package image">${plan.previews.map((p,i)=>`<option value="${i}">${esc(p.label)}</option>`).join('')}</select><small data-image-quality></small>`;this.$('[data-options]').append(label);const select=label.querySelector('select'),show=()=>{const p=plan.previews[Number(select.value)];this.renderComparison(p,p.palette??palette);label.querySelector('[data-image-quality]').textContent=p.stats?.portraitFit?portraitFitNote(p.stats.portraitFit):p.stats?.meanColourError!=null?`Average visible colour difference after rebuilding: ${p.stats.meanColourError.toFixed(2)}/255.`:'';};select.onchange=show;show();}
   else if(plan.classPreview?.rgba){
    const host=this.$('[data-compare]'),frame=plan.classPreview;
    const label=document.createElement('div');label.textContent='Battle appearance';
    label.append(rgbaCanvas(frame.width,frame.height,frame.rgba,2));host.replaceChildren(label);
   }else this.renderComparison(plan,palette);
   this.renderFacePanel(plan);
   this.$('[data-summary]').innerHTML=`<h3>${esc(plan.title)}</h3><p>${esc(plan.summary)}</p><ul>${plan.notes.map(n=>`<li>${esc(n)}</li>`).join('')}</ul><details><summary>${plan.files.length + Number(!!plan.icon) + Number(!!plan.classPicture)} changed files</summary><ul>${plan.icon?`<li>${iconArchivePath(plan.icon.bank)}</li>`:''}${plan.files.map(f=>`<li>${esc(f.path)} · ${f.bytes.length.toLocaleString()} bytes</li>`).join('')}${plan.classPicture?'<li>menu/texture_x4/com_class.dat · generated class picture</li>':''}</ul></details>`;
   this.intoOpen=['new-character','new-icon','new-class',...entryModes].includes(this.mode)&&!!info.project;
   const subject=plan.subject??(plan.classId?'class':plan.icon?'icon':'character'),hasChanges=!!plan.icon||plan.files.length>0;
   if(this.intoOpen){const box=this.$('[data-save]');box.querySelector('label')?.setAttribute('hidden','');const hint=box.querySelector('.hint');if(hint)hint.textContent=`Adds the ${subject} to “${info.project}”. Use Apply project when you are ready to test in the game.`;const b=box.querySelector('[data-stage]');if(b)b.textContent='Add to project';}
   this.$('[data-save]').hidden=!hasChanges;this.status(hasChanges?(this.intoOpen?`Review the preview, then add the ${subject} to the project.`:'Review the preview, then save a separate project.'):'No changed pixels. The original archive is preserved byte for byte.');
  }catch(e){this.status(e.message,true);if(e.code==='PORTRAIT_SIZE')this.offerPortraitFit();else if(e.code==='SPRITE_PNG_CORRECTION')this.offerSpriteConversion();}finally{this.busy=false;this.controls(false);}
 }
 offerSpriteConversion(){const select=this.$('[data-colour-mode]')??this.$('[data-sprite-colour-mode]');if(!select)return;this.$('[data-sprite-offer]')?.remove();const box=document.createElement('section');box.dataset.spriteOffer='';box.innerHTML='<p>This PNG can be converted for the game. Conversion keeps the original PNG and sprite layout, uses the selected native palette and makes transparency opaque or transparent. Colours may change; check the supplied and rebuilt images before saving. Matching native colour slots are preserved.</p><button type="button" data-convert-sprite>Convert and preview</button> <button type="button" data-keep-sprite>Keep image unchanged</button>';box.querySelector('[data-convert-sprite]').onclick=()=>{select.value='remap';this.build();};box.querySelector('[data-keep-sprite]').onclick=()=>{box.remove();this.status('Image unchanged. You can choose another PNG or export an indexed sheet to edit.');};this.$('[data-status]').after(box);}
 offerPortraitFit(){const select=this.$('[data-portrait-fit]');if(!select)return;this.$('[data-fit-offer]')?.remove();const box=document.createElement('section');box.dataset.fitOffer='';box.innerHTML='<p>This portrait can be adjusted to fit. Choose a method, then review the preview before saving.</p><button type="button" data-fit-detail>Reduce detail and preview</button> <button type="button" data-fit-shrink>Shrink portrait and preview</button>';for(const mode of ['detail','shrink'])box.querySelector('[data-fit-'+mode+']').onclick=()=>{select.value=mode;this.build();};this.$('[data-status]').after(box);}
 stopMotion(){cancelAnimationFrame(this.motionRAF);this.motionRAF=null;}
 renderMotion(motion){this.stopMotion();this.$('[data-character-motion]')?.remove();const box=document.createElement('details');box.dataset.characterMotion='';box.open=true;const actions=[];for(let i=0;i<motion.definition.slots.length/4;i++)if(motion.definition.slots.slice(i*4,i*4+4).some(Boolean))actions.push(i);
  box.innerHTML=`<summary>Review native body animations</summary><div class="art-import-fields"><label>Action<select aria-label="Imported character animation">${actions.map(i=>`<option value="${i}">${esc(BODY_ACTION_NAMES[i]??'Body action '+i)}</option>`).join('')}</select></label><label>Facing<select aria-label="Imported character facing"><option value="0">Direction 1</option><option value="1">Direction 2</option><option value="2">Direction 3</option><option value="3">Direction 4</option></select></label><label class="check"><input type="checkbox" data-motion-play checked> Play</label><button type="button" data-motion-step>Next pose</button></div><div class="art-motion-pair"><div><b>Before</b><div data-motion-before></div></div><div><b>After rebuilding</b><div data-motion-after></div></div></div><p class="hint">Review alternating feet, size and foot placement in every direction. Pixel checks cannot judge whether two different drawings repeat the same step. Body-only preview; weapon and spell overlays are separate.</p><p data-motion-status role="status"></p>`;this.$('[data-options]').append(box);
  const action=box.querySelector('select[aria-label="Imported character animation"]'),facing=box.querySelector('select[aria-label="Imported character facing"]'),play=box.querySelector('[data-motion-play]'),status=box.querySelector('[data-motion-status]');let tick=0,last=performance.now(),definition,frames;
  const draw=()=>{if(!frames)return;const duration=Math.max(1,...definition.slots.map(s=>s?.length??0)),state=sampleAction(definition,Number(facing.value),tick%duration);frames.forEach((images,i)=>{const frame=state&&!state.hidden?images[state.frame]:null,first=images.find(Boolean),host=box.querySelector(i?'[data-motion-after]':'[data-motion-before]');if(!first)return;let c=host.querySelector('canvas');if(!c){c=document.createElement('canvas');host.append(c);}c.width=first.width+32;c.height=first.height+32;const ctx=c.getContext('2d');ctx.imageSmoothingEnabled=false;if(frame){const image=frame.canvas??=rgbaCanvas(frame.width,frame.height,frame.rgba);ctx.translate(c.width/2,c.height/2);ctx.scale(state.flip?-1:1,state.flipY?-1:1);ctx.drawImage(image,-image.width/2,-image.height/2);}});status.textContent=state?`Native frame ${state.frame??'hidden'} · tick ${Math.floor(tick%duration)}`:'No native pose in this direction';};
  const setup=()=>{try{const id=Number(action.value);definition={...motion.definition,slots:motion.definition.slots.slice(id*4,id*4+4)};frames=[motion.before,motion.after].map(images=>actionImages({definition,images},{x:0,y:8},motion.palette));tick=0;draw();}catch(e){frames=null;status.textContent='Preview unavailable: '+e.message;}};action.onchange=setup;facing.onchange=draw;box.querySelector('[data-motion-step]').onclick=()=>{play.checked=false;const commands=definition?.slots[Number(facing.value)]?.commands.filter(c=>c.op===0||c.op===2)??[],length=definition?.slots[Number(facing.value)]?.length??1,next=commands.find(c=>c.tick>tick%length);tick=next?.tick??0;draw();};setup();const loop=now=>{if(!this.dialog.open||!box.isConnected)return;if(play.checked)tick+=(now-last)*.06;last=now;if(box.open)draw();this.motionRAF=requestAnimationFrame(loop);};this.motionRAF=requestAnimationFrame(loop);
 }
 renderComparison(plan,palette){const compare=this.$('[data-compare]');compare.replaceChildren();compare.classList.toggle('art-compare-three',!!plan.imported);for(const [name,a]of [['Before',plan.before],...(plan.imported?[[plan.originalImported?'Supplied PNG':'Imported / generated',plan.originalImported??plan.imported]]:[]),[plan.originalImported?'Adjusted / rebuilt':'After rebuilding',plan.after]])if(a){const box=document.createElement('div');box.innerHTML=`<h3>${name}</h3>`;box.append(rgbaCanvas(a.width,a.height,artPixels(a,palette)));compare.append(box);}}
 async save(){if(this.busy||!this.plan)return;this.busy=true;this.controls(true);
  try{if(this.viewer.ctx.pending?.())throw new Error('Save other pending editor changes before staging an art import.');const {source}=await import('../game/source.js'),info=await source.info();if(this.buildSource&&(info.project??null)!==this.buildSource.project||this.buildSource&&info.dataRoot!==this.buildSource.dataRoot)throw new Error('The source project changed. Build a fresh preview before saving.');if(info.readOnly)throw new Error('This editor session is read-only.');if(!info.artImportVersion)throw new Error('Restart the updated editor server to enable art import project saving.');const intoOpen=!!this.intoOpen&&!!info.project;this.status(intoOpen?`Adding the ${this.plan.subject??(this.plan.classId?'class':this.plan.icon?'icon':'character')} to the project…`:'Saving new art project…');const result=await stageArtImport(this.plan,{name:intoOpen?info.project:this.$('[data-name]').value,baseProject:info.project??null,dataRoot:info.dataRoot,intoOpen});this.$('[data-save]').hidden=true;this.plan=null;
   if(intoOpen){this.status(`Added to “${result.project}” (${result.files} rebuilt files). The game is unchanged. Reloading the project…`);setTimeout(()=>location.reload(),900);}
   else this.status(`Saved “${result.project}” (${result.files} rebuilt files). The game is unchanged. Load that project from Files to review or apply it.`);}
  catch(e){this.status(e.message,true);}finally{this.busy=false;this.controls(false);}
 }
}
