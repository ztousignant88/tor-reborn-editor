// Import existing character slots and derive their linked menu art in one transaction.
import {artFiles,readArtArchive,artAnimationBank}from './artassets.js';
import {actorNames}from './unitsprites.js';
import {characterExtraArchives,characterPortraitArchives}from './artcharacterexport.js';
import {readSpritePNG,spriteConversionNote}from './spritepalette.js';
export {quantizeBody}from './spritepalette.js';
import {rgbaAsset}from './artcolour.js';
import {readRGBAPNG}from '../lib/pngrgba.js';
import {artPixels}from '../ui/artpixels.js';
import {nativePose,menuFromPose,auraFromPose,fitAuraPose,maskFromSheet,alphaBounds,faceCrop}from './arthelpers.js';
import {ArtEditBatch,sameBytes}from './arteditbatch.js';
const base=p=>p.split('/').pop().replace(/\.dat$/i,'').replace(/[0-9]{2}$/,''),parent=a=>{const l=a.locator.slice();while(l.length&&!['pakd','arc'].includes(l.at(-1).type))l.pop();l.pop();return JSON.stringify(l);};
const ownPalette=(a,p)=>a.palettes?.[0]??p;
export async function characterProfile(actor,{files,read=readArtArchive}={}){
 files??=await artFiles('characters');const candidates=files.filter(f=>base(f.path).toLowerCase()===String(actor).toLowerCase()).sort((a,b)=>a.path.localeCompare(b.path)),canonical=candidates.find(f=>f.path.split('/').pop().replace(/\.dat$/i,'').toLowerCase()===String(actor).toLowerCase());if(!canonical)throw new Error('Choose a character with a native base object file');
 const archive=await read(canonical.path),sheets=archive.assets.filter(a=>a.kind==='indexed');if(!sheets.length)throw new Error('This character has no supported body sheets');const helpers = archive.assets.filter(a => a.kind === 'texture' && /_(aura|mask)$/i.test(a.name)).map(asset => ({
  type: /_aura$/i.test(asset.name) ? 'aura' : 'mask',
  sheet: sheets.findIndex(sheet => parent(sheet) === parent(asset)),
  name: asset.name, width: asset.width, height: asset.height,
 }));
 return {actor:base(canonical.path),archive,paths:[canonical.path,...candidates.filter(f=>f!==canonical).map(f=>f.path)],sheets,helpers};
}
function poseFor(archive,definition,palette,{frame=null,sheet=null}={}){
 const ids=frame==null?[0,...definition.frames.map((_,i)=>i).filter(i=>i!==0)]:[frame];for(const id of ids){const f=definition.frames[id];if(!f||sheet!=null&&f.sheet!==sheet)continue;try{const pose=nativePose(archive,definition,id,palette);if(alphaBounds(pose.rgba,pose.width,pose.height))return {pose,frame:id};}catch(e){if(frame!=null)throw e;}}
 throw new Error('No visible native pose for this sheet; choose another standing frame');
}
function standingPlacement(pose, width, height, template) {
 const bounds = alphaBounds(pose.rgba, pose.width, pose.height);
 const foot = alphaBounds(template, width, height)?.y1 ?? height - 8;
 const scale = Math.min(1, (width - 4) / (bounds.x1 - bounds.x0), (foot - 2) / (bounds.y1 - bounds.y0));
 const origin = width / 2 - pose.pivotX * scale;
 const dx = Math.max(2 - bounds.x0 * scale - origin, Math.min(0, width - 2 - bounds.x1 * scale - origin));
 return {scale, dx};
}
function frameWarnings(old,edited,definition,palette){const empty=[];for(let id=0;id<definition.frames.length;id++){try{const before=nativePose(old,definition,id,palette),after=nativePose(edited,definition,id,palette);if(alphaBounds(before.rgba,before.width,before.height)&&!alphaBounds(after.rgba,after.width,after.height))empty.push(id);}catch{}}
 return empty.length?[`Warning: previously visible native frames are now blank: ${empty.join(', ')}. Review animations before using this character.`]:[];
}
export function walkPoseWarnings(archive,definition,palette){const warnings=[],seen=new Set();for(const direction of [0,2]){const ids=[...new Set((definition.slots[direction]?.commands??[]).filter(c=>c.op===0||c.op===2).map(c=>c.frame))],poses=ids.map(id=>{try{return {id,pose:nativePose(archive,definition,id,palette)};}catch{return {id,pose:null};}});
 for(let i=0;i<poses.length;i++)for(let j=i+1;j<poses.length;j++){const a=poses[i],b=poses[j];if(!a.pose||!b.pose||a.pose.width!==b.pose.width||a.pose.height!==b.pose.height||a.pose.pivotX!==b.pose.pivotX||a.pose.pivotY!==b.pose.pivotY||!sameBytes(a.pose.rgba,b.pose.rgba))continue;const k=[a.id,b.id].sort((a,b)=>a-b).join('/');if(!seen.has(k)){seen.add(k);warnings.push(`Review walk frames ${k}: these distinct native frames contain identical pixels. Check that the walk alternates steps rather than repeating one pose.`);}}
 }return warnings;}
