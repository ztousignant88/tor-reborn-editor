import {decompressMlz, parseEfx} from '../lib/efx.js';
import {loadSpellEffects} from './spelleffects.js';
import {source} from './source.js';

const view = bytes => new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
const sequence = new Set([0x600, 0x610, 0x620]);
export const VISUAL_CALL_LIMIT = 31;
const magicKey = animation => 'm' + String(animation - 609).padStart(4, '0');
export const visualPath = animation => animation < 609 ? 'effect/global/common/c_all.efz' : 'effect/global/magic/' + magicKey(animation) + '.efz';
export const bindingAt = (row, at = 0x84) => ({animation: view(row).getUint16(at, true), variant: row[at + 2]});
export const rootOf = (indices, binding) => (binding.animation < 609 ? indices[binding.animation] : 1) + binding.variant;

function records(bytes) {
  const v = view(bytes), list = [];
  if (v.getUint32(12, true) !== bytes.length) throw Error('Invalid effect bank length');
  for (let at = 16; at < bytes.length;) {
    const size = v.getUint32(at, true);
    if (size < 16 || size % 16 || at + size > bytes.length || v.getUint16(at + 4, true) !== 256) throw Error('Invalid effect record');
    list.push({at, size, op:v.getUint16(at + 6, true), owner:v.getUint16(at + 12, true)});
    at += size;
  }
  return list;
}

export function newBinding(indices, donor, id) {
  if (id > 65535) throw Error('This effect bank is full');
  const base = donor.animation < 609 ? indices[donor.animation] : 1;
  if (id >= base && id - base <= 255) return {animation:donor.animation, variant:id-base};
  if (donor.animation < 609) {
    const animation = indices.findIndex((start,i) => i < 609 && id >= start && id - start <= 255);
    if (animation >= 0) return {animation, variant:id-indices[animation]};
  }
  throw Error('The next sequence cannot be addressed by an ordinary caster variant in this bank');
}

export function bindVisual(row, binding, indices, scope='matching') {
  const out = row.slice(), original = bindingAt(row);
  for (const at of [0x84, 0xae]) {
    const old = bindingAt(row,at);
    if (at === 0xae && scope !== 'all' && (scope === 'primary' || old.animation !== original.animation || old.variant !== original.variant)) continue;
    const xl = row[at+3];
    if (scope === 'all' || xl === old.variant) out[at+3] = 255;
    else if (xl < 128 && old.animation !== binding.animation) {
      const sameBank = visualPath(old.animation) === visualPath(binding.animation);
      const shift = rootOf(indices,{animation:old.animation,variant:xl}) - rootOf(indices,{...binding,variant:0});
      if (!sameBank || shift < 0 || shift > 127) throw Error('This spell has a separate XL animation. Choose all versions to replace it explicitly.');
      out[at+3] = shift;
    }
    view(out).setUint16(at,binding.animation,true);
    out[at+2] = binding.variant;
  }
  return out;
}

// Input is a raw LZ4 block behind the native MLZ0 header. Keep the last five
// bytes literal so both the original game decoder and independent readers accept it.
export function encodeEffectBank(raw) {
  const bytes = new Uint8Array(16 + raw.length + Math.ceil(raw.length / 255));
  bytes.set([77,76,90,48]); view(bytes).setUint32(4,raw.length,true);
  const recent = new Int32Array(65536).fill(-1), dv = view(raw);
  let out = 8, pos = 0, anchor = 0;
  const length = n => {while(n >= 255) {bytes[out++] = 255; n -= 255;} bytes[out++] = n;};
  function literals(end, match) {
    const n = end-anchor;
    bytes[out++] = (Math.min(n,15)<<4) | Math.min(match,15);
    if (n>=15) length(n-15);
    bytes.set(raw.subarray(anchor,end),out); out+=n;
  }
  while (pos <= raw.length-12) {
    const word = dv.getUint32(pos,true), hash = Math.imul(word,2654435761)>>>16;
    const prev = recent[hash]; recent[hash]=pos;
    if (prev<0 || pos-prev>65535 || dv.getUint32(prev,true)!==word) {pos++; continue;}
    let n=4;
    while (pos+n < raw.length-5 && raw[prev+n]===raw[pos+n]) n++;
    literals(pos,n-4);
    const offset=pos-prev; bytes[out++]=offset&255; bytes[out++]=offset>>>8;
    if (n>=19) length(n-19);
    pos+=n; anchor=pos;
  }
  literals(raw.length,0);
  return bytes.slice(0,out);
}

