import {source}from '../game/source.js';
import {randomBattleDefaults,randomBattleValuesChanged,CARD_CONDITION,HIDDEN_CONDITIONS} from '../game/randombattles.js';
import {ConditionsData} from '../game/battleconditions.js';
import {CARD_REPLACEMENTS_DEFAULT,CARD_REPLACEMENTS_MAX,cardReplacementCounts} from '../game/cardobjectives.js';
import {createPicker} from '../ui/picker.js';
import { uiText } from '../ui/interface-language.js';
import {renderEnemyLevels} from './enemylevels.js';
import {classExperienceDefaults,classExperienceChanged} from './classlevels.js';
import {cardOptions} from '../game/buffcards.js';
import {renderStartingStatuses, startingStatusDefaults, startingStatusesEnabled, startingStatusesChanged} from './startingstatus.js';
import {attachHelp} from './fieldhelp.js';
const stealRewards = {
 steal:'a random piece of equipped gear', weapon:'an equipped weapon', armor:'equipped body armor',
 shield:'an equipped shield', helmet:'an equipped helmet', gauntlet:'equipped gauntlets',
 boots:'equipped boots', accessory:'an equipped accessory', loot:'an eligible item from the target’s drop list',
 gold:'Goth from the target',
};
const weaponBalanceHelp = {
 dexPerPoint:'How many points of DEX difference add or subtract one percentage point from the base chance. The thief’s advantage raises the chance and a disadvantage lowers it.',
 dexLimit:'Caps how many percentage points DEX can add or subtract. Set this to 0 to use the base chance even when DEX differs.',
 gothPerLevel:'Multiplied by the target’s effective level to get the reward. For example, 100 gives 3,000 Goth from a level 30 enemy. Set to 0 to disable the reward.',
 trapLevelDamage:'Adds this much damage for each effective level of the unit placing the trap. The game combines it with the DEX contribution when the trap is placed.',
 trapDexPercent:'Adds this percentage of the caster’s derived DEX to the trap damage, rounded down. For example, 150% of 80 DEX adds 120 damage.',
 trapDamageCap:'Caps the combined level and DEX damage. The trap stores the resulting damage when it is placed.',
 trapHeight:'Limits the elevation difference to the adjacent tile when placing or disarming a trap. Set to 0 for targets at the same elevation only.',
 detectRadius:'Counts horizontal and vertical tiles from the caster to a hidden trap. A value of 128 covers the whole map.',
 explodingAmmo:'Throwing weapons consumed per Exploding Throw cast, even when the blast hits several enemies.',
 thunderAmmo:'Throwing weapons consumed each time Thunder Bolt is used.',
 tripleAmmo:'Throwing weapons consumed for each individual shot. With 5 weapons and a cost of 2, Triple Throw can fire at most twice.',
 tripleLimit:'Maximum shots against one enemy. Available ammunition can reduce the number of shots.',
 rainAmmo:'Throwing weapons consumed for each enemy included in the attack. Available ammunition limits how many enemies can be targeted.',
 rainLimit:'Maximum distinct enemies that can be targeted in the area. Each enemy receives at most one throw, subject to ammunition.',
};
const emptyCards=()=>[0,0,0,0];
const battleLimitOption=['expandedBattleLimit','Expanded Battle Limit (62 units)','Raises the battle limit from 30 to 62 slots, including player deployment, allies and enemies. The Battles editor uses the larger limit. Battle Suspend is disabled in battles using the extra slots. Turning this off also turns off The Final Showdown and The Walking Dead.'];
const overworldEncounterOptions=[
 ['finalShowdown','The Final Showdown','Adds a fight east of Phorampa with 50 bosses and 12 deployment slots.'],
 ['walkingDead','The Walking Dead','Adds a fight west of Phorampa. Human Nybeth leads 50 enemies, including the undead versions of Leonar, Gildas, Xaebos, Hektor, Cassandra and Moldova.'],
];
const oneTimeBattleOptions=overworldEncounterOptions.map(([key,title])=>[
 key+'OneTime',`${title} · One-time battle`,'A victory clears this encounter and changes its map marker. You can retry if you leave before winning.'
]);
const expandedBattleOptions=[battleLimitOption,...overworldEncounterOptions,...oneTimeBattleOptions];
const battleOptionControl=([key,title,help],value,disabled)=>`<label class="menu-mod-option"><input type="checkbox" data-expanded-battle="${key}" ${value[key]?'checked':''} ${disabled?'disabled':''}><span><b>${title}</b><small>${help}</small></span></label>`;
const options=[
 ['disableBuffCardSpawns','Disable battlefield card spawns','Stops recurring battlefield card spawns and cards from destroyed objects. Scripted cards and starting cards still apply. Restart and enter a fresh battle.'],
 ['aiChoices','Buff / Debuff Auto Battle buttons','Adds a cyan Buff button (AI 113) and a purple Debuff button (AI 114) to Auto Battle. Adds either profile if it is missing and keeps existing profile edits.'],
 ['chariot','Chariot from the start','Makes Chariot available before its normal story unlock. Normal turn history and battle restrictions still apply.'],
 ['fastForward','Five-speed fast-forward','Uses the existing speed button: Normal → Fast → Fast+ → Faster → Turbo. Press F3 to return to Normal. Press F4 to toggle 5× timing throughout the game, including the title screen and menus. The extra timing steps are 2×, 3× and 5× on top of native Fast.'],
 ['autoBattle','Auto Battle from the start','Makes the native AI control menu available early. It does not change AI profiles or automatically enable AI.'],
 ['guestPlayerControl','Player-controlled guests','Allied guests start battles under your control and keep their guest status for story events. Takes effect when units enter battle. Versus teams still use their assigned AI.'],
 ['expandedLoadout','Enable eight skill and spell slots','Adds slots 5–8 to Skills and Spells in the battle roster. In game, units can equip and use up to eight of each.'],
 ['unionLevel','Remove the story level cap','Uses the native overall maximum, normally level 50, and hides the world-map Union Level badge. Battle level sync is separate.'],
 ['battleLevelSync','Disable battle level sync','Keeps unit levels and equipment stats at their normal values and hides the Level Sync control on the formation screen. Start the battle fresh after changing this option.'],
 ['skipChapterVideos','Skip chapter videos','Automatically skips chapter transition movies. Prologue, title movies and gallery replays remain. This option still needs an in-game chapter transition check.'],
 ['aiStatus','AI status scoring: new AI behaviours','Lets the AI value status spells. The game scores every status effect as zero in its look-ahead, so status weights have no effect; this fixes that for AI numbers 113 and up only: the AI Plus behaviours and any profile duplicated in the AI editor. The original AI plays exactly as before. Records the AI’s scores in menu-mods.log next to the game.'],
 ['aiStatusAll','AI status scoring: every AI','Applies the same fix to every AI number, the original profiles included, so stock enemies and AI allies weigh buffs and ailments by their existing weights. Covers the new behaviours too.'],
 ['aiEnemyMpRecovery','Enemy MP recovery fallback','If an enemy would pass its action and lacks MP for an equipped spell or skill, it can use an MP-restoring item it carries. Useful on opening turns and later when low on MP.'],
 ['aiDefaultBuffWeight','Default buff weight','Uses 25 for zero beneficial-status weights across all AI profiles. Lets the AI score eligible buffs on its own side.'],
 ['aiDefaultHealingWeights','Default HP healing weights','Uses 25 for zero HP healing weights across all AI profiles. The game still checks how much healing the target needs.'],
 ["offhandDamageFix", "Two-handed weapon and empty offhand fix", "Uses the main-hand weapon for affected spells and special attacks when the game selects an empty offhand."],
 ["armorResistanceFix", "Armor physical resistance fix", "Uses the incoming attack’s crushing, slashing or piercing type to choose the defender’s physical resistance."],
 ["pspSpriteFilter", "Enable Retro Sprite Mod", "Filters Reborn’s sprites and scenery to look like the PSP version."],
 ["genericClassBodies", "Generic units in special-character classes", "Stops the crash when a generic unit uses a class made for named characters, such as Death Knight, Dark Bishop or a Knight Commander. Each class borrows the sprite (and, if it has none, the portrait) of the story character it was made for: a generic Death Knight looks like Leonar. Named characters keep their own look, each class keeps its palette, and classes no story character uses stay unavailable to generics."],
 ["liftThrow","Lift and Throw","Lift an adjacent ally or enemy for free. Move before or after lifting. Throw uses your action and replaces Wait. Back undoes a later move first, then puts the unit down. Blue arcs mark valid landings, including downhill throws beyond the gold area. Steadfast and Leaden prevent pickup. Avoid rewinding or suspending while carrying a unit. Steam 1.0.8.0 only."],
 ["floatHoverFix", "Floating races keep their hover with Fly or Teleport", "Ghosts, faeries and gremlins (and Wraiths, Duinshees and Incubi) keep floating one step above the ground when equipment gives them Fly or Teleport. They still move with Fly or Teleport. Statuses that ground them, such as Leaden, still do."],
 ["gremlinFly", "Gremlins fly", "Gremlins and Incubi move with Fly by default and keep their hover. A Teleport item still upgrades them, following the game's Teleport > Fly > Float order. Applies to every gremlin, enemies included."],
 ["faerieFly", "Faeries fly", "Faeries and Duinshees move with Fly by default and keep their hover. A Teleport item still upgrades them, following the game's Teleport > Fly > Float order. Applies to every faerie, enemies included."],
 ["ghostTeleport", "Ghosts teleport", "Ghosts and Wraiths move with Teleport by default and keep their hover. Teleport outranks Fly in the game's order, so a Fly item doesn't change them. Applies to every ghost, enemies included."],
 ["lizardmanAgile", "Lizardmen are Agile 3/4", "Every lizardman (Blood Gavials included) moves with Agile 3/4 instead of its class's walking type. Flying, floating or teleporting units keep those, and movement items still apply. Applies to enemies too."],
 ["lamiaAgile", "Lamias are Agile 3/4", "Every lamia (Gorgons included) moves with Agile 3/4 instead of its class's walking type. Flying, floating or teleporting units keep those, and movement items still apply. Applies to enemies too."],
 ["orcAgile", "Orcs are Agile 3/4", "Every orc (Uruks included) moves with Agile 3/4 instead of its class's walking type. Flying, floating or teleporting units keep those, and movement items still apply. Applies to enemies too."],
 ["skeletonAgile", "Skeletons are Agile 3/4", "Every skeleton (Wights included) moves with Agile 3/4 instead of its class's walking type. Flying, floating or teleporting units keep those, and movement items still apply. Applies to enemies too."],
 ["oneSexClasses", "One-sex classes", "A class whose Races-tab menu art is None for one sex (or race) is left out of that unit's Change Class list, instead of showing a placeholder picture. Use it for male-only or female-only classes: set the other sex's menu art to None. The stock game always has art where a class is allowed, so nothing else changes."],
 ["equipmentSecondSkillFix", "Second granted skill", "Lets equipment use its second granted skill. Fixes the item page crash, shows the skill beside the Battle Ability on the item page and in the shop with its own F1 help point and status icon, and lets the slot hold any skill number. Turns on automatically when any item in the project uses the second slot, because the item page crashes without it."],
 ["equipmentSkillTypes", "Equipment grants support and automatic skills", "Battle Ability and the second granted skill can also grant Support and Automatic skills, such as resist skills, Rampart Aura and Berserk, not only Passive ones. Skills with weapon or lore ranks stay out. When the unit already has a skill of the same line, only the higher tier counts. Off: equipment grants only what the game normally allows."],
 ["dorgaluaXLFix", "XL Dorgalua fix", "Prevents recruited XL Dorgalua from crashing the game on load and gives him access to Umbra, Exhalatio and Deathproof. Uses his native punch as a fallback for armed counterattacks to prevent the battle from freezing."],
];
const aiKeys=new Set(['aiStatus','aiStatusAll','aiChoices','aiEnemyMpRecovery','aiDefaultBuffWeight','aiDefaultHealingWeights']);
const bugFixKeys=new Set(['offhandDamageFix','armorResistanceFix','dorgaluaXLFix','genericClassBodies']);
const equipmentKeys=new Set(['equipmentSecondSkillFix','equipmentSkillTypes']);
const miscKeys=new Set(['liftThrow','floatHoverFix','gremlinFly','faerieFly','ghostTeleport','lizardmanAgile','lamiaAgile','orcAgile','skeletonAgile','oneSexClasses']);
const scopedOptions=scope=>options.filter(([key])=>(key==='pspSpriteFilter'?'psp-sprites':key==='expandedLoadout'?'expanded-loadout':aiKeys.has(key)?'ai':bugFixKeys.has(key)?'bug-fixes':miscKeys.has(key)?'misc':equipmentKeys.has(key)?'equipment':'menu')===scope);
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const enemyEquipmentOptions=[
 ['enemyRandomEquipment', 'Randomize enemy auto equipment', 'Rolls among eligible pieces at the highest available tier for each empty auto-equipment slot. Set matching minimum levels under Auto Loadouts → Equipment pool to give enemies more choices.', 5],
 ["enemyAutoGear", "Broaden the weapon and armor pool", "Adds weapons, shields and armor that allow multiple copies. The Heavenly General weapons and special movement gear have their own toggles.", 6],
 ["enemyAutoHeavenlyWeapons", "Add Heavenly General weapons", "Adds the 12 obtainable Heavenly General weapons at their equipment levels.", 9],
 ["enemyAutoRareGear", "Broaden pool with uniques", "Opens the wider weapon and armor pool and also adds gear marked Unique, such as the Ogre and Reeking sets.", 6],
 ["enemyAutoAccessories", "Add accessories to enemy loadouts", "Rolls for an empty accessory slot. Basic rings and necklaces unlock at 7, upgraded stat rings at 19, chokers and advanced rings at 34, and earrings at 45.", 6],
 ["enemyAutoMovement", "Allow flying and blink gear and the Crest of Fire", "Adds Cloud Shoes, Winged Boots, Sidhe Shoes, Ring of Clouds, Winged Ring, Sidhe Ring and the Crest of Fire. Movement rings unlock at 33 and the Crest of Fire at 50.", 6],
 ["enemyForceCrestOfFire", "Equip every enemy with the Crest of Fire", "From level 1, gives every enemy the Crest of Fire in its accessory slot, replacing any fixed accessory. Works with auto equipment off.", 7],
];
const enemyLoadoutOptions=[
 [
  "enemyFinishers",
  "Automatic enemy finishers",
  "Fills vacant finisher slots with moves the enemy can use with its weapon and proficiency. Existing finishers stay in place."
 ],
 [
  "enemyRandomSkills",
  "Fill empty enemy skill slots",
  "Fills vacant slots with random skills the enemy can learn, excluding weapon proficiencies, recruitment skills and duplicate skill families. With Expand Skill & Spell Slots enabled, this also fills slots 5–8. With Enemy Levels enabled, picks use the scaled level when combat starts."
 ],
 ["enemyRandomSpells", "Fill empty enemy spell slots", "Fills vacant slots with random scroll-backed spells from the enemy’s class spell set, including slots 5–8 when Expand Skill & Spell Slots is enabled. A spell becomes eligible at the level listed for its spell-set group. Existing spells stay in place. With Enemy Levels enabled, picks use the scaled level when combat starts."]
];
const proficiencyModes=[
 ['', 'Game default'],
 ['enemyProficiencyLevel', 'Match enemy level (max 40)'],
 ['enemyProficiency40', 'Always rank 40'],
];
const proficiencyMode=value=>proficiencyModes.find(([key])=>value[key])?.[0]??'';
const enemyItemCategories = [
 ['HP recovery', 'Mend Leaf and Mending Salve'],
 ['MP recovery', 'Magic Leaf and Magic Essence'],
 ['Buff items', 'Items that grant beneficial effects'],
 ['Debuff items', 'Items that inflict ailments or strip buffs'],
 ['Orbs', 'Elemental and Void Orbs'],
 ['Status removal', 'Cures such as Maca Antidote'],
];
const empty=()=>({version:1,pspSpriteFilter:false,guaranteedRecruit:false,disableBuffCardSpawns:false,cardObjectiveReplace:false,cardObjectiveReplacements:[...CARD_REPLACEMENTS_DEFAULT],fastForward:false,chariot:false,autoBattle:false,unionLevel:false,battleLevelSync:false,formationLimit:0,trapAiProfile:0,skipChapterVideos:false,aiStatus:false,aiStatusAll:false,aiChoices:false,aiEnemyMpRecovery:false,aiDefaultBuffWeight:false,aiDefaultHealingWeights:false,offhandDamageFix:false,armorResistanceFix:false,floatHoverFix:false,oneSexClasses:false,gremlinFly:false,faerieFly:false,ghostTeleport:false,lizardmanAgile:false,lamiaAgile:false,orcAgile:false,skeletonAgile:false,dorgaluaXLFix:false,equipmentSecondSkillFix:false,equipmentSkillTypes:false,genericClassBodies:false,modPreparation:false,equipmentSetBonuses:false,equipmentSetFreeSkills:false,specialClassChange:false,advancedBeastFamilies:false,genericSpecialRecruitment:false,proficiencyII:false,throwReborn:false,rougesReborn:false,pspSpellRuntime:false,enemyArcherRange:false,enemyLevelScaling:false,enemyFinishers:false,enemyProficiency40:false,enemyProficiencyLevel:false,enemyRandomSkills:false,enemyRandomSpells:false,enemyRandomEquipment:false,enemyAutoGear:false,enemyAutoRareGear:false,enemyAutoHeavenlyWeapons:false,enemyAutoAccessories:false,enemyAutoMovement:false,enemyForceCrestOfFire:false,enemyEquipmentOverrides:{},enemyItemPool:0,enemyLevelOffset:1,enemyProficiencySpread:0,levelCap99:false,...classExperienceDefaults()});
export class MenuMods{
 constructor(info,saved){
  this.info=info;this.saved=saved;this.value={...empty(),rivals:false,rivalOmissions:structuredClone(info.rivalOmissions),rivalRules:Object.fromEntries(Object.entries(info.rivalLimits??{}).map(([k,v])=>[k,v[0]])),versusEnabled:false,rushMode:false,multiplayer:false,liftThrow:false,guestPlayerControl:false,expandedLoadout:false,pspActionSkills:false,pspResourceSkills:false,pspSupportSkills:false,pspLoremasterSkills:false,pspAugmentSkills:false,pspLoreEquipment:false,pspAugmentEquipment:false,pspResistSkills:false,...Object.fromEntries(expandedBattleOptions.map(([key])=>[key,false])),...startingStatusDefaults(),randomEncounters:false,randomEncounterValues:randomBattleDefaults(),...saved?.settings};this.original=JSON.stringify(this.value);
  this.communityGroups=structuredClone(saved?.communityClassGroups??[]);
  this.originalGroups=JSON.stringify(this.communityGroups);
  this.builtinClassGroupOverrides=structuredClone(saved?.builtinClassGroupOverrides??{});
  this.savedBuiltinClassGroupOverrides=structuredClone(this.builtinClassGroupOverrides);
  this.equipmentSets=structuredClone(saved?.communityEquipmentSets??[]);
  this.originalSets=JSON.stringify(this.equipmentSets);
  this.savedSpellSets=saved?.communitySpellSets??[];
  this.spellSets=structuredClone(this.savedSpellSets);
  this.savedSkillSets=saved?.communitySkillSets??[];
  this.skillSets=structuredClone(this.savedSkillSets);
  this.savedEquipmentPermissions=saved?.communityEquipmentPermissions??[];
  this.equipmentPermissions=structuredClone(this.savedEquipmentPermissions);
  this.savedCustomPeople=saved?.customPeople;
  this.customPeople=structuredClone(this.savedCustomPeople);
  this.stockShopHiringRoster=structuredClone(saved?.stockShopHiringRoster??[]);
  this.savedShopHiringRoster=saved?.shopHiringRoster??[];
  this.shopHiringRoster=structuredClone(this.savedShopHiringRoster);
  this.savedShopHiringPlan=saved?.shopHiringPlan??null;
  this.shopHiringPlan=structuredClone(this.savedShopHiringPlan);
 }
 static async load(info){try{return new MenuMods(info,info.menuModsVersion?await source.menuMods():null);}catch(e){return new MenuMods(info,{error:e.message});}}
 setScope(info){this.info=info;}
 get supported(){return !!this.info.menuModsVersion;}
 get savedVersusEnabled(){return !!JSON.parse(this.original).versusEnabled;}
 get groupsDirty(){return JSON.stringify(this.communityGroups)!==this.originalGroups;}
 get builtinGroupsDirty(){return JSON.stringify(this.builtinClassGroupOverrides)!==JSON.stringify(this.savedBuiltinClassGroupOverrides);}
 get setsDirty(){return JSON.stringify(this.equipmentSets)!==this.originalSets;}
 get spellSetsDirty(){return JSON.stringify(this.spellSets)!==JSON.stringify(this.savedSpellSets);}
 get skillSetsDirty(){return JSON.stringify(this.skillSets)!==JSON.stringify(this.savedSkillSets);}
 get equipmentPermissionsDirty(){return JSON.stringify(this.equipmentPermissions)!==JSON.stringify(this.savedEquipmentPermissions);}
 get peopleDirty(){return Array.isArray(this.customPeople)&&JSON.stringify(this.customPeople)!==JSON.stringify(this.savedCustomPeople);}
 get shopHiringDirty(){return JSON.stringify(this.shopHiringPlan)!==JSON.stringify(this.savedShopHiringPlan)||JSON.stringify(this.shopHiringRoster)!==JSON.stringify(this.savedShopHiringRoster);}
 get dirty(){return JSON.stringify(this.value)!==this.original||this.groupsDirty||this.builtinGroupsDirty||this.setsDirty||this.spellSetsDirty||this.skillSetsDirty||this.equipmentPermissionsDirty||this.shopHiringDirty||this.peopleDirty;}
 get contentChanged(){
  const saved=JSON.parse(this.original);
  return this.value.classLevels!==saved.classLevels ||
   (this.value.classLevels && JSON.stringify(this.value.classCharmAmounts)!==JSON.stringify(saved.classCharmAmounts)) ||
   this.value.aiPlusProfiles!==saved.aiPlusProfiles ||
   JSON.stringify(this.value.pspActionValues)!==JSON.stringify(saved.pspActionValues) ||
   JSON.stringify(this.value.throwFinisherBalance)!==JSON.stringify(saved.throwFinisherBalance) ||
   ['rougesReborn','throwReborn','proficiencyII','specialClassChange','advancedBeastFamilies','genericSpecialRecruitment','aiChoices','pspSpellRuntime','pspActionSkills','pspResourceSkills','pspSupportSkills','pspResistSkills','pspLoremasterSkills','pspAugmentSkills','pspLoreEquipment','pspAugmentEquipment','dorgaluaXLFix','genericClassBodies',...expandedBattleOptions.map(([key])=>key)]
   .some(key=>!!this.value[key]!==!!saved[key]);
 }
 get enabled(){return !!this.value.formationLimit||options.some(([k])=>this.value[k]);}
 recommendPreparation(){
  if(!this.info.project||!this.saved?.capacityPlan||this.value.modPreparation)return;
  if(confirm('Enable Mod Preparation too? It keeps new items clear of the class-mark slots and shows the project’s capacity plan.\n\nOK: enable both. Cancel: enable this mod by itself.')){
   this.value.modPreparation=true;
  }
 }
 enabledIn(scope){
  if(scope==='menu'&&this.enabledIn('psp-sprites'))return true;
  if(scope==='multiplayer')return !!this.value.multiplayer;
  if(scope==='rush')return !!this.value.rushMode;
  if(scope==='rivals')return !!this.value.rivals;
  if(scope==='class-experience')return !!this.value.classLevels;
  if(scope==='random-battles')return !!this.value.randomEncounters;
  if(scope==='menu'&&(this.value.expandedBattleLimit||this.value.customShopHiring||
     this.saved?.shopHiringPresets?.some(({setting})=>this.value[setting])))return true;
  return scopedOptions(scope).some(([key])=>this.value[key]);
 }
 dirtyIn(scope){
  if(scope==='menu'&&this.dirtyIn('psp-sprites'))return true;
  const saved=JSON.parse(this.original);
  if(scope==='rivals')return this.value.rivals!==saved.rivals||JSON.stringify(this.value.rivalRules)!==JSON.stringify(saved.rivalRules)||JSON.stringify(this.value.rivalOmissions)!==JSON.stringify(saved.rivalOmissions);
  if(scope==='class-experience')return classExperienceChanged(this.value,saved);
  if(scope==='multiplayer')return this.value.multiplayer!==saved.multiplayer;
  if(scope==='rush')return !!this.value.rushMode!==!!saved.rushMode;
  if(scope==='versus')return this.value.versusEnabled!==saved.versusEnabled;
  if(scope==='random-battles')return !!this.value.randomEncounters!==!!saved.randomEncounters||randomBattleValuesChanged(this.value.randomEncounterValues,saved.randomEncounterValues);
  if(scope==='ai'&&(this.value.trapAiEnabled!==saved.trapAiEnabled||this.value.trapAiProfile!==saved.trapAiProfile))return true;
  if(scope==='ai'&&(this.value.aiPlusProfiles!==saved.aiPlusProfiles||JSON.stringify(this.value.aiPlusReplacements??[])!==JSON.stringify(saved.aiPlusReplacements??[])))return true;
  if(scope==='menu'&&(this.value.expandedBattleLimit!==saved.expandedBattleLimit||this.shopHiringDirty))return true;
  if(scope==='menu'&&(!!this.value.cardObjectiveReplace!==!!saved.cardObjectiveReplace||JSON.stringify(this.value.cardObjectiveReplacements??CARD_REPLACEMENTS_DEFAULT)!==JSON.stringify(saved.cardObjectiveReplacements??CARD_REPLACEMENTS_DEFAULT)))return true;
  return scopedOptions(scope).some(([key])=>!!this.value[key]!==!!saved[key]);
 }
 removeAIPlus(replacements){
  for(const key of aiKeys)this.value[key]=false;
  this.value.aiPlusProfiles='remove';
  this.value.aiPlusReplacements=replacements;
 }
 restoreAIPlusProfiles(){
  this.value.aiPlusProfiles='add';
  delete this.value.aiPlusReplacements;
 }
 statusEnabled(hardMode){return startingStatusesEnabled(this.value,hardMode);}
 statusChanged(hardMode){return startingStatusesChanged(this.value,JSON.parse(this.original),hardMode);}
 get enemyLevelsChanged(){const saved=JSON.parse(this.original);return !!this.value.enemyLevelScaling!==!!saved.enemyLevelScaling||this.value.enemyLevelOffset!==saved.enemyLevelOffset;}
 get overworldEncountersEnabled(){return overworldEncounterOptions.some(([key])=>this.value[key]);}
 get overworldEncountersChanged(){
  const saved=JSON.parse(this.original);
  return [...overworldEncounterOptions,...oneTimeBattleOptions].some(([key])=>this.value[key]!==saved[key]);
 }
 syncBattleExpansion(enabled){
  const saved=JSON.parse(this.original);
  if(this.value.expandedBattleLimit===saved.expandedBattleLimit)this.value.expandedBattleLimit=enabled;
  this.original=JSON.stringify({...saved,expandedBattleLimit:enabled});
 }
 syncWorldEventExpansion(enabled,required){
  const saved=JSON.parse(this.original);
  if(required||this.value.worldEventExpansion===saved.worldEventExpansion)this.value.worldEventExpansion=enabled;
  this.original=JSON.stringify({...saved,worldEventExpansion:enabled});
  if(this.saved)this.saved.worldEventExpansionRequired=required;
 }
 get enemyLoadoutsEnabled(){return !!this.value.enemyItemPool||!!proficiencyMode(this.value)||Object.keys(this.value.enemyEquipmentOverrides).length>0||[...enemyLoadoutOptions,...enemyEquipmentOptions].some(([key])=>this.value[key]);}
 get enemyLoadoutsChanged(){
  const saved=JSON.parse(this.original);
  return this.value.enemyItemPool!==saved.enemyItemPool||proficiencyMode(this.value)!==proficiencyMode(saved)||JSON.stringify(this.value.enemyEquipmentOverrides)!==JSON.stringify(saved.enemyEquipmentOverrides)||[...enemyLoadoutOptions,...enemyEquipmentOptions].some(([key])=>this.value[key]!==saved[key]);
 }
 get cheatsEnabled(){return this.value.guaranteedRecruit||this.value.levelCap99||!!this.value.formationLimit||this.startingCardsEnabled('playerStartingCards')||this.statusEnabled(false);}
 get cheatsChanged(){return this.value.guaranteedRecruit!==JSON.parse(this.original).guaranteedRecruit||this.value.levelCap99!==JSON.parse(this.original).levelCap99||(this.value.formationLimit??0)!==(JSON.parse(this.original).formationLimit??0)||this.startingCardsChanged('playerStartingCards')||this.statusChanged(false);}
 async save(){
  if(!this.dirty)return false;
  const value=JSON.stringify(this.value),groups=JSON.stringify(this.communityGroups),sets=JSON.stringify(this.equipmentSets);
  const spellSets=structuredClone(this.spellSets);
  const skillSets=structuredClone(this.skillSets);
  const equipmentPermissions=structuredClone(this.equipmentPermissions);
  const people=structuredClone(this.customPeople);
  const hiringRoster=structuredClone(this.shopHiringRoster);
  const hiringPlan=structuredClone(this.shopHiringPlan);
  const builtinOverrides=structuredClone(this.builtinClassGroupOverrides);
  const settings=JSON.parse(value);
  if (!this.info.rivalLimits) { delete settings.rivals; delete settings.rivalRules; }
  if (!this.info.rivalOmissions) delete settings.rivalOmissions;
  if (!this.info.guaranteedRecruitVersion) delete settings.guaranteedRecruit;
  if (!(this.info.classLevelsVersion>=5)) delete settings.enemyTrainingTier;
  if (!(this.info.classLevelsVersion>=4)) delete settings.enemySkillRules;
  if (!(this.info.classLevelsVersion>=3)) delete settings.enemyClassMinimums;
  if (!(this.info.classLevelsVersion>=2)) {
   for (const key of ['classXpCatchUpRate','classCharmAmounts','enemyClassCounts','enemyClassPercents']) delete settings[key];
  }
  if (!this.info.dorgaluaXLFixVersion) delete settings.dorgaluaXLFix;
  if ((this.info.hardModeVersion??0)<3) delete settings.enemyItemPool;
  if ((this.info.hardModeVersion??0)<4) delete settings.enemyProficiencyLevel;
  if ((this.info.hardModeVersion??0)<12) delete settings.enemyProficiencySpread;
  if (!this.info.cardObjectivesVersion) { delete settings.cardObjectiveReplace; delete settings.cardObjectiveReplacements; }
  if ((this.info.hardModeVersion??0)<5) delete settings.enemyRandomEquipment;
  if ((this.info.hardModeVersion??0)<6) for (const key of ["enemyAutoGear", "enemyAutoRareGear", "enemyAutoAccessories", "enemyAutoMovement"]) delete settings[key];
  if ((this.info.hardModeVersion??0)<7) delete settings.enemyForceCrestOfFire;
  if ((this.info.hardModeVersion??0)<8) delete settings.enemyEquipmentOverrides;
  if ((this.info.hardModeVersion??0)<9) delete settings.enemyAutoHeavenlyWeapons;
  if ((this.info.hardModeVersion??0)<11) for (const [key] of oneTimeBattleOptions) delete settings[key];
  if ((this.info.hardModeVersion??0)<10) for (const [key] of expandedBattleOptions) delete settings[key];
  if (!this.info.multiplayerVersion) delete settings.multiplayer;
  if (!this.info.rushModeVersion) delete settings.rushMode;
  if (!this.info.liftThrowVersion) delete settings.liftThrow;
  if (!this.info.versusModsVersion) delete settings.versusEnabled;
  if (!this.info.randomEncountersVersion) { delete settings.randomEncounters; delete settings.randomEncounterValues; }
  else if (this.info.randomEncountersVersion<3&&settings.randomEncounterValues) {
   settings.randomEncounterValues={...settings.randomEncounterValues};
   // Keys an older (not restarted) server doesn't know: v2 added the first three, v3 enemyElements.
   for (const key of [...(this.info.randomEncountersVersion<2?['bonusExtra','bonusShown','smartEncounters']:[]),'enemyElements']) delete settings.randomEncounterValues[key];
  }
  const savedBattleLimit=JSON.parse(this.original).expandedBattleLimit;
  const saved=await source.saveMenuMods(this.info,settings,{
   keepSavedExpandedBattleLimit:this.info.versusModsVersion&&settings.expandedBattleLimit===savedBattleLimit,
   communityClassGroups:this.groupsDirty?JSON.parse(groups):undefined,
   builtinClassGroupOverrides:this.builtinGroupsDirty?builtinOverrides:undefined,
   communityEquipmentSets:this.setsDirty?JSON.parse(sets):undefined,
   communitySpellSets:this.spellSetsDirty?spellSets:undefined,
   communitySkillSets:this.skillSetsDirty?skillSets:undefined,
   communityEquipmentPermissions:this.equipmentPermissionsDirty?equipmentPermissions:undefined,
   customPeople:this.peopleDirty?people:undefined,
   shopHiringRoster:JSON.stringify(hiringRoster)!==JSON.stringify(this.savedShopHiringRoster)?hiringRoster:undefined,
   shopHiringPlan:this.shopHiringDirty?hiringPlan:undefined,
  });
  this.original=value;this.originalGroups=groups;this.originalSets=sets;
  if (typeof saved.expandedBattleLimit==='boolean') this.syncBattleExpansion(saved.expandedBattleLimit);
  this.savedBuiltinClassGroupOverrides=builtinOverrides;
  this.savedSpellSets=spellSets;this.savedSkillSets=skillSets;this.savedEquipmentPermissions=equipmentPermissions;
  this.savedCustomPeople=people;
  this.savedShopHiringRoster=hiringRoster;
  this.savedShopHiringPlan=hiringPlan;
  return true;
 }
 startingCardsEnabled(key){return (this.value[key]??emptyCards()).some(Boolean);}
 startingCardsChanged(key){
  const saved=JSON.parse(this.original)[key]??emptyCards();
  return (this.value[key]??emptyCards()).some((id,index)=>id!==saved[index]);
 }
 renderStartingCards(section,onChange,ed,team){
  const enemy=team==='Enemy';
  const key=enemy?'enemyStartingCards':'playerStartingCards';
  const supported=!!this.info.startingCardsVersion&&!!this.info.project;
  section.innerHTML=`<h2>${team} starting cards</h2>
   <p class="hint">${supported?(enemy?'Replaces the starting buff cards for enemies, including bosses.':'Replaces the starting buff cards for your side, including friendly guests.'):'Open a project in the updated editor to configure starting cards.'} Choose None in all four slots to keep the game’s starting cards. You can choose the same card more than once.</p>`;
  const values=this.value[key]??emptyCards();
  const tables=ed.ctx.tables();
  const options=cardOptions(key=>tables?.text(key),'starting');
  for(const [index,value] of values.entries()){
   const row=document.createElement('div');
   row.className='menu-mod-option';
   const label=document.createElement('b');
   label.textContent=`Card ${index+1}`;
   const picker=createPicker({options,value,allowRaw:false,onChange:id=>{
    const next=[...(this.value[key]??emptyCards())];
    next[index]=id;
    this.value[key]=next;
    onChange();
   }});
   picker.setAttribute('aria-label',`${team} starting card ${index+1}`);
   picker.disabled=!supported||ed.ctx.readOnly?.();
   row.append(label,picker);
   section.append(row);
  }
 }
 renderCheats(detail,onChange,ed){
  const disabled=!this.supported||!Object.hasOwn(this.value,'formationLimit')||this.saved?.error||ed.ctx.readOnly?.();
  const recruitDisabled=disabled||!this.info.guaranteedRecruitVersion||!this.info.expandedBattlesSupported;
  const capDisabled=disabled||!this.info.project||!this.info.levelCap99Version;
  const capReason = this.saved?.error || (ed.ctx.readOnly?.() ? 'Restart the editor in editing mode to change these settings.' :
   !this.supported || !this.info.levelCap99Version ? 'Start the editor server from the current download to configure level 99.' :
   !this.info.project ? 'Create or load a project to enable level 99.' : '');
  const limit=this.value.formationLimit??0;
  detail.innerHTML=`<div class="data-head"><div><h1>${esc(uiText('Cheats'))}</h1><p class="muted">Integrated mods · ${this.info.project?'Project settings':'Game settings'}</p></div></div>
   <label class="menu-mod-option"><input type="checkbox" data-guaranteed-recruit ${this.value.guaranteedRecruit?'checked':''} ${recruitDisabled?'disabled':''}>
    <span><b>100% Recruit</b><small>Your side’s recruitment skills always succeed on eligible targets, regardless of HP, loyalty or distance. The correct skill is still required. Protected units remain immune.${this.info.expandedBattlesSupported?'':' Requires Steam 1.0.8.'}</small></span></label>
   <label class="menu-mod-option"><input type="checkbox" data-level-cap-99 ${this.value.levelCap99?'checked':''} ${capDisabled?'disabled':''}>
    <span><b>Raise player level cap to 99</b><small>Bypasses the story level cap and extends the XP curve beyond level 51. ${capReason?esc(capReason):'Level 99 starts at 194,040 total XP on the standard curve.'}</small></span></label>
   <label class="menu-mod-option">
    <select data-formation-limit aria-label="Formation limit" ${disabled?'disabled':''}>
     ${Array.from({length:13},(_,n)=>`<option value="${n}" ${limit===n?'selected':''}>${n||'Map default'}</option>`).join('')}
    </select>
    <span><b>Formation limit</b><small>Sets the maximum number of units you can select for deployment in each battle. Map default uses each battle’s normal limit.</small></span>
   </label>
   <section data-starting-cards></section>
   <section data-starting-status></section>
   <p class="hint">${this.info.project?'Save the project, then use Apply Project.':'Close the game before saving changes here. Open a project to configure starting cards.'} Start a new battle after launching the game.</p>`;
  detail.querySelector('[data-guaranteed-recruit]').onchange=event=>{
   if(recruitDisabled)return;
   this.value.guaranteedRecruit=event.target.checked;
   onChange();
  };
  detail.querySelector('[data-level-cap-99]').onchange=event=>{
   if(capDisabled)return;
   this.value.levelCap99=event.target.checked;
   onChange();
  };
  const formation=detail.querySelector('[data-formation-limit]');
  formation.onchange=()=>{
   if(disabled)return;
   this.value.formationLimit=Number(formation.value);
   onChange();
  };
  this.renderStartingCards(detail.querySelector('[data-starting-cards]'),onChange,ed,'Player');
  renderStartingStatuses(detail.querySelector('[data-starting-status]'),this.value,
   !!this.info.startingStatusVersion&&!!this.info.project,ed.ctx.readOnly?.(),false,onChange);
 }
 renderHardMode(detail,onChange,ed){
  const supported=!!this.info.hardModeVersion&&!!this.info.project;
  const disabled=!supported||ed.ctx.readOnly?.();
  const expandedDisabled=disabled||!this.info.expandedBattlesSupported;
  const loadoutControls=options=>options.filter(([, , , version=2])=>this.info.hardModeVersion>=version).map(([key,title,help])=>`<label class="menu-mod-option"><input type="checkbox" data-enemy-loadout="${key}" ${this.value[key]?'checked':''} ${disabled?'disabled':''}><span><b>${title}</b><small>${help}</small></span></label>`).join('');
  detail.innerHTML=`<div class="data-head"><div><h1>${esc(uiText('Hard Mode'))}</h1><p class="muted">Integrated mods · Project settings</p></div></div>
   ${supported?'':'<p class="hint">Open a project in the updated editor to configure Hard Mode.</p>'}
   <label class="menu-mod-option"><input type="checkbox" data-archer-range ${this.value.enemyArcherRange?'checked':''} ${disabled?'disabled':''}><span><b>Enemy archers use downhill range</b><small>Enemy AI can consider ordinary bow shots beyond effective range when the target is downhill and the projectile can reach its tile. The AI scores these shots alongside its other options.</small></span></label>
   <section data-enemy-levels></section>
   ${this.info.hardModeVersion>=2?`<section><h2>Enemy loadouts</h2>
   ${loadoutControls(enemyLoadoutOptions)}
   <label class="menu-mod-option">
    <select data-enemy-proficiency aria-label="Enemy weapon proficiency" ${disabled?'disabled':''}>
     ${proficiencyModes.filter(([key])=>key!=='enemyProficiencyLevel'||this.info.hardModeVersion>=4).map(([key,label])=>`<option value="${key}" ${proficiencyMode(this.value)===key?'selected':''}>${label}</option>`).join('')}
    </select>
    <span><b>Enemy weapon proficiency</b><small>Sets the base rank of equipped enemy weapon proficiencies. With Match enemy level, a level 13 enemy has rank 13 and a level 50 enemy has rank 40.</small></span>
   </label>
   ${this.value.enemyProficiencyLevel&&this.info.hardModeVersion>=12?`<label class="menu-mod-option enemy-proficiency-spread">
    <input type="number" data-enemy-proficiency-spread min="0" max="10" step="1" value="${this.value.enemyProficiencySpread??0}" aria-label="Weapon rank spread below level" ${disabled?'disabled':''}>
    <span><b>Rank spread below level</b><small>Each enemy weapon rank is its level minus a random 0 to this many, so enemies of the same level differ a little. 0 = exactly the level. The game itself has no spread: its rosters list high ranks that it caps at the unit’s level.</small></span>
   </label>`:''}
   ${this.info.hardModeVersion>=3?`<fieldset class="enemy-item-pool" ${disabled?'disabled':''}>
    <legend>Fill empty enemy item slots</legend>
    <p class="hint">Choose the categories to draw from. Each empty slot rolls separately, so enemies can carry a mix or repeats. Clear all categories to turn this off. The game’s AI and item-use rules still apply.</p>
    <div class="enemy-item-categories">
      ${enemyItemCategories.map(([label,example],index)=>`<label>
        <input type="checkbox" data-enemy-item-category="${1<<index}" ${this.value.enemyItemPool&(1<<index)?'checked':''}>
        <span><b>${label}</b><small>${example}</small></span>
      </label>`).join('')}
    </div>
   </fieldset>`:''}
   ${this.info.hardModeVersion>=5?`<h3>Equipment</h3>
   ${loadoutControls(enemyEquipmentOptions)}
   ${this.info.hardModeVersion>=8?`<button type="button" class="ghost" data-equipment-pool ${disabled?'disabled':''}>View or edit enemy equipment pool</button>`:''}`:''}
   </section>`:''}
   <section data-starting-cards></section>
   <section data-starting-status></section>
   ${this.info.hardModeVersion>=10?`<section><h2>Overworld encounters</h2>
    ${!this.info.expandedBattlesSupported?'<p class="hint">These options require Steam 1.0.8.0.</p>':''}
    <p class="hint">Both roads open with Tynemouth Hill. Enabling either fight also turns on Expanded Battle Limit in Menu controls.</p>
    ${overworldEncounterOptions.map((option,index)=>{
     const main=battleOptionControl(option,this.value,expandedDisabled);
     if(this.info.hardModeVersion<11)return main;
     const once=battleOptionControl(oneTimeBattleOptions[index],this.value,expandedDisabled||!this.value[option[0]]);
     return main+once;
    }).join('')}
   </section>`:''}
   <p class="hint">Save the project, then use Apply Project. The settings take effect the next time the game launches. Start a fresh battle to see new cards and loadouts.</p>`;
  detail.querySelector('[data-archer-range]').onchange=event=>{
   if(disabled)return;
   this.value.enemyArcherRange=event.target.checked;
   onChange();
  };
  for(const control of detail.querySelectorAll('[data-expanded-battle]'))control.onchange=()=>{
   const key=control.dataset.expandedBattle;
   this.value[key]=control.checked;
   if(control.checked)this.value.expandedBattleLimit=true;
   else if(overworldEncounterOptions.some(([fight])=>fight===key))this.value[key+'OneTime']=false;
   onChange();
  };
  const poolEditor=detail.querySelector('[data-equipment-pool]');
  if(poolEditor)poolEditor.onclick=()=>ed.openAutoLoadout(1, 'enemy');
  for(const control of detail.querySelectorAll('[data-enemy-loadout]'))control.onchange=()=>{
   if(disabled)return;
   this.value[control.dataset.enemyLoadout]=control.checked;
   onChange();
  };
  const proficiency=detail.querySelector('[data-enemy-proficiency]');
  if(proficiency)proficiency.onchange=()=>{
   if(disabled)return;
   this.value.enemyProficiencyLevel=proficiency.value==='enemyProficiencyLevel';
   this.value.enemyProficiency40=proficiency.value==='enemyProficiency40';
   onChange();
  };
  const spread=detail.querySelector('[data-enemy-proficiency-spread]');
  if(spread){
   spread.oninput=()=>{
    if(disabled||!Number.isInteger(spread.valueAsNumber))return;
    this.value.enemyProficiencySpread=Math.min(10,Math.max(0,spread.valueAsNumber));
    onChange({keepDetail:true});
   };
   spread.onchange=()=>{spread.value=String(this.value.enemyProficiencySpread??0);};
  }
  for(const control of detail.querySelectorAll('[data-enemy-item-category]'))control.onchange=()=>{
   if(disabled)return;
   const bit=Number(control.dataset.enemyItemCategory);
   const pool=this.value.enemyItemPool;
   this.value.enemyItemPool=control.checked?pool|bit:pool&~bit;
   onChange();
   detail.querySelector(`[data-enemy-item-category="${bit}"]`)?.focus({preventScroll:true});
  };
  renderEnemyLevels(detail.querySelector('[data-enemy-levels]'),this.value,
   !!this.info.enemyLevelsVersion&&!!this.info.project,ed.ctx.readOnly?.()||!!this.saved?.error,onChange);
  this.renderStartingCards(detail.querySelector('[data-starting-cards]'),onChange,ed,'Enemy');
  renderStartingStatuses(detail.querySelector('[data-starting-status]'),this.value,
   !!this.info.startingStatusVersion&&!!this.info.project,ed.ctx.readOnly?.(),true,onChange);
 }
 renderWeaponMod(detail,onChange,ed,key,title){
  const rogue=key==='rougesReborn';
  const supported=this.info.weaponModsVersion>=(rogue?2:1)&&!!this.info.project;
  const proficiency=key==='proficiencyII';
  const disabled=!supported||ed.ctx.readOnly?.();
  const about=rogue
    ?'Restores the playable Rogue and its Bandit’s Mark. Rogues learn Gold, Loot, random Steal and directed equipment theft as they level, with Booby Trap, Detect and Disarm.'
    :proficiency
    ?'Adds 17 weapon proficiency variants. Each shares rank, XP and finisher unlocks with the original proficiency, and grants weapon access while equipped. Use Skill sets to choose which classes learn these skills, including Thrown II when enabled.'
    :'Adds thrown weapons, ammunition, Thrown proficiency and four finishers.';
  const thrownII=proficiency
    ?(this.value.throwReborn?'Throw Reborn is enabled, so Thrown II is included.':'Enable Throw Reborn in this project to include Thrown II.')
    :(this.value.proficiencyII?'Proficiency II is enabled, so Thrown II is included.':'Enable Proficiency II in this project to include Thrown II.');
  detail.innerHTML=`<div class="data-head"><div><h1>${title}</h1><p class="muted">Integrated mods · Project settings</p></div></div>
   ${!supported?'<p class="hint">Open a project in the updated editor to configure this mod.</p>':''}
   <label class="menu-mod-option"><input type="checkbox" data-weapon-mod ${this.value[key]?'checked':''} ${disabled?'disabled':''}><span><b>Enable ${title}</b><small>${about}</small></span></label>
   ${rogue?'':`<p class="hint">${thrownII}</p>`}
   <p class="hint">Use Save to keep this choice with the project, then Apply Project to build the game files.</p>
   ${!proficiency?'<section data-weapon-balance></section>':''}`;
  detail.querySelector('[data-weapon-mod]').onchange=event=>{
   if(disabled)return;
   this.value[key]=event.target.checked;
   if(event.target.checked)this.recommendPreparation();
   onChange();
  };
  if (!proficiency) this.renderWeaponBalance(detail.querySelector('[data-weapon-balance]'), rogue, disabled, onChange);
 }
 renderWeaponBalance(section, rogue, disabled, onChange) {
  const setting = rogue ? 'rogueBalance' : 'throwFinisherBalance';
  const groups = Object.entries(rogue ? this.saved?.rogueBalanceFields ?? {} :
   this.saved?.throwFinisherFields ? {'Ammunition and shot limits':this.saved.throwFinisherFields} : {});
  if (!groups.length) return;
  const values = this.value[setting] ?? {};
  section.innerHTML = `<h3>${rogue?'Balance settings':'Finisher balance settings'}</h3>
   ${rogue?`<p class="hint">Steal uses the base chance when both units have the same DEX. Set the maximum DEX adjustment to 0 for fixed chances.</p>
   <p class="hint">Trap damage uses the caster’s effective level and DEX when placing the trap. Detect uses tile distance. A radius of 128 covers the whole map.</p>`:
   '<p class="hint">Triple Throw and Raining Throws stop when the next throw is unaffordable. Edit damage and status effects in Stats &amp; Values → Spells &amp; Abilities.</p>'}
   ${groups.map(([title,fields])=>`<fieldset class="others-settings" ${disabled?'disabled':''}><legend>${esc(title)}</legend>
    <div class="ai-editor-grid">${Object.entries(fields).map(([key,[label,stock,min,max]])=>`<label class="field">
     <span class="field-label">${esc(label)}</span><input type="number" data-balance-field="${key}" min="${min}" max="${max}"
      step="1" required value="${values[key]??stock}"></label>`).join('')}</div></fieldset>`).join('')}`;
  for (const [, fields] of groups) for (const [key,[,stock]] of Object.entries(fields)) {
   const input = section.querySelector(`[data-balance-field="${key}"]`);
   const reward = rogue && stealRewards[key];
   const explanation = reward ?
    `Chance to steal ${reward} when the thief and target have equal DEX. The target must have an eligible reward.` :
    weaponBalanceHelp[key];
   const help = `${explanation} Default ${stock}${reward?'%':''}.`;
   attachHelp(input.closest('label'), help);
   attachHelp(input, help);
   input.onchange = () => {
    if (!input.checkValidity()) {
     input.reportValidity();
     input.value = this.value[setting]?.[key] ?? stock;
     return;
    }
    this.value[setting] = {...this.value[setting],[key]:input.valueAsNumber};
    onChange();
   };
  }
 }
 renderClassChange(detail,onChange,ed,key,title){
  const prep=key==='modPreparation';
  const supported=!!this.info.specialClassChangeVersion;
  const readOnly=!!ed.ctx.readOnly?.();
  const needsProject=!this.info.project;
  const disabled=!supported||needsProject||readOnly;
  const unavailable=!supported?'Restart the editor using Start Editor.bat from this download.':
   readOnly?'Restart the editor in editing mode to change these settings.':
   needsProject?'Create or load a project to configure this mod.':'';
  const toggle=(field,label,about,locked=false)=>`<label class="menu-mod-option"><input type="checkbox" data-class-option="${field}" ${this.value[field]?'checked':''} ${disabled||locked?'disabled':''}><span><b>${label}</b><small>${about}</small></span></label>`;
  const applied=JSON.parse(this.original).specialClassChange;
  const eventsSupported=this.info.expandedBattlesSupported&&typeof this.saved?.settings?.worldEventExpansion==='boolean';
  const eventsRequired=this.saved?.worldEventExpansionRequired;
  detail.innerHTML=`<div class="data-head"><div><h1>${title}</h1><p class="muted">Integrated mods · Project settings</p></div></div>
   ${unavailable?`<p class="hint" role="status">${unavailable}</p>`:''}
   ${supported&&needsProject&&!readOnly?'<button data-class-new-project>Create project…</button>':''}
   ${prep?toggle(key,'Enable Mod Preparation',this.value.specialClassChange?'Required while Special Class Change is enabled.':'Enables the preparation layer for this project.',this.value.specialClassChange)+
    toggle('worldEventExpansion','World Map Event Expansion',!eventsSupported?'Requires Steam 1.0.8.0.':eventsRequired?
     'In use. Remove events in expanded slots in World Map before turning this off.':'Raises the World Map limit to 39 custom events.',!eventsSupported||eventsRequired)+
    '<section data-prep-capacity></section><section data-community-groups></section>':
    toggle(key,'Enable Special Class Change','Enables Mod Preparation for this project. Adds individual special-character class lists, marks and Templar variants.')+
    toggle('advancedBeastFamilies','Link ordinary and advanced beast families','Allows class changes between forms within the same beast family.',!this.value.specialClassChange)+
    (this.info.specialClassChangeVersion>=2?toggle('genericSpecialRecruitment','Recruit generic special units','Allows battle recruitment of generic advanced classes, Templars and large monster variants. Named units keep their existing rules.',!this.value.specialClassChange):'')+
    '<p class="hint">Save to see the special-character and advanced family groups in Races. Select a group there to edit its available classes. Marks drop from matching enemies with an available drop slot. Templars use the normal class marks.</p>'+
    `<button data-export-class ${disabled||!applied||this.dirty?'disabled':''}>Export class-change build</button><p data-export-status role="status"></p>`}
   <p class="hint">Use Save to keep these settings with the project. Apply project builds and installs the selected settings.</p>`;
  for(const input of detail.querySelectorAll('[data-class-option]')) input.onchange=()=>{
   if(disabled)return;
   const field=input.dataset.classOption;
   this.value[field]=input.checked;
   if(field==='specialClassChange'){
    if(input.checked)this.value.modPreparation=true;
    else {
     this.value.advancedBeastFamilies=false;
     if(this.info.specialClassChangeVersion>=2)this.value.genericSpecialRecruitment=false;
    }
   }
   onChange();
  };
  const create=detail.querySelector('[data-class-new-project]');
  if(create)create.onclick=async()=>{
   create.disabled=true;
   try{
    await ed.ctx.createModProject();
    if(this.info.project)onChange();
   }catch(e){ed.ctx.toast(e.message,true);}
   finally{create.disabled=false;}
  };
  if(prep){
   this.renderPreparationCapacity(detail.querySelector('[data-prep-capacity]'),ed);
   this.renderCommunityGroups(detail.querySelector('[data-community-groups]'),onChange,ed);
  }
  const button=detail.querySelector('[data-export-class]');
  if(button)button.onclick=async()=>{
   button.disabled=true;
   const status=detail.querySelector('[data-export-status]');
   status.textContent='Building the project package…';
   try{
    const url=URL.createObjectURL(await source.exportClassChange(this.info.project));
    const link=document.createElement('a');
    link.href=url;link.download='Special-Class-Change.zip';link.click();
    setTimeout(()=>URL.revokeObjectURL(url),30000);
    status.textContent='Exported the class-change build.';
   }catch(e){status.textContent=e.message;}
   finally{button.disabled=false;}
  };
 }
 renderPreparationCapacity(section,ed){
  const plan=this.saved?.capacityPlan;
  if(!plan){section.textContent='Restart the editor server to load the capacity plan.';return;}
  const pool=this.saved.itemPool;
  const itemSlots=pool&&ed.communityItemSlots?[...ed.communityItemSlots()].length:null;
  const spellSlots=ed.panels?.others?.autoloadouts?.freeSpellPresets;
  const templateSlots=plan.characterTemplateLimit&&ed.tables?.template?
   Math.max(0,plan.characterTemplateLimit-ed.tables.template.count):null;
  const states={
   Items:itemSlots===null?'Planned':`${itemSlots} free in this project. Enable Mod Preparation to add items beyond the class marks. Expanded item IDs need in-game testing.`,
   Equipment:'Pending inventory expansion',
   'Spell permission groups':this.saved.spellSetSlots?
    `${this.saved.spellSetSlots.limit-this.saved.spellSetSlots.first-this.spellSets.length} free. Create expanded groups under Spell sets. In-game testing is pending.`:'Planned',
   'Skill permission groups':this.saved.skillSetSlots?
    `${this.saved.skillSetSlots.limit-this.saved.skillSetSlots.first-this.skillSets.length} free. Create expanded groups under Skill sets. In-game testing is pending.`:'Planned',
   'Equipment permission groups':this.saved.equipmentPermissionSlots?
    `${this.saved.equipmentPermissionSlots.limit-this.saved.equipmentPermissionSlots.first-this.equipmentPermissions.length} free. Create expanded groups under Others → Equipment permissions. In-game testing is pending.`:'Planned',
   'Automatic spell loadouts':spellSlots===undefined?'Planned':`${spellSlots} free in this project. Create profiles under Stats & Values → Auto Loadouts. Expanded rows need in-game testing.`,
   'Character templates':templateSlots===null?'Planned':`${templateSlots} remaining within the Class Change build limit. Add sheets through the character art importer. More than one added sheet needs in-game testing.`,
   'Class-change groups':'Available with Special Class Change',
  };
  section.innerHTML=`<h2>Community capacity</h2>
   <p class="hint">These targets count free slots after active integrated mods.${pool?` Item IDs ${pool.markStart}–${pool.markStart+pool.markCount-1} stay available for Special Class Change. Create community items from the Items tab.`:''}</p>
   <details><summary>View the capacity plan</summary><table><thead><tr><th>Category</th><th>Free slot target</th><th>Expansion status</th></tr></thead><tbody>
   ${Object.entries(plan.headroomAfterActiveAllocations).map(([label,amount])=>`<tr><td>${esc(label)}</td><td>${amount??'As needed'}</td><td>${states[label]??'Planned'}</td></tr>`).join('')}
   </tbody></table></details>`;
 }
 renderCommunityGroups(section,onChange,ed){
  const plan=this.saved?.capacityPlan;
  if(!plan)return;
  const count=plan.headroomAfterActiveAllocations['Class-change groups'];
  const start=plan.classChangeGroupStart;
  const enabled=!!this.info.project&&this.value.specialClassChange;
  const locked=!enabled||ed.ctx.readOnly?.();
  const groups=this.communityGroups;
  const current=groups.find(g=>g.id===this.selectedGroup)??groups[0];
  section.innerHTML=`<h2>Community class-change groups</h2>
   <p class="hint">${count-groups.length} free of ${count}. Assign character templates and choose the classes they can change to. Normal class-mark and story rules still apply. Removing a template from a group restores its previous class rules.</p>
   ${enabled?'':'<p class="hint">Enable Special Class Change to edit or apply these groups.</p>'}
   <div class="data-actions"><button data-add-group ${locked||groups.length>=count?'disabled':''}>Create class-change group</button>
   ${current?`<select aria-label="Community class-change group" data-select-group>${groups.map(g=>`<option value="${g.id}" ${g.id===current.id?'selected':''}>${esc(g.name)} (#${g.id})</option>`).join('')}</select>`:''}</div>
   ${current?`<label class="field"><span>Group name</span><input data-group-name aria-label="Group name" maxlength="80" value="${esc(current.name)}" ${locked?'disabled':''}></label>
   <div data-templates></div><div data-classes></div><button data-remove-group class="ghost" ${locked?'disabled':''}>Remove this group</button>`:''}`;
  section.querySelector('[data-add-group]').onclick=()=>{
   if(locked||groups.length>=count)return;
   const used=new Set(groups.map(g=>g.id));
   let id=start;while(used.has(id))id++;
   groups.push({id,name:`Group ${id}`,templates:[],classes:[]});
   groups.sort((a,b)=>a.id-b.id);
   this.selectedGroup=id;
   onChange();
  };
  if(!current)return;
  section.querySelector('[data-select-group]').onchange=e=>{
   this.selectedGroup=Number(e.target.value);this.renderCommunityGroups(section,onChange,ed);
  };
  section.querySelector('[data-group-name]').onchange=e=>{
   if(locked)return;
   const name=e.target.value.trim();
   if(!name){e.target.value=current.name;return;}
   current.name=name;onChange();
  };
  section.querySelector('[data-remove-group]').onclick=()=>{
   if(locked)return;
   this.communityGroups=groups.filter(g=>g!==current);onChange();
  };
  const lists=ed.ctx.tables?.()?.lists;
  const additional=new Set(this.saved.additionalClassChoices??[]);
  const allowed=(lists?.class??[]).filter(({id})=>id>0&&id!==77&&(id<80||additional.has(id))&&ed.tables.class.row(id)[0x55]);
  const assigned=new Set(groups.flatMap(g=>g.templates));
  const templates=(lists?.template??[]).filter(({id})=>id>0);
  this.renderGroupChoices(section.querySelector('[data-templates]'),'Character templates',current.templates,templates,assigned,locked,onChange);
  this.renderGroupChoices(section.querySelector('[data-classes]'),'Allowed classes',current.classes,allowed,new Set(current.classes),locked,onChange);
 }
 renderGroupChoices(section,label,selected,options,taken,locked,onChange){
  const heading=document.createElement('h3');heading.textContent=label;section.append(heading);
  const available=options.filter(({id})=>!taken.has(id));
  const picker=createPicker({options:available,value:0,allowRaw:false,emptyLabel:`Add ${label.toLowerCase()}…`,onChange:id=>{
   if(locked||taken.has(id))return;
   selected.push(id);selected.sort((a,b)=>a-b);onChange();
  }});
  picker.disabled=locked||!available.length;picker.setAttribute('aria-label',`Add ${label.toLowerCase()}`);section.append(picker);
  const names=new Map(options.map(o=>[o.id,o.name]));
  const list=document.createElement('ul');
  for(const id of selected){
   const row=document.createElement('li');row.textContent=`${names.get(id)??`#${id}`} `;
   const remove=document.createElement('button');remove.type='button';remove.className='ghost';remove.textContent='Remove';remove.disabled=locked;
   remove.onclick=()=>{if(!locked){selected.splice(selected.indexOf(id),1);onChange();}};
   row.append(remove);list.append(row);
  }
  section.append(list);
 }
 render(detail,onChange,ed){
  const battleHint=!this.info.project?'Open a project to enable the expanded battle limit.':
   !this.info.expandedBattlesSupported?'Expanded Battle Limit requires Steam 1.0.8.0.':'';
  detail.innerHTML=`<div class="data-head"><div><h1>${esc(uiText('Menu controls'))}</h1><div class="meta">Integrated mods · ${this.info.project?'saved with this project':'game settings'}</div><p class="hint">${this.info.project?'Use Save to store these choices in the project. Apply Project installs them for the next game launch.':'Use Save to install these settings for the next launch. Close the game before saving changes here.'}</p></div></div>
   <div class="mod-details">
    <section><h2>Retro Sprite Mod</h2>
     <div data-retro-options></div>
    </section>
    <section><h2>${esc(uiText('General controls'))}</h2><div data-menu-options></div></section>
    ${this.info.hardModeVersion>=10?`<section><h2>${esc(uiText('Large battles'))}</h2>
     ${battleOptionControl(battleLimitOption,this.value,!!battleHint||ed.ctx.readOnly?.())}
     ${battleHint?`<p class="hint">${battleHint}</p>`:''}
    </section>`:''}
    <section data-shop-hiring></section>
   </div>`;
  const battleLimit=detail.querySelector('[data-expanded-battle="expandedBattleLimit"]');
  if(battleLimit)battleLimit.onchange=()=>{
   this.value.expandedBattleLimit=battleLimit.checked;
   if(!battleLimit.checked){
    for(const [key] of [...overworldEncounterOptions,...oneTimeBattleOptions])this.value[key]=false;
   }
   onChange();
  };
  ed.panels.others.hiring.renderRoster(detail.querySelector('[data-shop-hiring]'),onChange,{embedded:true});
  this.renderOptions(detail.querySelector('[data-retro-options]'),onChange,ed,'psp-sprites');
  this.renderOptions(detail.querySelector('[data-menu-options]'),onChange,ed,'menu');
 }
 renderBugFixes(detail,onChange,ed){
  detail.innerHTML=`<div class="data-head"><div><h1>${esc(uiText('Bug Fixes'))}</h1><div class="meta">Integrated mods · ${this.info.project?'saved with this project':'game settings'}</div></div></div><div class="mod-details"></div>`;
  this.renderOptions(detail.querySelector('.mod-details'),onChange,ed,'bug-fixes');
 }
 renderMisc(detail,onChange,ed){
  detail.innerHTML=`<div class="data-head"><div><h1>${esc(uiText('Miscellaneous'))}</h1><div class="meta">Integrated mods · ${this.info.project?'saved with this project':'game settings'}</div></div></div><div class="mod-details"></div>`;
  this.renderOptions(detail.querySelector('.mod-details'),onChange,ed,'misc');
 }
 renderExpandedLoadout(detail,onChange,ed){
  detail.innerHTML=`<div class="data-head"><div><h1>${esc(uiText('Expand Skill & Spell Slots'))}</h1><div class="meta">Integrated mods</div><p class="mod-summary">Random enemy skills and spells can fill the extra slots when their Hard Mode options are enabled. The Save Editor can edit the extra slots after you apply the project.</p></div></div><div class="mod-details"></div>`;
  this.renderOptions(detail.querySelector('.mod-details'),onChange,ed,'expanded-loadout');
 }
 renderOptions(detail,onChange,ed,scope){
  const resetLabel={menu:'Reset general controls','bug-fixes':'Disable all fixes',misc:'Disable all'}[scope];
  const applyHint=scope==='menu'?'':this.info.project?'Save these choices with the project, then apply it for the next game launch.':scope==='expanded-loadout'?'':'Save these choices with the game closed, then restart it.';
  const readOnly=!this.supported||ed.ctx.readOnly?.();
  const option=([key,label,about])=>{
   const xl=key==='dorgaluaXLFix';
   const loadout=key==='expandedLoadout';
   let hint=xl&&!this.info.dorgaluaXLFixVersion?' Restart the editor to see this fix.':xl&&!this.info.project?' Open a project to enable this fix.':'';
   if(key==='liftThrow'&&!this.info.liftThrowVersion)hint=' Restart the editor to use Lift and Throw.';
   else if(key==='liftThrow'&&!this.info.expandedBattlesSupported)hint=' Requires Steam 1.0.8.';
   if(key==='pspSpriteFilter')hint=!this.info.project?' Open a project to enable this feature.':!this.info.expandedBattlesSupported?' Requires Steam 1.0.8.0.':'';
   if(loadout){
    if(!this.info.project)hint=' Open a project to enable this feature.';
    else if(!this.info.expandedBattlesSupported)hint=' Requires Tactics Ogre Reborn on Steam 1.0.8.';
   }
   const shortcuts=key==='pspSpriteFilter'?`<small><kbd>F5</kbd> Switch unit sprites and world-map Denam between PSP and Reborn.<br>
     <kbd>F6</kbd> Switch battlefield terrain and objects between PSP and Reborn.</small>`:'';
   return `<label class="menu-mod-option"><input type="checkbox" data-menu-mod="${key}" ${this.value[key]?'checked':''} ${readOnly||hint?'disabled':''}><span><b>${esc(uiText(label))}</b><small>${esc(uiText(about))}${hint}</small>${shortcuts}</span></label>`+(key==='disableBuffCardSpawns'?this.cardObjectivesHtml(readOnly):'');
  };
  const choices=scopedOptions(scope);
  if(scope==='psp-sprites')detail.innerHTML=choices.map(option).join('');
  else
  detail.innerHTML=`${!this.supported?'<p class="hint warn">Restart the editor server to enable runtime options.</p>':''}${this.saved?.error?`<p class="hint warn">${esc(this.saved.error)}</p>`:''}${choices.map(option).join('')}${resetLabel?`<div class="data-actions"><button data-native ${!(scope==='misc'?this.enabledIn(scope):choices.some(([key])=>this.value[key]))||readOnly?'disabled':''}>${resetLabel}</button></div>`:''}<p class="hint">${this.dirtyIn(scope)?'Unsaved choices. Use the main Save button.':'Choices are saved.'} ${applyHint}</p>`;
  for(const input of detail.querySelectorAll('[data-menu-mod]'))input.onchange=()=>{
   if(ed.ctx.readOnly?.())return;
   const key=input.dataset.menuMod;
   this.value[key]=input.checked;
   if(key==='aiChoices'&&input.checked&&!this.value.aiStatusAll)this.value.aiStatus=true;
   if(input.checked&&this.value.aiPlusProfiles==='remove'&&['aiChoices','aiStatus','aiStatusAll'].includes(key))this.restoreAIPlusProfiles();
   onChange();
  };
  const reset=detail.querySelector('[data-native]');
  if(reset)reset.onclick=()=>{if(ed.ctx.readOnly?.())return;for(const [key]of choices)this.value[key]=false;onChange();};
  this.wireCardObjectives(detail,onChange,ed,readOnly);
 }
 // Menu controls > Disable battlefield card spawns > Replace buff card objectives (loader module card_objectives.c).
 cardObjectivesHtml(readOnly){
  if(!this.value.disableBuffCardSpawns||!this.info.cardObjectivesVersion)return '';
  const on=!!this.value.cardObjectiveReplace,list=this.value.cardObjectiveReplacements??CARD_REPLACEMENTS_DEFAULT;
  const rows=list.map((_,i)=>`<div class="card-objective-row"><span class="muted">${esc(uiText(i?'If the battle already shows that':'Replace with'))}</span><span data-card-replacement="${i}"></span><button type="button" class="ghost" data-card-remove="${i}" aria-label="Remove replacement ${i+1}" ${readOnly||list.length<2?'disabled':''}>Remove</button></div>`).join('');
  return `<div class="card-objectives"><label class="menu-mod-option"><input type="checkbox" data-card-objectives ${on?'checked':''} ${readOnly?'disabled':''}><span><b>${esc(uiText('Replace buff card objectives'))}</b><small>${esc(uiText('With cards off, “Obtain a buff card.” can’t be completed. This swaps it for another objective in every battle. Each battle keeps its own reward, and objectives already completed stay completed. Turn it off to bring the card objectives back. Restart the game after applying.'))}</small></span></label>${on?`<div class="card-objective-list">${rows}<p><button type="button" data-card-add ${readOnly||list.length>=CARD_REPLACEMENTS_MAX?'disabled':''}>Add another</button></p><p class="muted" data-card-summary></p></div>`:''}</div>`;
 }
 wireCardObjectives(detail,onChange,ed,readOnly){
  const box=detail.querySelector('.card-objectives');if(!box)return;
  const toggle=box.querySelector('[data-card-objectives]');
  toggle.onchange=()=>{
   if(readOnly)return;
   this.value.cardObjectiveReplace=toggle.checked;
   if(!Array.isArray(this.value.cardObjectiveReplacements)||!this.value.cardObjectiveReplacements.length)this.value.cardObjectiveReplacements=[...CARD_REPLACEMENTS_DEFAULT];
   onChange();
  };
  if(!this.value.cardObjectiveReplace)return;
  let data=null;try{data=new ConditionsData(ed.dat);}catch{}
  const texts=ed.ctx.tables?.()?.texts;
  const name=id=>{try{return data&&texts?data.conditionText(id,texts):`Objective ${id}`;}catch{return `Objective ${id}`;}};
  const list=this.value.cardObjectiveReplacements,count=data?data.tables[69].count:256;
  const allowed=id=>id<count&&id!==CARD_CONDITION&&!HIDDEN_CONDITIONS.includes(id);
  for(const host of box.querySelectorAll('[data-card-replacement]')){
   const i=Number(host.dataset.cardReplacement);
   const options=Array.from({length:count-1},(_,k)=>k+1).filter(id=>allowed(id)&&(id===list[i]||!list.includes(id))).map(id=>({id,name:name(id)}));
   const picker=createPicker({options,value:list[i],allowRaw:false,onChange:id=>{if(readOnly)return;this.value.cardObjectiveReplacements=list.map((c,k)=>k===i?Number(id):c);onChange();}});
   picker.disabled=readOnly;picker.setAttribute('aria-label',`Replacement objective ${i+1}`);host.append(picker);
  }
  for(const button of box.querySelectorAll('[data-card-remove]'))button.onclick=()=>{
   if(readOnly||list.length<2)return;
   const i=Number(button.dataset.cardRemove);this.value.cardObjectiveReplacements=list.filter((_,k)=>k!==i);onChange();
  };
  const add=box.querySelector('[data-card-add]');
  if(add)add.onclick=()=>{
   if(readOnly||list.length>=CARD_REPLACEMENTS_MAX)return;
   const next=[10,13,55,...Array.from({length:count-1},(_,k)=>k+1)].find(id=>allowed(id)&&!list.includes(id));
   if(next!==undefined){this.value.cardObjectiveReplacements=[...list,next];onChange();}
  };
  const summary=box.querySelector('[data-card-summary]');
  if(summary&&data){
   const {counts,kept}=cardReplacementCounts(data,list);
   const parts=[...counts].filter(([,n])=>n).map(([c,n])=>`${n} become “${name(c)}”`);
   const first=`In this project’s battles: ${parts.join(', ')||'no card objectives'}${kept?`; ${kept} stay “Obtain a buff card.”, because every listed objective is already shown there`:''}`;
   summary.textContent=`${first}${/[.!?]”?$/.test(first)?'':'.'} A battle that already shows an objective gets the next one in the list.`;
  }
 }
}
