import {isXlce,parseXlce,view} from '../lib/pakd.js';

export const directions = ['East', 'South', 'West', 'North'];
const steps = [[1,0],[0,1],[-1,0],[0,-1]];

export function areaTiles(facing, x, y) {
  if (!steps[facing] || ![x,y].every(v=>Number.isInteger(v) && v>=0 && v<255)) return [];
  const across=steps[(facing+3)%4], back=steps[(facing+2)%4];
  return Array.from({length:12}, (_,i)=>({x:x+i%4*across[0]+Math.floor(i/4)*back[0],
    y:y+i%4*across[1]+Math.floor(i/4)*back[1],deployment:true}));
}

function table(dat, index, width) {
  const bytes=dat?.pakd.entries[index]?.data;
  if (!bytes || !isXlce(bytes)) return null;
  const parsed=parseXlce(bytes);
  return parsed.rowSize===width && view(bytes).getUint32(8,true)+width*parsed.count<=bytes.length ? parsed : null;
}
export function deploymentTables(dat) {
  const stages=table(dat,17,230), areas=table(dat,45,12);
  if (!stages || !areas) return null;
  return {stages,areas};
}
export function deployment(tables, context) {
  const stage=context?.stage, map=context?.mapNumber;
  if (!tables || !Number.isInteger(stage) || stage<1 || stage>=tables.stages.count ||
      !Number.isInteger(map) || map<0 || map>=tables.areas.count) return null;
  const facing=tables.stages.row(stage)[14], corners=tables.areas.row(map).slice(0,8);
  return {stage,map,facing,corners};
}
export function activeTiles(area) {
  return area ? areaTiles(area.facing,area.corners[area.facing*2],area.corners[area.facing*2+1]) : [];
}
// Generated stages are built at Apply time. The editor may still hold their base archive.
export function previewDeployment(tables,context) {
  if (!context || context.sourceStage == null) return deployment(tables,context);
  const source=deployment(tables,{stage:context.sourceStage,mapNumber:context.sourceMapNumber});
  if (!source) return null;
  const override=context.startingArea;
  if (override) {
    source.facing=override.facing;
    source.corners.set([override.x,override.y],2*override.facing);
  }
  return {...source, stage:context.stage, map:context.mapNumber};
}
export function sharedStages(tables, catalog, map, facing) {
  const stages=new Set();
  for (const key of new Set([...Object.keys(catalog.links.battles), ...catalog.encounters.keys()])) {
    for (const c of catalog.battleContexts({key})) {
      if (c.mapNumber===map && previewDeployment(tables,c)?.facing===facing) stages.add(c.stage);
    }
  }
  return [...stages].sort((a,b)=>a-b);
}
export function setArea(tables, initial, facing, x, y, grid) {
  const current=deployment(tables,{stage:initial.stage,mapNumber:initial.map});
  const at=facing*2;
  if (!current || current.facing!==initial.facing || current.corners[at]!==initial.corners[at] || current.corners[at+1]!==initial.corners[at+1])
    throw new Error('The starting area changed while this panel was open. Reopen the battle before saving.');
  const tiles=areaTiles(facing,x,y);
  if (!tiles.length || !tiles.every(p=>grid?.tileAt(p.x,p.y))) throw new Error('All 12 starting tiles must be on this map.');
  if (current.facing===facing && current.corners[at]===x && current.corners[at+1]===y) return false;
  const row=tables.areas.row(initial.map);
  row[at]=x; row[at+1]=y; tables.stages.row(initial.stage)[14]=facing;
  return true;
}