// Track/event identities correspond to the original scheduler record and ordinal.
// Call edits retain attachment flags and all opaque operands from the donor event.
export function cloneVisual(raw, from, id, edits = new Map()) {
  const chunks = records(raw), own = chunks.filter(c=>sequence.has(c.op) && c.owner===from);
  if (own.filter(c=>c.op===0x600).length!==1 || chunks.some(c=>sequence.has(c.op)&&c.owner===id)) throw Error('Missing donor or occupied sequence ID');
  const copies=[];
  const beforeCalls=new Map(), afterCalls=new Map();
  for (const c of own) {
    let chunk=raw.slice(c.at,c.at+c.size), dv=view(chunk);
    dv.setUint16(12,id,true);
    if (c.op===0x620 && chunk[16]===2) {
      const page=chunk[14], key=page+'/'+chunk[15], changes=edits.get(key);
      const count=chunk[44], end=48+20*count;
      if (end>chunk.length) throw Error('Unsupported command track layout');
      let originalCalls=0, editedCalls=0;
      for (let i=0;i<count;i++) {
        if (chunk[48+i*20]!==13) continue;
        originalCalls++;
        editedCalls+=changes?.has(i)?changes.get(i).length:1;
      }
      beforeCalls.set(page,(beforeCalls.get(page)??0)+originalCalls);
      afterCalls.set(page,(afterCalls.get(page)??0)+editedCalls);
      if (changes) {
        const events=[];
        if (dv.getUint32(8,true)!==chunk.length-16) throw Error('Unsupported command track layout');
        for(let i=0;i<count;i++) {
          const event=chunk.slice(48+i*20,68+i*20);
          if (!changes.has(i)) {events.push(event); continue;}
          if (event[0]!==13) throw Error('Only visual child calls can be edited');
          for (const cue of changes.get(i)) {
            const window=dv.getInt32(40,true)-dv.getInt32(36,true);
            if (!Number.isInteger(cue.time)||cue.time<0||cue.time>65535||(cue.time>window && cue.time!==view(event).getUint16(2,true))) throw Error('Cue falls outside its command track');
            if (![cue.child,cue.selector].every(n=>Number.isInteger(n)&&n>=0&&n<=65535)) throw Error('Invalid visual component');
            const copy=event.slice(), ev=view(copy);
            ev.setUint16(2,cue.time,true); ev.setInt32(4,cue.child,true); ev.setInt32(12,cue.selector,true); events.push(copy);
          }
        }
        if(events.length>255) throw Error('A command track holds up to 255 events');
        // Existing native commands are already in execution order. Only retimed
        // cues may cross them. Stable sorting preserves ties and completion calls.
        const time=event=>view(event).getUint16(2,true);
        if(events.some((e,i)=>i>0&&time(e)<time(events[i-1]))){
          for(let i=1;i<count;i++) if(dv.getUint16(50+i*20,true)<dv.getUint16(30+i*20,true)) throw Error('This native track uses a special command order. Choose a different track for retiming.');
          events.sort((a,b)=>time(a)-time(b));
        }
        const tail=chunk.subarray(end), total=48+events.length*20+tail.length;
        const next=new Uint8Array(Math.ceil(total/16)*16); next.set(chunk.subarray(0,48));
        next[44]=events.length; events.forEach((event,i)=>next.set(event,48+i*20));
        next.set(tail,48+events.length*20); const w=view(next);
        w.setUint32(0,next.length,true); w.setUint32(8,next.length-16,true); chunk=next;
      }
    }
    copies.push(chunk);
  }
  for (const [page,count] of afterCalls) {
    if (count>Math.max(VISUAL_CALL_LIMIT,beforeCalls.get(page))) {
      throw Error(`Animation page ${page} supports up to ${VISUAL_CALL_LIMIT} visual calls. Remove a component before adding another.`);
    }
  }
  const last=chunks.filter(c=>sequence.has(c.op)).at(-1), at=last.at+last.size;
  const added=copies.reduce((sum,c)=>sum+c.length,0);
  if(raw.length+added>64*1024*1024)throw Error('This effect bank exceeds the supported decompressed size');
  const result=new Uint8Array(raw.length+added);
  result.set(raw.subarray(0,at)); let cursor=at;
  for(const c of copies){result.set(c,cursor);cursor+=c.length;}
  result.set(raw.subarray(at),cursor); view(result).setUint32(12,result.length,true);
  return result;
}