export async function characterImportPlan({actor,bodyPNGs=[],auraPNGs=[],maskPNGs=[],portraitPNG=null,portraitAll=true,fitPortraits='off',colourMode='indexed',palette,paletteFor,classes,names,faces=true,pictures=true,aura=true,masks=false,frame=null,headFraction=.42,faceBox=null,blur=4,progress=()=>{},decode=artPixels,files,read=readArtArchive,animation=artAnimationBank,batchOnly=false}={}){
 if(!['indexed','remap'].includes(colourMode))throw new Error('Invalid sprite colour mode');if(!batchOnly&&!bodyPNGs.some(Boolean)&&!portraitPNG&&!auraPNGs.some(Boolean)&&!maskPNGs.some(Boolean))throw new Error('Choose at least one body, portrait, aura or mask PNG');if(batchOnly&&!faces&&!pictures&&!aura&&!masks&&!auraPNGs.some(Boolean)&&!maskPNGs.some(Boolean))throw new Error('Choose at least one helper output');
 progress('Reading character and native animation layout…');const profile=await characterProfile(actor,{files,read}),{definition}=await animation(profile.actor),archives=[profile.archive,...await Promise.all(profile.paths.slice(1).map(read))],notes=[],batch=new ArtEditBatch({decode,progress,fitPortraits}),imported=new Map(),converted=new Map(),originals=new WeakMap(),counts={body:0,portrait:0,classPortrait:0,face:0,standing:0,aura:0,mask:0},mapped=[];
 if(bodyPNGs.length>profile.sheets.length&&bodyPNGs.slice(profile.sheets.length).some(Boolean))throw new Error('Too many body sheets');
 for(let i=0;i<profile.sheets.length;i++)if(bodyPNGs[i]){const asset=profile.sheets[i],p=ownPalette(asset,palette);if(!p)throw new Error('Choose a shared palette for body import');const image=await readSpritePNG(bodyPNGs[i],p,{width:asset.width,height:asset.height,bpp:asset.bpp,colourMode});
  if(image.originalRGBA){converted.set(i,image);mapped.push(`Sheet ${i+1}: ${spriteConversionNote(image)}`);}
  if(image.width!=null&&(image.width!==asset.width||image.height!==asset.height))throw new Error(`Body sheet ${i+1} must stay ${asset.width} × ${asset.height}`);if(image.indices.some(n=>n>=2**asset.bpp))throw new Error('Palette indices exceed the native sprite bit depth');if(asset.sheet.indices.some(Boolean)&&!image.indices.some(Boolean))throw new Error('Body sheet is entirely transparent');imported.set(i,image.indices);
 }
 const suppliedHelpers = new Map();
 for (const [type, inputs] of [['aura', auraPNGs], ['mask', maskPNGs]]) {
  for (let sheet = 0; sheet < inputs.length; sheet++) {
   if (!inputs[sheet]) continue;
   const matches = profile.helpers.filter(helper => helper.type === type && helper.sheet === sheet);
   if (matches.length !== 1) throw new Error(`Cannot match ${type} PNG to body sheet ${sheet + 1}.`);
   const helper = matches[0];
   try {
    const image = await readRGBAPNG(inputs[sheet], {width: helper.width, height: helper.height});
    suppliedHelpers.set(type + ':' + sheet, image);
   } catch (error) {
    error.message = `${type === 'aura' ? 'Aura' : 'Mask'} sheet ${sheet + 1}: ${error.message}`;
    throw error;
   }
  }
 }
 const editedArchives=[];for(const archive of archives){progress('Updating '+archive.path+'…');const sheets=archive.assets.filter(a=>a.kind==='indexed');if(sheets.length!==profile.sheets.length)throw new Error('Related object has a different sheet layout: '+archive.path);const replacements=new Map();for(const [i,indices]of imported){const a=sheets[i],expected=profile.sheets[i];if(a.width!==expected.width||a.height!==expected.height||a.bpp!==expected.bpp)throw new Error('Related body dimensions differ: '+archive.path);await batch.indices(archive,a,indices,ownPalette(a,palette),archive.path+' · body '+(i+1));if(converted.has(i))originals.set(a,converted.get(i));replacements.set(a.id,{...a,sheet:{...a.sheet,indices}});counts.body++;}editedArchives.push({...archive,assets:archive.assets.map(a=>replacements.get(a.id)??a)});}
 const source=editedArchives[0];if(imported.size)notes.push(...frameWarnings(profile.archive,source,definition,palette));notes.push(...walkPoseWarnings(source,definition,palette));
 if(portraitPNG){const portraitImages=new Map(),portraitPixels=async asset=>{const key=asset.width+'x'+asset.height;if(!portraitImages.has(key))portraitImages.set(key,(await readRGBAPNG(portraitPNG,{width:asset.width,height:asset.height})).rgba);return portraitImages.get(key);};let assigned=0;for(const archive of archives){if(!portraitAll&&!/00\.dat$/i.test(archive.path))continue;const stem=archive.path.split('/').pop().replace(/\.dat$/i,'');for(const asset of archive.assets.filter(a=>a.kind==='texture'&&a.name.toLowerCase()===stem.toLowerCase())){const rgba=await portraitPixels(asset);await batch.rgba(archive,asset,rgba,archive.path+' · dialogue portrait');assigned++;counts.portrait++;}}if(!assigned)throw new Error('This object family has no existing dialogue portrait slot');notes.push(`Dialogue portrait supplied for ${assigned} existing object copies.`);for(const {archive,imageIDs}of await characterPortraitArchives(profile.actor,{all:portraitAll,read}))for(const asset of archive.assets.filter(a=>imageIDs.has(a.id))){const rgba=await portraitPixels(asset);await batch.rgba(archive,asset,rgba,archive.path+' · '+asset.name+' · class / unit menu portrait');counts.classPortrait++;}if(counts.classPortrait)notes.push(`The same supplied portrait updates ${counts.classPortrait} separate class / unit menu portrait copies.`);}else notes.push('No dialogue portrait supplied; the current portraits are retained.');
 if(aura||masks||suppliedHelpers.size)for(let ai=0;ai<archives.length;ai++){const archive=archives[ai],edited=editedArchives[ai],sheets=edited.assets.filter(a=>a.kind==='indexed');for(const asset of archive.assets.filter(a=>a.kind==='texture'&&/_(aura|mask)$/i.test(a.name))){const si=sheets.findIndex(a=>parent(a)===parent(asset));if(si<0)throw new Error('Cannot identify the body sheet for '+asset.name);const sheet=sheets[si];
   const type = /_aura$/i.test(asset.name) ? 'aura' : 'mask';
   const supplied = suppliedHelpers.get(type + ':' + si);
   if (supplied) {
    if (asset.width !== supplied.width || asset.height !== supplied.height) throw new Error('Related helper dimensions differ: ' + archive.path + ' / ' + asset.name);
    await batch.rgba(archive, asset, supplied.rgba, archive.path + ' · supplied ' + type + ' ' + (si + 1));
    counts[type]++;
    continue;
   }
   if(masks&&/_mask$/i.test(asset.name)){if(asset.width!==sheet.width||asset.height!==sheet.height)throw new Error('Mask dimensions do not match its native body sheet');await batch.rgba(archive,asset,maskFromSheet(artPixels(sheet,ownPalette(sheet,palette)),decode(asset)),archive.path+' · alpha mask '+(si+1));counts.mask++;}
   if(aura&&/_aura$/i.test(asset.name)){if(asset.width<=8&&asset.height<=8){continue;}const {pose}=poseFor(edited,definition,palette,{frame:si===0?frame:null,sheet:si}),fitted=fitAuraPose(pose,asset.width,asset.height);if(fitted.fitted&&ai===0)notes.push(`Aura sheet ${si+1}: large pose fitted to the native ${asset.width} × ${asset.height} silhouette canvas at ${(fitted.scale*100).toFixed(1)}%. Body size is unchanged.`);await batch.rgba(archive,asset,auraFromPose(fitted,asset.width,asset.height,{blur}),archive.path+' · aura '+(si+1));counts.aura++;}
  }}
 if(faces||pictures){names??=await actorNames();const extras=await characterExtraArchives(profile.actor,{faces,pictures,classes,names,read});for(const {archive,imageIDs}of extras)for(const asset of archive.assets.filter(a=>imageIDs.has(a.id))){const face=/face/i.test(asset.name),unitFace=/^com_unit_face_/i.test(asset.name),pi=unitFace?Number(/_([0-9]{2})$/.exec(asset.name)?.[1]??0):0,p=paletteFor?.(pi)??(pi===0?palette:null);if(!p&&source.assets.some(a=>a.kind==='indexed'&&!a.palettes?.length))throw new Error('Missing native palette '+pi+' for '+asset.name);const {pose}=poseFor(source,definition,p,{frame}),original=decode(asset),rgba=menuFromPose(pose,asset.width,asset.height,{mode:face?'face':'standing',headFraction,box:face?faceBox:null,...(face?{}:standingPlacement(pose,asset.width,asset.height,original)),template:original});await batch.rgba(archive,asset,rgba,archive.path+' · '+asset.name);counts[face?'face':'standing']++;}
  if(faces&&!counts.face)notes.push('No linked small face slots were found for this character.');if(pictures&&!counts.standing)notes.push('No class-change picture is linked by the current class table. No unrelated class picture was guessed.');}
 if (suppliedHelpers.size) notes.push(`Imported ${suppliedHelpers.size} supplied aura / mask sheets into the related object copies. All four supplied colour channels are used, including outlines and mask control values. Review the rebuilt textures for compression changes.`);
 notes.push(...mapped,`Processed ${counts.body} body sheets, ${counts.portrait} object portraits, ${counts.classPortrait} class / unit menu portraits, ${counts.face} small faces, ${counts.standing} standing pictures, ${counts.aura} auras and ${counts.mask} masks across the existing linked slots.`,`Standing pose: ${poseFor(source,definition,palette,{frame}).frame}. Face crop: ${Math.round(headFraction*100)}%. Review the generated face and feet alignment before using them.`,aura?'Generated aura uses the observed red/alpha silhouette convention. Native 8 × 8 placeholders are retained.':suppliedHelpers.size?'Aura slots without a supplied image keep their existing texture.':'Aura textures are retained.',masks?'Masks rebuilt from the new body: the game draws the body only inside its mask (blue/alpha follow the new outline; native red/green channels are kept).':suppliedHelpers.size?'Mask slots without a supplied image keep their existing texture.':'Alpha masks are retained: the game shows the body only inside the old outline, so a body with a different shape looks cut off. Turn on Alpha masks if the outline changed.','Native sheet dimensions, palette banks, animation layouts, texture names and resource slots are retained. BC7 texture compression is lossy.','Only this object family and linked menu images are included. Other character slots, alternate base names and embedded cutscene copies remain separate.');
 const result=await batch.finish();for(const preview of result.previews){const image=originals.get(preview.before);if(image){preview.originalImported=rgbaAsset(image.width,image.height,image.originalRGBA);preview.stats={...preview.stats,meanColourError:image.meanColourError};}}notes.push(...result.fitNotes);const motion={definition,palette,before:profile.sheets.map(a=>a.raw),after:profile.sheets.map(a=>result.previews.find(p=>p.before===a)?.after.raw??a.raw)};// what the small faces are cut from, so the dialog can show and move the face box
 let faceInfo=null;if(faces&&counts.face){const {pose}=poseFor(source,definition,palette,{frame}),auto=faceCrop(pose,headFraction),icon=result.previews.find(p=>/com_unit_face_/i.test(p.label));if(auto)faceInfo={pose:{rgba:pose.rgba,width:pose.width,height:pose.height},auto:{x:auto.x0,y:auto.y0,w:auto.x1-auto.x0,h:auto.y1-auto.y0},box:faceBox,icon:icon?{width:icon.after.width,height:icon.after.height}:null};}
 return {face:faceInfo,title:batchOnly?'Batch character helpers':'Character import',summary:`${profile.actor}: ${result.previews.length} changed images across ${result.files.length} rebuilt archives (${archives.length} related object files checked).`,notes,...result,counts,actor:profile.actor,motion};
}
