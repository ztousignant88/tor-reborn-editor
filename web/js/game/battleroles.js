// The battle side, AI profile and forced guest withdrawal are independent.
export const SIDES = {
  guest: {label:'Guest', team:1, guest:false, ai:true, deathLine:true},
  player: {label:'Player controlled', team:1, guest:false, ai:false},
  enemy: {label:'Enemy', team:2, guest:false, ai:true},
  guestFlees: {label:'Guest who flees', team:1, guest:true, ai:true, retreat:true},
  enemyFlees: {label:'Enemy who flees', team:2, guest:false, ai:true, retreat:true},
  guestJoins: {label:'Guest who joins if alive', team:1, guest:false, ai:true, recruit:true, deathLine:true},
  enemyJoins: {label:'Enemy who joins if alive', team:2, guest:false, ai:true, recruit:true},
};

export function populateBattleRoles(select) {
  select.replaceChildren(...Object.entries(SIDES).map(([id, role]) => new Option(role.label, id)));
  select.title = 'Named guests in story battles speak at zero HP. Fleeing guests retreat at low HP. A surviving recruit speaks before offering to join. Edit their line under Cutscenes → Dialogue → Recruitment dialogue. For an enemy recruit, choose a victory objective you can complete while they live.';
}