export class VisualBanks {
  constructor(){this.files=new Map();this.names={};}
  get dirty(){return [...this.files.values()].some(f=>f.dirty);}
  async file(animation) {
    const path=visualPath(animation);
    if(!this.files.has(path)){
      const dat=await source.read(path,undefined,true);
      if(!dat.scope||!dat.revision)throw Error('Reopen the project in the updated editor to track this animation bank');
      const raw=decompressMlz(dat.bytes);
      if(!this.files.has(path)) this.files.set(path,{path,dat:{...dat,originalSize:dat.size},raw,lib:parseEfx(raw),dirty:false});
    }
    return this.files.get(path);
  }
  async draft(donor, edits, table) {
    const bank=await loadSpellEffects(), file=await this.file(donor.animation);
    // A different mod can reserve a future root in an action row before its
    // resource arrives. Appending metadata there would change that action too.
    const reserved=new Set();
    if(table)for(let i=0;i<table.count;i++)for(const at of [0x84,0xae]){
      const row=table.row(i), b=bindingAt(row,at);
      if(visualPath(b.animation)!==file.path)continue;
      reserved.add(rootOf(bank.indices,b));
      if(row[at+3]<128)reserved.add(rootOf(bank.indices,{...b,variant:row[at+3]}));
    }
    let id=Math.max(...file.lib.metas.keys())+1;
    while(reserved.has(id))id++;
    const binding=newBinding(bank.indices,donor,id);
    const raw=cloneVisual(file.raw,rootOf(bank.indices,donor),id,edits);
    return {file,base:file.raw,binding,donor,id,raw,lib:parseEfx(raw)};
  }
  commit(draft, name) {
    if(draft.base!==draft.file.raw) throw Error('This bank changed. Reopen the animation editor.');
    if(!name?.trim()||name.trim().length>80)throw Error('Give the new visual a name of up to 80 characters');
    const entry={name:name.trim(),...draft.binding,source:draft.donor.animation+'/'+draft.donor.variant};
    (draft.file.newNames??={})[draft.id]=entry;
    (this.names[draft.file.path]??={})[draft.id]=entry;
    Object.assign(draft.file,{raw:draft.raw,lib:draft.lib,dirty:true});
  }
  async bank(draft) {
    const base=await loadSpellEffects(), result={...base,magic:new Map(base.magic)};
    for(const file of this.files.values()){
      if(!file.dirty && file!==draft?.file && !file.edited)continue;
      const lib=file===draft?.file?draft.lib:file.lib;
      if(file.path===visualPath(0)){result.lib=lib;continue;}
      const key=file.path.split('/').pop().slice(0,-4);
      const item={key,lib,generators:new Map(),elements:new Map(),textures:new Map(),models:new Map(),shapes:new Map()};
      const pending=Promise.resolve(item); pending.resolved=item; result.magic.set(Number(key.slice(1)),pending);
    }
    return result;
  }
  writes(){return [...this.files.values()].filter(f=>f.dirty).map(f=>({path:f.path,dat:f.dat,originalSize:f.dat.originalSize,bytes:encodeEffectBank(f.raw),visualNames:f.newNames}));}
  saved(){for(const f of this.files.values())if(f.dirty){f.dirty=false;f.edited=true;f.newNames={};}}
}
