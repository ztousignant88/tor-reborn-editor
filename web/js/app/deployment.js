import {activeTiles,areaTiles,previewDeployment,deploymentTables,directions,setArea,sharedStages} from '../game/deployment.js';
import {battleData,touchBattleData} from '../game/battledata.js';
import {FIELD,readField} from '../game/entryunit.js';

export class DeploymentPanel {
  constructor(host, redraw, changed, readOnly) {
    Object.assign(this,{host,redraw,changed,readOnly});
    this.tiles=[];
  }
  clear() {
    this.revision=(this.revision||0)+1; this.host.replaceChildren(); this.tiles=[]; this.drop=null;
  }
  async show(doc, context, grid, catalog) {
    this.clear();
    const revision=this.revision;
    if (!context || !grid || catalog.chosenMap(doc)!==context.map) return;
    let tables;
    try { tables=deploymentTables((await battleData()).dat); }
    catch (error) { if (revision===this.revision) this.host.textContent='Deployment table unavailable. '+error.message; return; }
    if (revision!==this.revision) return;
    if (doc.key==='entry_unit_424' && context.stage===141 && context.mapNumber===63) {
      this.host.textContent='This stage is also linked to map 62. Its recorded starting area fits map 62. Select that recorded use to edit deployment.';
      return;
    }
    const generated=catalog.encounters.has(doc.key);
    const initial=previewDeployment(tables,context);
    if (!initial) {this.host.textContent='No deployment record for this map and stage.'; return;}
    this.tiles=activeTiles(initial);
    this.redraw();
    const panel=document.createElement('details');
    panel.innerHTML='<summary>Player starting area</summary><fieldset class="others-settings"><label>Army faces <select></select></label> <label>Corner X <input type="number" min="0" max="254" step="1"></label> <label>Corner Y <input type="number" min="0" max="254" step="1"></label> <button type="button" data-place>Place corner on map</button><p class="hint" data-status></p><button type="button" data-apply>Apply starting area</button></fieldset>';
    this.host.append(panel);
    const controls=panel.querySelector('fieldset'), select=panel.querySelector('select');
    const [cx,cy]=panel.querySelectorAll('input'), place=panel.querySelector('[data-place]'),save=panel.querySelector('[data-apply]'),note=panel.querySelector('[data-status]');
    controls.disabled=this.readOnly() || generated;
    directions.forEach((s,i)=>select.add(new Option(s,i)));
    if (!directions[initial.facing]) select.add(new Option('Stored direction '+initial.facing,initial.facing));
    select.value=initial.facing;
    if (initial.pspFacing!=null) select.options[0].disabled=true;
    const cancelPlace=()=>{this.drop=null;place.textContent='Place corner on map';};
    const preview=()=>{
      const d=Number(select.value), x=cx.valueAsNumber, y=cy.valueAsNumber;
      this.tiles=areaTiles(d,x,y);
      const valid=this.tiles.length && this.tiles.every(p=>grid.tileAt(p.x,p.y));
      const moved=x!==initial.corners[2*d] || y!==initial.corners[2*d+1];
      const warnings=[];
      if (!this.tiles.length) warnings.push('No starting area in this direction. Choose a corner to define it.');
      else if (!valid) warnings.push('The starting area extends off this map.');
      if (doc.unitSlots().some(slot=>{const r=doc.row(slot);return readField(r,FIELD.team)===2 && readField(r,FIELD.appears)===1 &&
        this.tiles.some(p=>p.x===readField(r,FIELD.x)&&p.y===readField(r,FIELD.z));})) warnings.push('An enemy starts inside this area.');
      const others=generated ? [] : sharedStages(tables,catalog,initial.map,d).filter(s=>s!==initial.stage);
      if (others.length) warnings.push('Moving this corner also changes stage'+(others.length>1?'s ':' ')+others.join(', ')+'.');
      warnings.push('Facing is stored on stage '+initial.stage+'. The corner is shared by map '+initial.map+' for that facing.');
      if (initial.pspFacing!=null) warnings.push('This PSP random battle is restored by the PSP Random Battles mod. It starts facing '+directions[initial.pspFacing]+' (the PSP side) unless you set another side here. East can’t be kept: the mod reads it as not set.');
      if (generated) warnings.push(context.custom ? 'Edit this event’s starting area in Others → World Map.' : 'This built-in encounter inherits its template starting area.');
      note.textContent=warnings.join(' ');
      save.disabled=!valid || !(moved || initial.facing!==d);
      this.redraw();
    };
    const loadCorner=()=>{const d=Number(select.value);[cx,cy].forEach((input,i)=>{const v=initial.corners[2*d+i];input.value=v<255?v:'';});preview();};
    select.onchange=loadCorner; cx.oninput=cy.oninput=preview;
    place.onclick=()=>{if (this.drop) {cancelPlace();preview();return;}
      place.textContent='Cancel map placement';
      note.textContent='Drag the outlined area to move it, or click an empty tile to place its corner.';
      this.drop=(tile,start)=>{
        if (!tile) return;
        const grabbed=start && this.tiles.some(p=>p.x===start.x && p.y===start.y);
        const x=grabbed ? cx.valueAsNumber+tile.x-start.x : tile.x;
        const y=grabbed ? cy.valueAsNumber+tile.y-start.y : tile.y;
        cx.value=x; cy.value=y; cancelPlace(); preview();
      };
    };
    panel.ontoggle=()=>{if (!panel.open) {cancelPlace(); select.value=initial.facing;loadCorner();}};
    save.onclick=async()=>{
      if (this.readOnly() || generated) return;
      try {
        const data=await battleData();
        if (this.revision!==revision) return;
        if (setArea(deploymentTables(data.dat),initial,Number(select.value),cx.valueAsNumber,cy.valueAsNumber,grid)) {
          touchBattleData(); this.changed();
          await this.show(doc,context,grid,catalog);
          this.host.querySelector('details').open=true;
        }
      } catch(e) {note.textContent=e.message;}
    };
    loadCorner();
  }
}

