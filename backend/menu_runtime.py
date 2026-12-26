"""Project settings and owned, reversible deployment of the bundled menu runtime."""
from pathlib import Path
import hashlib,json,os,subprocess,datetime,uuid
from . import ai_choices_data, rivals, rival_report
from . import art_registry
from . import class_change, class_xp_charms
from . import dorgalua_xl, psp_sprites
from . import weapon_mods
from . import modprep_groups
from . import modprep_sets
from . import custom_people
from . import starting_status_settings as statuses
from . import modprep_spellsets
from . import modprep_equipperms
from . import enemy_equipment_overrides as equipment_overrides
from . import battle_encounters
from . import shop_hiring
from . import hire_sprites
from . import versus, multiplayer, rush_mode
from . import world_map
from . import psp_action_skills, psp_resource_skills, psp_ranked_skills, psp_equipment_ranks
from . import icon_import
from . import random_encounters
from tools.menu_mods.compiler import loadout_controls

BUG_FIX_SECTIONS={'offhandDamageFix': 'OffhandDamageFix', 'armorResistanceFix': 'ArmorResistanceFix',
                  'dorgaluaXLFix': 'DorgaluaXLFix'}
# Integrated mods > Equipment Mods: granted-skill switches, one ini section each.
EQUIPMENT_SECTIONS={'equipmentSecondSkillFix': 'EquipmentSecondSkill', 'equipmentSkillTypes': 'EquipmentSkills'}
# Integrated mods > Miscellaneous: loader switches, one ini section each.
MISC_SECTIONS={'floatHoverFix': 'FloatHoverFix', 'gremlinFly': 'GremlinFly',
               'faerieFly': 'FaerieFly', 'ghostTeleport': 'GhostTeleport',
               'lizardmanAgile': 'LizardmanAgile', 'lamiaAgile': 'LamiaAgile',
               'orcAgile': 'OrcAgile', 'skeletonAgile': 'SkeletonAgile',
               'oneSexClasses': 'OneSexClasses'}

FIELDS=('fastForward','chariot','autoBattle','unionLevel','skipChapterVideos','aiStatus','aiStatusAll','aiChoices','aiEnemyMpRecovery','aiDefaultBuffWeight','aiDefaultHealingWeights',*BUG_FIX_SECTIONS,*MISC_SECTIONS,*EQUIPMENT_SECTIONS,'modPreparation','equipmentSetBonuses','equipmentSetFreeSkills','specialClassChange','advancedBeastFamilies','genericSpecialRecruitment',*weapon_mods.KEYS,'enemyArcherRange','battleLevelSync','disableBuffCardSpawns','enemyLevelScaling','levelCap99','pspSpellRuntime','enemyFinishers','enemyProficiency40','enemyProficiencyLevel','enemyRandomSkills','enemyRandomSpells','enemyRandomEquipment','enemyAutoGear','enemyAutoRareGear','enemyAutoAccessories','enemyAutoMovement','enemyForceCrestOfFire','enemyAutoHeavenlyWeapons')
# switches added after settings were first saved: missing ones read as off
LATER_FIELDS=('aiStatus','aiStatusAll','aiChoices','aiEnemyMpRecovery','aiDefaultBuffWeight','aiDefaultHealingWeights',*BUG_FIX_SECTIONS,*MISC_SECTIONS,*EQUIPMENT_SECTIONS,'modPreparation','equipmentSetBonuses','equipmentSetFreeSkills','specialClassChange','advancedBeastFamilies','genericSpecialRecruitment',*weapon_mods.KEYS,'enemyArcherRange','battleLevelSync','disableBuffCardSpawns','enemyLevelScaling','levelCap99','pspSpellRuntime','enemyFinishers','enemyProficiency40','enemyProficiencyLevel','enemyRandomSkills','enemyRandomSpells','enemyRandomEquipment','enemyAutoGear','enemyAutoRareGear','enemyAutoAccessories','enemyAutoMovement','enemyForceCrestOfFire','enemyAutoHeavenlyWeapons')
FIELDS+=('genericClassBodies','pspSpriteFilter',*battle_encounters.OPTIONS,versus.MOD_KEY,'guestPlayerControl',world_map.EXPANSION,*shop_hiring.OPTIONS,loadout_controls.KEY,psp_action_skills.KEY,psp_resource_skills.KEY,'pspSupportSkills','pspResistSkills',*psp_ranked_skills.KEYS,*psp_equipment_ranks.PARENTS)
LATER_FIELDS+=('genericClassBodies','pspSpriteFilter',*battle_encounters.OPTIONS,versus.MOD_KEY,'guestPlayerControl',world_map.EXPANSION,*shop_hiring.OPTIONS,loadout_controls.KEY,psp_action_skills.KEY,psp_resource_skills.KEY,'pspSupportSkills','pspResistSkills',*psp_ranked_skills.KEYS,*psp_equipment_ranks.PARENTS)
FIELDS+=('classLevels','classLevelsActiveAtCharLevel','enemyClassLevels','guaranteedRecruit',rivals.KEY)
LATER_FIELDS+=('classLevels','classLevelsActiveAtCharLevel','enemyClassLevels','guaranteedRecruit',rivals.KEY)
FIELDS+=(random_encounters.KEY,multiplayer.KEY,'liftThrow')
LATER_FIELDS+=(random_encounters.KEY,multiplayer.KEY,'liftThrow')
FIELDS+=(rush_mode.KEY,)
LATER_FIELDS+=(rush_mode.KEY,)
PILOT_MARKER='battle-capacity-pilot.ini'
FILES=('dinput8.dll','menu-mods.ini',multiplayer.SIDECAR,rush_mode.SIDECAR,rivals.rival_maps.SIDECAR,rival_report.SIDECAR,*class_change.SIDECARS,*weapon_mods.ROGUE_FILES,modprep_sets.FILE,modprep_equipperms.FILE,custom_people.FILE,dorgalua_xl.SIDECAR,PILOT_MARKER,hire_sprites.SIDECAR,psp_action_skills.SIDECAR,psp_sprites.SIDECAR)
CARD_SETTINGS={'enemyStartingCards':'EnemyStartingCards','playerStartingCards':'PlayerStartingCards'}
CARD_IDS=set(range(17))  # None plus the 16 buff cards
LABELS={'fastForward':'Five-speed fast-forward','chariot':'Early Chariot','autoBattle':'Early Auto Battle','unionLevel':'Remove story level cap','skipChapterVideos':'Skip chapter videos','aiStatus':'AI status scoring: new AI behaviours (113 and up)','aiStatusAll':'AI status scoring: every AI, original included','aiChoices':'Buff / Debuff Auto Battle buttons'}
LABELS['aiEnemyMpRecovery']='Enemy MP recovery fallback'
LABELS['aiDefaultBuffWeight']='Default buff weight'
LABELS['aiDefaultHealingWeights']='Default HP healing weights'
LABELS['offhandDamageFix']='Two-handed weapon and empty offhand fix'
LABELS['armorResistanceFix']='Armor physical resistance fix'
LABELS['dorgaluaXLFix']='XL Dorgalua fix'
LABELS['equipmentSecondSkillFix']='Second granted skill'
LABELS['equipmentSkillTypes']='Equipment grants support and automatic skills'
LABELS['oneSexClasses']='One-sex classes'
LABELS['floatHoverFix']='Floating races keep their hover with Fly or Teleport'
LABELS.update(gremlinFly='Gremlins fly',faerieFly='Faeries fly',ghostTeleport='Ghosts teleport')
LABELS.update(lizardmanAgile='Lizardmen are Agile 3/4',lamiaAgile='Lamias are Agile 3/4',
              orcAgile='Orcs are Agile 3/4',skeletonAgile='Skeletons are Agile 3/4')
LABELS['pspSpriteFilter']='Retro Sprite Mod'
LABELS['genericClassBodies']='Generic units in special-character classes'
LABELS.update(modPreparation='Mod Preparation',specialClassChange='Special Characters Can Change Class',advancedBeastFamilies='Advanced beast families')
LABELS.update(equipmentSetBonuses='Equipment Set Bonuses',equipmentSetFreeSkills='Slot-free equipment set skills')
LABELS['genericSpecialRecruitment']='Recruit generic special units'
LABELS.update(proficiencyII='Proficiency II',throwReborn='Throw Reborn')
LABELS['rougesReborn']='Rouges Reborn'
LABELS['pspSpellRuntime']='PSP spell status fixes'
LABELS[psp_action_skills.KEY]='Experimental PSP Action Skills'
LABELS[random_encounters.KEY]='PSP random battles'
LABELS['liftThrow']='Lift and Throw'
LABELS[multiplayer.KEY]='Local multiplayer'
LABELS[rush_mode.KEY]=rush_mode.LABEL
LABELS[psp_resource_skills.KEY]='Experimental PSP Resource Skills'
LABELS['pspSupportSkills']='PSP support skills'
LABELS.update(psp_equipment_ranks.LABELS)
LABELS.update({group['key']: group['title'] for group in psp_ranked_skills.CONTROLS})
LABELS['pspResistSkills']='Restore all Resist skills'
LABELS.update({'enemyFinishers': 'Automatic enemy finishers', 'enemyProficiency40': 'Enemy weapon proficiency rank 40', 'enemyProficiencyLevel': 'Enemy weapon proficiency follows level', 'enemyRandomSkills': 'Fill empty enemy skill slots', 'enemyRandomSpells': 'Fill empty enemy spell slots'})
ENEMY_LOADOUT_FIELDS=('enemyClassLevels','enemyFinishers','enemyProficiency40','enemyProficiencyLevel','enemyRandomSkills','enemyRandomSpells','enemyRandomEquipment','enemyAutoGear','enemyAutoRareGear','enemyAutoAccessories','enemyAutoMovement','enemyForceCrestOfFire','enemyAutoHeavenlyWeapons','enemyEquipmentOverrides','enemyItemPool')
ENEMY_ITEM_CATEGORIES=('HP recovery', 'MP recovery', 'Buffs', 'Debuffs', 'Orbs', 'Status removal')
LABELS['enemyRandomEquipment']='Randomize enemy auto equipment'
LABELS.update({'enemyAutoGear': 'Broaden the weapon and armor pool', 'enemyAutoRareGear': 'Broaden pool with uniques', 'enemyAutoAccessories': 'Add accessories to enemy loadouts', 'enemyAutoMovement': 'Allow flying and blink gear and the Crest of Fire'})
LABELS['enemyAutoHeavenlyWeapons']='Add Heavenly General weapons'
LABELS['enemyForceCrestOfFire']='Equip every enemy with the Crest of Fire'
LABELS['enemyEquipmentOverrides']='Enemy equipment pool overrides'
LABELS['enemyItemPool']='Fill empty enemy item slots'
LABELS[rivals.KEY]='Rivals of Valeria'
LABELS['guaranteedRecruit']='100% Recruit'
LABELS['levelCap99']='Raise player level cap to 99'
# Each pair is (fixed, party-scaled) for chapters 1–4, then epilogue/CODA.
ENEMY_CLASS_RATINGS=(1,6,2,6,4,6,6,6,7,8)
# Only ratings 1–9 are adjustable. The endpoints mean current job and all jobs.
# Indexed by class ID minus one. 0 excludes a class from random history.
# Unassigned, unique and transformation classes require explicit opt-in.
ENEMY_CLASS_MINIMUMS=tuple(
 1 if i in (1,2,3,4,5,22) or 27<=i<=43 else
 3 if i in (6,7,8,9,10,11,12,14,15,19,20,21) else
 6 if i in (13,16) else 0 for i in range(1,256))
CLASS_TUNING={
 'enemySkillRules':((0,)*1023,0,2,'Enemy skill pool rules'),
 'enemyClassMinimums':(ENEMY_CLASS_MINIMUMS,0,10,'Enemy class minimum ratings'),
 'classCharmAmounts':(class_xp_charms.AMOUNTS,1,65535,'Class EXP Charm awards'),
 'enemyClassCounts':((1,2,2,3,4,5,6,8,12),0,58,'Additional class counts'),
 'enemyClassPercents':((30,40,50,60,65,70,80,90,95),1,100,'Additional class level percentages'),
}
LABELS['enemyClassLevels']='Enemy class levels by chapter'
LABELS['classLevels']='Tactics Ogre Class Experience Mod'
LABELS['classLevelsActiveAtCharLevel']='Class levels: active class uses character level'
LABELS['enemyLevelScaling']='Scale enemy levels to your party'
LABELS['enemyArcherRange']='Enemy archers use downhill range'
LABELS['disableBuffCardSpawns']='Disable battlefield card spawns'
LABELS['cardObjectiveReplace']='Replace buff card objectives'
LABELS['cardObjectiveReplacements']='Buff card objective replacements'
CARD_REPLACEMENTS_DEFAULT=[3,9]
LABELS['battleLevelSync']='Disable battle level sync'
LABELS.update(expandedBattleLimit='62-unit battle limit',finalShowdown='The Final Showdown',walkingDead='The Walking Dead')
LABELS.update(finalShowdownOneTime='The Final Showdown (one time)',walkingDeadOneTime='The Walking Dead (one time)')
LABELS[versus.MOD_KEY]='Versus Mode'
LABELS['guestPlayerControl']='Player-controlled guests'
LABELS[world_map.EXPANSION]='World Map Event Expansion'
LABELS[shop_hiring.KEY]='Custom shop hiring'
LABELS.update({pool['setting']:pool['label']+' hiring' for pool in shop_hiring.presets()})
LABELS[loadout_controls.KEY]='Expand Skill & Spell Slots'
# Classes made with "New class from this one" are never unlocked by the game, so the
# Change Class menu would hide them. The loader lists these classes without the unlock.
CUSTOM_CLASSES='alwaysAvailableClasses'
def custom_classes(value):
 classes=value.get(CUSTOM_CLASSES,[]) if isinstance(value,dict) else []
 if not isinstance(classes,list) or any(type(c) is not int or not 1<=c<80 for c in classes):
  raise ValueError('Always-available classes must be class numbers 1 to 79')
 return sorted(set(classes))

def custom_classes_ini(value):
 classes=custom_classes(value)
 return (b'\r\n[CustomClasses]\r\nClasses='+','.join(map(str,classes)).encode('ascii')+b'\r\n') if classes else b''

# Compatibility with projects saved by a development build.
# Preserve settings from test projects when the public runtime lacks the feature.
_INACTIVE_FIELDS = ('mountedAllies', 'mpAll', 'mpAllMinimum100', 'mpAllFinishers', 'skipOpeningVideos',
                    'statusStacking', 'statusStackingStats', 'statusStackingBringers',
                    'statusStackingElements', 'statusOppositesCancel', 'statusOppositesNet')
def stored_settings(editor, current):
 prior=editor.get('menuMods') or {}
 kept={k:prior[k] for k in _INACTIVE_FIELDS if type(prior.get(k)) is bool}
 if isinstance(prior.get('openingPortrait'),str):kept['openingPortrait']=prior['openingPortrait']
 return {**current, **kept}

def settings(value=None):
 if isinstance(value,dict) and value.get('equipmentSetFreeSkills') is True and 'equipmentSetBonuses' not in value:
  value={**value,'equipmentSetBonuses':True}
 if isinstance(value,dict) and 'pspRankedSkills' in value:
  value=dict(value)
  combined=value.pop('pspRankedSkills')
  if type(combined) is not bool:raise ValueError('Invalid ranked skills toggle')
  for key in psp_ranked_skills.KEYS:value.setdefault(key,combined)
 if value is None:value={'version':1,**{k:False for k in FIELDS}}
 if isinstance(value,dict) and value.get('classLevels') is True:
  value={'classLevelsActiveAtCharLevel':True,'enemyClassLevels':True,**value}
 if isinstance(value,dict):value={**{k:False for k in LATER_FIELDS if k not in value},**value}
 if isinstance(value,dict):value={'formationLimit':0,'trapAiProfile':0,'trapAiEnabled':bool(value.get('trapAiProfile')),'enemyLevelOffset':1,'enemyProficiencySpread':0,'cardObjectiveReplace':False,'cardObjectiveReplacements':list(CARD_REPLACEMENTS_DEFAULT),'enemyTrainingTier':2,'classXpRate':15,'classXpCatchUpRate':None,**{k:list(rule[0]) for k,rule in CLASS_TUNING.items()},'enemyClassRatings':list(ENEMY_CLASS_RATINGS),'enemyItemPool':0,'enemyEquipmentOverrides':{},**statuses.defaults(),**value}
 if isinstance(value,dict):value={**{k:[0,0,0,0] for k in CARD_SETTINGS if k not in value},**value}
 if isinstance(value,dict):
  # Retired settings in older projects and installed runtime receipts.
  for k in _INACTIVE_FIELDS:value.pop(k,None)
  value.pop('openingPortrait',None)
  value.pop('classLevelsLogNumbers',None)
  value.pop('rogueTarotCost',None)
  value.pop('revealEnemyNames',None)
  value.pop('playableGilbald',None)
 if not isinstance(value,dict)or set(value)-{'aiPlusProfiles','aiPlusReplacements',CUSTOM_CLASSES,icon_import.STOCK_SKILL_ICONS,psp_action_skills.VALUES,random_encounters.VALUES,rivals.VALUES,rivals.OMISSIONS,weapon_mods.ROGUE_BALANCE,weapon_mods.THROW_FINISHER_BALANCE}!={'version',*FIELDS,*CARD_SETTINGS,*statuses.defaults(),'formationLimit','trapAiProfile','trapAiEnabled','enemyLevelOffset','enemyProficiencySpread','cardObjectiveReplace','cardObjectiveReplacements','classXpRate','classXpCatchUpRate','enemyTrainingTier',*CLASS_TUNING,'enemyClassRatings','enemyItemPool','enemyEquipmentOverrides'}or type(value['version'])is not int or value['version']!=1 or any(type(value[k])is not bool for k in FIELDS):raise ValueError('Invalid menu mod settings')
 profile_mode = value.get('aiPlusProfiles', '')
 scoring = any(value[key] for key in ('aiStatus', 'aiStatusAll', 'aiChoices'))
 if profile_mode not in ('', 'add', 'remove') or (profile_mode == 'remove' and scoring):
  raise ValueError('Invalid AI Plus profile mode')
 replacements = value.get('aiPlusReplacements', [])
 if not isinstance(replacements, list) or (replacements and (
     profile_mode != 'remove' or len(replacements) != len(ai_choices_data.PROFILES)
     or any(type(i) is not int or not 1 <= i < ai_choices_data.STOCK_AI_ROWS for i in replacements))):
  raise ValueError('Choose two stock AI profiles for AI Plus removal')
 if type(value['formationLimit'])is not int or not 0<=value['formationLimit']<=12:raise ValueError('Formation limit must be between 0 and 12')
 if type(value['trapAiProfile'])is not int or (value['trapAiProfile'] and not 115<=value['trapAiProfile']<=255):raise ValueError('Trap AI needs an added profile between 115 and 255')
 if type(value['trapAiEnabled'])is not bool or (value['trapAiEnabled'] and not value['trapAiProfile']):raise ValueError('Enable Trap AI with a saved profile')
 if type(value['enemyLevelOffset'])is not int or not 0<=value['enemyLevelOffset']<=49:raise ValueError('Extra enemy levels must be an integer between 0 and 49')
 if type(value['enemyProficiencySpread'])is not int or not 0<=value['enemyProficiencySpread']<=10:raise ValueError('Enemy weapon rank spread must be an integer between 0 and 10')
 if type(value['cardObjectiveReplace'])is not bool:raise ValueError('Replace buff card objectives must be on or off')
 card_choices=value['cardObjectiveReplacements']
 if not isinstance(card_choices,list)or not 1<=len(card_choices)<=4 or len(set(card_choices))!=len(card_choices) or any(type(c)is not int or not 1<=c<=255 or c==2 for c in card_choices):
  raise ValueError('Buff card objective replacements must list 1 to 4 different objectives other than "Obtain a buff card."')
 catch_up=value['classXpCatchUpRate']
 if catch_up is not None and (type(catch_up)is not int or not 0<=catch_up<=1000):
  raise ValueError('Class EXP catch-up rate must be an integer from 0 to 1000 or follow the battle rate')
 for key,(defaults,low,high,label) in CLASS_TUNING.items():
  amounts=value[key]
  if type(amounts)is not list or len(amounts)!=len(defaults) or any(type(n)is not int or not low<=n<=high for n in amounts):
   raise ValueError(f'{label} must contain {len(defaults)} whole numbers from {low} to {high}')
 if type(value['enemyTrainingTier']) is not int or not 0<=value['enemyTrainingTier']<=10:
  raise ValueError('Training battle tier must be an integer from 0 to 10')
 ratings=value['enemyClassRatings']
 if type(ratings)is not list or len(ratings)!=10 or any(type(i)is not int or not 0<=i<=10 for i in ratings):
  raise ValueError('Set a fixed and a scaled enemy class rating from 0 to 10 for each chapter')
 if value['enemyClassLevels'] and not value['classLevels']:raise ValueError('Enable Class levels before giving enemies class levels')
 if type(value['classXpRate'])is not int or not 0<=value['classXpRate']<=1000:raise ValueError('Class XP rate must be an integer between 0 and 1000')
 if value['classLevelsActiveAtCharLevel'] and not value['classLevels']:raise ValueError('Enable Class levels to use the active-class option')
 if type(value['enemyItemPool'])is not int or not 0<=value['enemyItemPool']<(1<<len(ENEMY_ITEM_CATEGORIES)):
  raise ValueError('Invalid enemy item categories')
 for key in CARD_SETTINGS:
  cards=value[key]
  if not isinstance(cards,list) or len(cards)!=4 or any(type(card)is not int or card not in CARD_IDS for card in cards):
   raise ValueError('Each starting card loadout needs four valid card choices')
 if value['enemyProficiencyLevel'] and value['enemyProficiency40']:raise ValueError('Choose one enemy weapon proficiency mode')
 for child,parent in psp_equipment_ranks.PARENTS.items():
  if value[child] and not value[parent]:raise ValueError(f'Enable {LABELS[parent]} to use {LABELS[child]}')
 if value['equipmentSetFreeSkills'] and not value['equipmentSetBonuses']:raise ValueError('Enable Equipment Set Bonuses to use slot-free skills')
 if value['specialClassChange'] and not value['modPreparation']:raise ValueError('Special Class Change requires Mod Preparation')
 if value['advancedBeastFamilies'] and not value['specialClassChange']:raise ValueError('Advanced beast families require Special Class Change')
 if value['genericSpecialRecruitment'] and not value['specialClassChange']:raise ValueError('Generic special recruitment requires Special Class Change')
 if any(value[k] for k in battle_encounters.FIGHTS):value[battle_encounters.KEY]=True
 for fight, option in battle_encounters.ONE_TIME_OPTIONS.items():
  if not value[fight]:value[option]=False
 result={'version':1,**{k:value[k]for k in FIELDS},**{k:list(value[k])for k in CARD_SETTINGS},'formationLimit':value['formationLimit'],'trapAiProfile':value['trapAiProfile'],'trapAiEnabled':value['trapAiEnabled'],'enemyLevelOffset':value['enemyLevelOffset'],'enemyProficiencySpread':value['enemyProficiencySpread'],'cardObjectiveReplace':value['cardObjectiveReplace'],'cardObjectiveReplacements':list(value['cardObjectiveReplacements']),'classXpRate':value['classXpRate'],'classXpCatchUpRate':catch_up,'enemyTrainingTier':value['enemyTrainingTier'],**{k:list(value[k]) for k in CLASS_TUNING},'enemyClassRatings':list(ratings),'enemyEquipmentOverrides':equipment_overrides.settings(value['enemyEquipmentOverrides']),'enemyItemPool':value['enemyItemPool'],**statuses.settings(value)}
 result[psp_action_skills.VALUES]=psp_action_skills.values(value)
 result[random_encounters.VALUES]=random_encounters.values(value)
 result[rivals.VALUES]=rivals.rules(value)
 result[rivals.OMISSIONS]=rivals.omissions(value)
 result[weapon_mods.ROGUE_BALANCE]=weapon_mods.rogue_balance(value.get(weapon_mods.ROGUE_BALANCE))
 result[weapon_mods.THROW_FINISHER_BALANCE]=weapon_mods.throw_finisher_balance(value.get(weapon_mods.THROW_FINISHER_BALANCE))
 always=custom_classes(value)
 if always:
  result[CUSTOM_CLASSES]=always
 if profile_mode:
  result['aiPlusProfiles'] = profile_mode
 if replacements:
  result['aiPlusReplacements'] = list(replacements)
 icons=icon_import.stock_skill_icons(value)
 if icons:
  result[icon_import.STOCK_SKILL_ICONS]=icons
 return result

def cards_active(value):
 return any(any(value[key]) for key in CARD_SETTINGS)

def enemy_item_pool_label(mask):
 return ', '.join(label for bit,label in enumerate(ENEMY_ITEM_CATEGORIES) if mask & (1<<bit)) or 'Off'

def enabled_labels(value):
 return [f"Enemy levels (highest deployed +{value['enemyLevelOffset']})" if k=='enemyLevelScaling' else LABELS[k] for k in FIELDS if value[k]] + [label for key,(_,label) in statuses.LOADOUTS.items() if value[key]['conditions']] + ([f"Formation limit ({value['formationLimit']})"] if value['formationLimit'] else []) + ([f"Trap AI (profile {value['trapAiProfile']})"] if value['rougesReborn'] and value['trapAiEnabled'] else []) + [
  label for key,label in [('enemyEquipmentOverrides',LABELS['enemyEquipmentOverrides']),('enemyStartingCards','Enemy starting cards'),('playerStartingCards','Player starting cards')]
  if any(value[key])] + ([f"Enemy items ({enemy_item_pool_label(value['enemyItemPool'])})"] if value['enemyItemPool'] else []) + (
   ['Stock icon choices'] if value.get(icon_import.STOCK_SKILL_ICONS) else [])

def starting_card_ini(value):
 return ''.join('\r\n['+section+']\r\n'+''.join(f'Card{i}={card}\r\n' for i,card in enumerate(value[key],1))
                for key,section in CARD_SETTINGS.items() if any(value[key]))
def project_settings(meta):
 editor=meta.get('editor',{})
 value=editor.get('menuMods')
 if (isinstance(value,dict) and 'equipmentSetBonuses' not in value
     and value.get('modPreparation') is True and editor.get('communityEquipmentSets')):
  value={**value,'equipmentSetBonuses':True}
 if value is not None and not isinstance(value,dict):return settings(value)
 result={**(settings() if value is None else value),versus.MOD_KEY:versus.enabled_in(meta)}
 if editor.get('pspEquipmentRankTest') is True:
  for child,parent in psp_equipment_ranks.PARENTS.items():
   result.setdefault(child, bool(result.get(parent)))
 if shop_hiring.PLAN in editor:
  result.update(shop_hiring.flags(shop_hiring.plan(editor[shop_hiring.PLAN])))
 if (value is None or world_map.EXPANSION not in value) and world_map.requires_expansion(editor):
  result[world_map.EXPANSION]=True
 return settings(result)
def selected(config,name=None):
 if name:return project_settings(config.project(name))
 return settings((config.state().get('menuRuntime')or{}).get('settings'))
def sha(data):return hashlib.sha256(data).hexdigest()
def bundle():
 root=Path(__file__).resolve().parents[1]/'tools/menu_mods'
 manifest=json.loads((root/'manifest.json').read_bytes())
 if manifest.get('format')!='tor-editor-menu-runtime' or manifest.get('version')!=1:
  raise ValueError('The bundled menu mod is missing or changed; reinstall the editor update')
 return manifest
def editor_loader_hashes():
 # Every loader this editor bundles or bundled before; the editor may replace any of them.
 manifest=bundle()
 profiles=(*manifest.get('compatibleExecutables',{}).values(),*manifest.get('pspLegacyLoaders',{}).values())
 return (manifest['dllSHA256'],*(p['dllSHA256'] for p in profiles),class_change.recipe()['dllSHA256'],*weapon_mods.loader_hashes(),*manifest.get('replaces',[]))
def unrecorded(config):
 """Runtime files an earlier editor install left with no receipt here: a new editor
 folder, or a projects folder copied without its hidden state file. Only when
 dinput8.dll is one of the editor's own loaders; any other loader stays another mod's."""
 if (config.state().get('menuRuntime')or{}).get('files'):return []
 dll=runtime_path(config,'dinput8.dll')
 if not dll.is_file() or sha(dll.read_bytes()) not in editor_loader_hashes():return []
 # Only a matching receipt can authorize cleanup of the obsolete artwork bank.
 return [n for n in FILES if n!=rival_report.SIDECAR and runtime_path(config,n).is_file() and (n!=psp_sprites.SIDECAR or runtime_path(config,n).read_bytes().startswith(psp_sprites.MAGIC))]
def enemy_class_ini(v):
 if not v['enemyClassLevels']:return ''
 minimums=''.join(format(n,'X') for n in v['enemyClassMinimums'])
 training=v['enemyTrainingTier']
 rules=''.join(map(str,v['enemySkillRules']))
 return f'\r\n[EnemyClasses]\r\nEnabled=1\r\nTrainingTier={training}\r\nMinimumRatings={minimums}\r\nSkillRules={rules}\r\n'+''.join(
  f"{'Scaled' if i%2 else 'Fixed'}{1+i//2}={rating}\r\n"
  for i,rating in enumerate(v['enemyClassRatings']))+''.join(
  f'ExtraJobs{i}={count}\r\nJobLevelPct{i}={pct}\r\n'
  for i,(count,pct) in enumerate(zip(v['enemyClassCounts'],v['enemyClassPercents']),1))

def ini(value):
 v=settings(value)
 return ('; Managed by TO:R Editor. Configure Integrated mods > Menu controls.\r\n'
  '[FastForward]\r\nEnabled='+str(int(v['fastForward']))+'\r\n\r\n'
  '[UnionLevel]\r\nEnabled='+str(int(v['unionLevel'] or v['levelCap99']))+'\r\n\r\n'
  '[FormationLimit]\r\nUnits='+str(v['formationLimit'])+'\r\n\r\n'
  '[BattleLevelSync]\r\nDisabled='+str(int(v['battleLevelSync']))+'\r\n\r\n'
  + rivals.ini(v)
  + ('[GuaranteedRecruit]\r\nEnabled=1\r\n\r\n' if v['guaranteedRecruit'] else '')
  + ('[GuestControl]\r\nEnabled=1\r\n\r\n' if v['guestPlayerControl'] else '')
  +
  '[EarlyUnlocks]\r\nAutoBattle='+str(int(v['autoBattle']))+'\r\nChariot='+str(int(v['chariot']))+'\r\n\r\n'
  '[AIStatus]\r\nEnabled='+str(int(v['aiStatus']or v['aiStatusAll']))+'\r\nAllProfiles='+str(int(v['aiStatusAll']))+'\r\n'
  'BuffDefaults='+str(int(v['aiDefaultBuffWeight']))+'\r\nHealingDefaults='+str(int(v['aiDefaultHealingWeights']))+'\r\n\r\n'
  '[AIChoices]\r\nEnabled='+str(int(v['aiChoices']))+'\r\n\r\n'
  '[ChapterVideos]\r\nDisabled='+str(int(v['skipChapterVideos']))+'\r\n'
  + ('\r\n[Proficiencies]\r\nEnabled=1\r\n' if v['proficiencyII'] else '')
  + ('\r\n[ThrowReborn]\r\nEnabled=1\r\n' if v['throwReborn'] else '')
  + (weapon_mods.throw_finisher_ini(v[weapon_mods.THROW_FINISHER_BALANCE]) if v['throwReborn'] else '')
  + ('\r\n[RougesReborn]\r\nEnabled=1\r\n' if v['rougesReborn'] else '')
  + (f"\r\n[TrapAI]\r\nProfile={v['trapAiProfile']}\r\n" if v['rougesReborn'] and v['trapAiEnabled'] else '')
  + ('\r\n[HardMode]\r\nEnemyArcherRange=1\r\n' if v['enemyArcherRange'] else '')
  + (f"\r\n[EnemyLevels]\r\nEnabled=1\r\nOffset={v['enemyLevelOffset']}\r\n" if v['enemyLevelScaling'] else '')
  + (f"\r\n[ClassLevels]\r\nEnabled=1\r\nXpRate={v['classXpRate']}\r\nCatchUpRate={v['classXpRate'] if v['classXpCatchUpRate'] is None else v['classXpCatchUpRate']}\r\nActiveClassAtCharacterLevel={int(v['classLevelsActiveAtCharLevel'])}\r\n" if v['classLevels'] else '')
  + f"\r\n[BuffCardSpawns]\r\nDisabled={int(v['disableBuffCardSpawns'])}\r\n"
  + (f"ReplaceObjectives=1\r\nReplacements={','.join(map(str,v['cardObjectiveReplacements']))}\r\n" if v['disableBuffCardSpawns'] and v['cardObjectiveReplace'] else '')
  + ('\r\n[PSPSpellRestoration]\r\nEnabled=1\r\n' if v['pspSpellRuntime'] else '')
  + ('\r\n[PSPActionSkills]\r\nEnabled=1\r\n' if v[psp_action_skills.KEY] else '')
  + ('\r\n[PSPSupportSkills]\r\nEnabled=1\r\n' if v['pspSupportSkills'] and v['pspSpellRuntime'] else '')
  + ('\r\n[PSPResistSkills]\r\nEnabled=1\r\n' if v['pspResistSkills'] and v['pspSpellRuntime'] else '')
  + ('\r\n[PSPResourceSkills]\r\nEnabled=1\r\n' if v[psp_resource_skills.KEY] or v['pspSpellRuntime'] else '')
  + (f"\r\n[PSPRankedSkills]\r\nEnabled=1\r\nLoremaster={int(v[psp_ranked_skills.LORE])}\r\nAugment={int(v[psp_ranked_skills.AUGMENT])}\r\n" if psp_ranked_skills.enabled(v) else '')
  + (f"\r\n[PSPEquipmentRanks]\r\nLoremaster={int(v[psp_equipment_ranks.LORE])}\r\nAugment={int(v[psp_equipment_ranks.AUGMENT])}\r\n"
     if any(v[key] for key in psp_equipment_ranks.PARENTS) else '')
  + (psp_action_skills.value_ini(v[psp_action_skills.VALUES]) if v[psp_action_skills.KEY] or v[psp_resource_skills.KEY] or psp_ranked_skills.enabled(v) else '')
  + icon_import.stock_skill_icons_ini(v)
  + (random_encounters.ini(v[random_encounters.VALUES]) if v[random_encounters.KEY] else '')
  + ('\r\n[EnemyFinishers]\r\nEnabled=1\r\n' if v['enemyFinishers'] else '')
  + ('\r\n[EnemyProficiency]\r\nEnabled=1\r\n' if v['enemyProficiency40'] else '')
  + (f"\r\n[EnemyProficiency]\r\nScaleToLevel=1\r\nSpread={v['enemyProficiencySpread']}\r\n" if v['enemyProficiencyLevel'] else '')
  + ('\r\n[EnemyEquipment]\r\n'
     'Randomize='+str(int(v['enemyRandomEquipment']))+'\r\n'
     'Gear='+str(int(v['enemyAutoGear']))+'\r\n'
     'RareGear='+str(int(v['enemyAutoRareGear']))+'\r\n'
     'HeavenlyWeapons='+str(int(v['enemyAutoHeavenlyWeapons']))+'\r\n'
     'Accessories='+str(int(v['enemyAutoAccessories']))+'\r\n'
     'MovementGear='+str(int(v['enemyAutoMovement']))+'\r\n'
     'ForceCrest='+str(int(v['enemyForceCrestOfFire']))+'\r\n'
     +equipment_overrides.ini(v['enemyEquipmentOverrides'])
     if any(v[k] for k in ('enemyEquipmentOverrides', 'enemyRandomEquipment', 'enemyAutoGear', 'enemyAutoRareGear', 'enemyAutoHeavenlyWeapons', 'enemyAutoAccessories', 'enemyAutoMovement', 'enemyForceCrestOfFire')) else '')
  + enemy_class_ini(v)
  + ('\r\n[EnemySkills]\r\nEnabled=1\r\n' if v['enemyRandomSkills'] else '')
  + ('\r\n[EnemySpells]\r\nEnabled=1\r\n' if v['enemyRandomSpells'] else '')
  + (f"\r\n[EnemyItems]\r\nPool={v['enemyItemPool']}\r\n" if v['enemyItemPool'] else '')
  + ('\r\n[AIMPRecovery]\r\nEnabled=1\r\n' if v['aiEnemyMpRecovery'] else '')
  + "".join(f"\r\n[{section}]\r\nEnabled={int(v[key])}\r\n" for key,section in {**BUG_FIX_SECTIONS,**MISC_SECTIONS,**EQUIPMENT_SECTIONS}.items())
  + ('\r\n[BattleCapacity]\r\nEnabled=1\r\n' if v[battle_encounters.KEY] or v[multiplayer.KEY] else '')
  + ('\r\n[LiftThrow]\r\nEnabled=1\r\n' if v['liftThrow'] else '')
  + ('\r\n[Multiplayer]\r\nEnabled=1\r\n' if v[multiplayer.KEY] else '')
  + rush_mode.ini(v)
  + starting_card_ini(v)+statuses.ini(v)).encode('ascii')

def select_loader(value,executable_hash,sets=False):
 root=Path(__file__).resolve().parents[1]/'tools/menu_mods'
 manifest=bundle()
 if value['liftThrow'] and executable_hash!=battle_encounters.STEAM_HASH:
  raise ValueError('Lift and Throw requires Steam 1.0.8.0')
 if value[psp_sprites.KEY] and executable_hash!=battle_encounters.STEAM_HASH:
  raise ValueError('Retro Sprite Mod requires Steam 1.0.8.0')
 rush_mode.validate(value,executable_hash==battle_encounters.STEAM_HASH)
 if value[multiplayer.KEY]:
  if executable_hash!=battle_encounters.STEAM_HASH:raise ValueError('Local multiplayer requires Steam 1.0.8.0')
  if value[versus.MOD_KEY]:raise ValueError('Turn off AI Versus Mode to play local multiplayer')
 if (value[psp_action_skills.KEY] or value[psp_resource_skills.KEY] or psp_ranked_skills.enabled(value)) and executable_hash!=battle_encounters.STEAM_HASH:
  raise ValueError('Experimental PSP skills require Steam 1.0.8.0')
 if value[rivals.KEY] and executable_hash!=battle_encounters.STEAM_HASH:
  raise ValueError('Rivals of Valeria requires Steam 1.0.8.0')
 if value['classLevels'] and executable_hash!=battle_encounters.STEAM_HASH:
  raise ValueError('Class levels require Steam 1.0.8.0')
 if value[random_encounters.KEY] and executable_hash!=battle_encounters.STEAM_HASH:
  raise ValueError('PSP random battles require Steam 1.0.8.0')
 if value[battle_encounters.KEY] and executable_hash!=battle_encounters.STEAM_HASH:
  raise ValueError('The expanded battle limit and its encounters require Steam 1.0.8.0')
 if executable_hash!=manifest['executableSHA256']:
  profile=manifest.get('compatibleExecutables',{}).get(executable_hash)
  if profile is None:
   raise ValueError('This menu mod does not support the selected game executable version')
  requested={key:LABELS[key] for key in FIELDS if value[key] and key not in ('modPreparation',versus.MOD_KEY,world_map.EXPANSION,'genericClassBodies')}
  for option in shop_hiring.OPTIONS[1:]:
   if option in requested:
    requested[shop_hiring.KEY]=requested.pop(option)
  if value['enemyItemPool']:requested['enemyItemPool']=LABELS['enemyItemPool']
  if value['enemyEquipmentOverrides']:requested['enemyEquipmentOverrides']=LABELS['enemyEquipmentOverrides']
  if value['formationLimit']:requested['formationLimit']='Formation limit'
  if cards_active(value):requested['startingCards']='Starting cards'
  if statuses.active(value):requested['startingStatuses']='Starting statuses'
  if sets:requested['expandedRuntime']='Equipment sets or Mod Preparation runtime'
  missing=[label for key,label in requested.items() if key not in profile['settings']]
  if missing:
   raise ValueError(f"These options are unavailable on {profile['label']}: "+', '.join(missing))
 else:
  variant='throw' if value['throwReborn'] else 'standard'
  profile=manifest['pspLegacyLoaders'][variant]
 data=(root/profile['loader']).read_bytes()
 if sha(data)!=profile['dllSHA256']:
  raise ValueError('The bundled game runtime is missing or changed. Reinstall the editor update.')
 return data
def game_root(config):return config.data_root.resolve().parent
def runtime_path(config,name):
 if name not in FILES:raise ValueError('Invalid menu runtime file')
 root=game_root(config);p=root/name
 if p.resolve()!=p or p.is_symlink() or (p.parent.exists() and not p.parent.is_dir()):
  raise ValueError('Menu runtime target must be a regular file inside the game folder')
 if p.exists()and not p.is_file():raise ValueError('Menu runtime target is not a file')
 return p
def assert_game_closed(config):
 if os.name!='nt':return
 command="Get-Process -ErrorAction Stop | Where-Object { $_.ProcessName -match 'Tactics.*Ogre' } | Select-Object Id,Path | ConvertTo-Json -Compress"
 try:r=subprocess.run(['powershell.exe','-NoProfile','-NonInteractive','-Command',command],capture_output=True,text=True,check=True,timeout=15,creationflags=subprocess.CREATE_NO_WINDOW)
 except(subprocess.SubprocessError,OSError)as e:raise ValueError('Could not check whether the game is closed; game files were preserved')from e
 rows=json.loads(r.stdout)if r.stdout.strip()else[]
 if isinstance(rows,dict):rows=[rows]
 target=(game_root(config)/'Tactics Ogre Reborn.exe').resolve()
 if any(not row.get('Path')or Path(row['Path']).resolve()==target for row in rows):raise ValueError('Close Tactics Ogre Reborn before applying or removing game files. Project settings can be saved while it is running.')
def custom_icon_ini(enabled):
 return b'\r\n[CustomIcons]\r\nEnabled=1\r\n' if enabled else b''

def battle_capacity_supported(config):
 exe=game_root(config)/'Tactics Ogre Reborn.exe'
 return exe.is_file() and sha(exe.read_bytes())==battle_encounters.STEAM_HASH

def validate_world_event_expansion(config,project,value):
 if value[world_map.EXPANSION]:
  if not project:raise ValueError('Open a project to use World Map Event Expansion')
  if not battle_capacity_supported(config):raise ValueError('World Map Event Expansion requires Steam 1.0.8.0')

def shop_hiring_config(meta,value,read=None):
 editor=meta.get('editor',{})
 hiring=shop_hiring.configuration(editor,value)
 if hiring['mode']=='stock':return b''
 random=hiring['mode']=='random'
 roster=shop_hiring.random_pool(hiring) if random else shop_hiring.settings(editor.get(shop_hiring.ROSTER))[:shop_hiring.SLOTS]
 if len(roster)<shop_hiring.SLOTS:
  raise ValueError('Shop hiring needs at least ten eligible choices in Random pool. Add more choices or enable another group.')
 if len(roster)>shop_hiring.MAX_POOL:
  raise ValueError(f'Shop hiring supports up to {shop_hiring.MAX_POOL} total pool choices.')
 if read is not None:
  shop_hiring.validate(read(shop_hiring.BATTLE),roster)
 return shop_hiring.ini(roster,random and hiring['afterBattle'],random and hiring['onOpen'],random)

def battle_pilot_applied(config,applied):
 # The two local prototypes predate runtime receipts. Match the exact DLL,
 # marker and applied project before allowing an integrated Apply to replace it.
 prototypes={
  'The Final Showdown - 62 Units Replay':'672e16f64e136ce056a3dd33382893d37387cab6009d5234017f2411ea7fdc92',
  'The Walking Dead':'b49db5f22b57c63b79f9ebb735bb167bf1fbdef4a8770aa4ae292a4b34de88c6',
 }
 expected=prototypes.get(applied.get('name'))
 if not expected:return False
 marker,dll=(runtime_path(config,key) for key in (PILOT_MARKER,'dinput8.dll'))
 return (marker.is_file() and marker.read_bytes()==b'[FinalShowdown]\r\nStage=176\r\nCapacity=62\r\n'
         and dll.is_file() and sha(dll.read_bytes())==expected)

def validate_expanded_loadout(config,project,value):
 if value[loadout_controls.KEY]:
  if not project:raise ValueError('Open a project to use expanded spell and skill slots')
  if not battle_capacity_supported(config):raise ValueError('Expanded spell and skill slots require Steam 1.0.8.0')

def prepare(config,value,project=None,class_payload=None,custom_icons=False,read=None,*,item_text_section=b''):
 v=settings(value)
 validate_world_event_expansion(config,project,v)
 validate_expanded_loadout(config,project,v)
 if v[battle_encounters.KEY] and not project:raise ValueError('Open a project to use the expanded battle limit')
 if v['dorgaluaXLFix'] and not project:raise ValueError('Open a project to use the XL Dorgalua fix')
 if v['pspSpriteFilter'] and not project:raise ValueError('Open a project to filter battle sprites')
 if v['genericClassBodies'] and not project:raise ValueError('Open a project to use the generic class fix')
 if v['pspSpellRuntime'] and not project:raise ValueError('Open a project to use the PSP spell status fixes')
 if v[psp_action_skills.KEY] and not project:raise ValueError('Open a project to use experimental PSP action skills')
 if v[psp_resource_skills.KEY] and not project:raise ValueError('Open a project to use experimental PSP resource skills')
 if v.get(icon_import.STOCK_SKILL_ICONS) and not project:raise ValueError('Open a project to change icons')
 if not project and any(v[k] for k in ENEMY_LOADOUT_FIELDS):raise ValueError('Open a project to use the enemy loadout options')
 if v['aiChoices'] and not project:raise ValueError('Open a project to add Buff / Debuff Auto Battle buttons')
 if v['aiChoices'] and not(v['aiStatus']or v['aiStatusAll']):raise ValueError('Enable AI status scoring with the Buff / Debuff buttons')
 if v['equipmentSetBonuses'] and not project:raise ValueError('Open a project to use Equipment Set Bonuses')
 if v['modPreparation'] and not project:raise ValueError('Open a project to use Mod Preparation')
 if any(v[key] for key in shop_hiring.OPTIONS) and not project:raise ValueError('Open a project to customize shop hiring')
 if weapon_mods.active(v) and not project:raise ValueError('Open a project to use Proficiency II, Throw Reborn or Rouges Reborn')
 if v['enemyArcherRange'] and not project:raise ValueError('Open a project to use Hard Mode')
 if v['levelCap99'] and not project:raise ValueError('Open a project to raise the player level cap')
 if v['enemyLevelScaling'] and not project:raise ValueError('Open a project to scale enemy levels')
 if statuses.active(v) and not project:raise ValueError('Open a project to configure starting statuses')
 if cards_active(v) and not project:raise ValueError('Open a project to configure starting cards')
 if v[rivals.KEY] and not project:raise ValueError('Open a project to use Rivals of Valeria')
 if v['specialClassChange'] and not class_payload:raise ValueError('Special Class Change is built when you preview Apply project or export')
 meta=config.project(project) if project else {}
 if v[versus.MOD_KEY] and not project:raise ValueError('Open a project to use Versus')
 sets=modprep_sets.runtime(meta,v['equipmentSetBonuses'],v['equipmentSetFreeSkills'])
 permissions=modprep_equipperms.runtime(meta,v['modPreparation'])
 advanced=bool(sets or permissions)
 action_skills_pilot=meta.get('editor',{}).get('pspActionSkillsPilot') is True
 pilot=versus.enabled_in(meta)
 if v[multiplayer.KEY]:
  if not project:raise ValueError('Open a project to enable local multiplayer')
  if pilot or v[versus.MOD_KEY]:raise ValueError('Turn off AI Versus Mode to play local multiplayer')
 v[versus.MOD_KEY]=pilot
 if pilot:rush_mode.validate(v,True)
 owned=config.state().get('menuRuntime')or{}
 queue_key=sha(json.dumps(meta,sort_keys=True,separators=(',',':')).encode('utf-8'))[:16] if pilot else None
 if pilot and v['formationLimit'] not in (0,1):raise ValueError('Versus needs one spectator slot. Set Formation Limit to one or disable it.')
 sections=modprep_sets.ini(sets,v['equipmentSetFreeSkills'])+modprep_equipperms.ini(permissions)
 people=custom_people.runtime(meta) if project else b''
 sections+=custom_people.ini(people)
 sections+=custom_icon_ini(custom_icons)
 sections+=custom_classes_ini(v)
 sections+=item_text_section
 hiring_section=shop_hiring_config(meta,v,read)
 sections+=hiring_section
 atlas=None
 if v[rivals.KEY] and not pilot:
  placement,atlas=rivals.placement_files(read)
  sections+=placement
 if v[loadout_controls.KEY] and read is not None:sections+=loadout_controls.ini(read)
 encounters=battle_encounters.selected(v,world_map.custom(v,meta.get('editor',{}))) if project else {}
 active=action_skills_pilot or pilot or custom_icons or advanced or bool(custom_classes(v)) or any(v[k]for k in FIELDS if k not in ('modPreparation','equipmentSetBonuses','advancedBeastFamilies',world_map.EXPANSION,'genericClassBodies')) or cards_active(v) or statuses.active(v) or v['formationLimit']>0 or bool(v['enemyItemPool'] or v['enemyEquipmentOverrides']);recorded=owned.get('files',{})
 active=active or bool(item_text_section or v.get(icon_import.STOCK_SKILL_ICONS)) or bool(people)
 if not isinstance(recorded,dict)or any(k not in FILES for k in recorded):raise ValueError('Invalid installed menu runtime receipt')
 current={n:runtime_path(config,n).read_bytes()
          if (n!=rival_report.SIDECAR or n in recorded) and runtime_path(config,n).exists()
          else None for n in FILES}
 # an earlier bundled build the editor installed itself may be replaced by this one
 if recorded and recorded.get('dinput8.dll') not in editor_loader_hashes():raise ValueError('The installed menu loader belongs to another version/mod; it has been preserved')
 # The editor's own loader with no receipt here (lost state): take it over so Apply
 # and Restore originals can replace or remove it instead of leaving it running.
 adopted=[] if recorded else unrecorded(config)
 if adopted:recorded={n:sha(current[n]) for n in adopted}
 if not recorded and project and v[battle_encounters.KEY] and battle_pilot_applied(config,config.state().get('applied') or {}):
  recorded={key:sha(current[key]) for key in ('dinput8.dll',PILOT_MARKER)}
 if rush_mode.SIDECAR not in recorded and rush_mode.ours(current[rush_mode.SIDECAR]):recorded={**recorded,rush_mode.SIDECAR:sha(current[rush_mode.SIDECAR])}
 for name,expected in recorded.items():
  if current[name]is not None and sha(current[name])!=expected:raise ValueError(name+' was changed outside the editor. It has been preserved.')
 desired={n:None for n in FILES}
 if atlas is not None:desired[rivals.rival_maps.SIDECAR]=atlas
 executable_hash=None
 if active or class_payload or encounters:
  exe=game_root(config)/'Tactics Ogre Reborn.exe'
  if not exe.is_file():raise ValueError('The selected game folder is missing Tactics Ogre Reborn.exe')
  executable_hash=sha(exe.read_bytes())
  expanded_routes=any(fight['node']>=64 for fight in encounters.values())
  if any('completionFlag' in fight for fight in encounters.values()) and executable_hash!=battle_encounters.STEAM_HASH:
   raise ValueError('One-time world map battles require Steam 1.0.8.0.')
  if expanded_routes and executable_hash!=battle_encounters.STEAM_HASH:
   raise ValueError('The expanded world-map road network requires the supported Steam executable.')
  if people and executable_hash!=battle_encounters.STEAM_HASH:raise ValueError('Warren Report People entries for project characters require Steam 1.0.8.0')
  if action_skills_pilot and not v[psp_action_skills.KEY]:
   if executable_hash!=battle_encounters.STEAM_HASH:raise ValueError('The PSP action skill test requires Steam 1.0.8.0')
   sections+=b'\r\n[PSPActionSkills]\r\nEnabled=1\r\n'
  if encounters and executable_hash==battle_encounters.STEAM_HASH:
   active=True
   sections+=b'\r\n[WorldMapBattles]\r\n'
   if expanded_routes:
    sections+=b'ExpandedRoutes=1\r\n'
   for i,fight in enumerate(encounters.values(),1):
    sections+=f"Stage{i}={fight['stage']}\r\n".encode('ascii')
    if 'completionFlag' in fight:
     sections+=f"ClearFlag{i}={fight['completionFlag']}\r\n".encode('ascii')
  if pilot:
   sections+=versus.pilot_ini(meta,executable_hash==battle_encounters.STEAM_HASH,v[battle_encounters.KEY],queue_key)
 if v[psp_sprites.KEY]:
  if executable_hash!=battle_encounters.STEAM_HASH:raise ValueError('Retro Sprite Mod requires Steam 1.0.8.0')
  sections+=b'\r\n[PSPSpriteFilter]\r\nEnabled=1\r\n'
 if active and not class_payload:
  desired.update({'dinput8.dll':select_loader(v,executable_hash,advanced),'menu-mods.ini':ini(v)+sections})
 if class_payload:
  section,sidecars=class_payload
  desired.update(sidecars)
  desired.update({'dinput8.dll':select_loader(v,executable_hash,advanced),'menu-mods.ini':ini(v)+b'\r\n'+section+sections})
 if v[multiplayer.KEY]:
  desired[multiplayer.SIDECAR]=multiplayer.build(read or (lambda rel:config.resolve(rel).read_bytes()))
 if v[rush_mode.KEY]:desired[rush_mode.SIDECAR]=rush_mode.data()
 if sets:desired[modprep_sets.FILE]=sets
 if permissions:desired[modprep_equipperms.FILE]=permissions
 if people:desired[custom_people.FILE]=people
 if v[psp_action_skills.KEY] or action_skills_pilot:
  desired[psp_action_skills.SIDECAR] = psp_action_skills.atlases(read) if read else current[psp_action_skills.SIDECAR]
 desired.update(weapon_mods.rogue_files(v))
 if v['dorgaluaXLFix']:
  sprite = read(dorgalua_xl.SPRITE) if read else config.resolve(dorgalua_xl.SPRITE).read_bytes()
  desired[dorgalua_xl.SIDECAR] = dorgalua_xl.roster_sidecar(sprite)
 if hiring_section and read is not None:
  # Both supported game builds draw Hire previews from the project's standing poses.
  registrations=art_registry.characters(meta.get('editor',{}).get('customCharacters',meta.get('customCharacters')))
  characters=[(c['actor'],'object/'+c['stem']+'.dat') for c in registrations]
  desired[hire_sprites.SIDECAR]=hire_sprites.build(read,characters)
 for name,data in desired.items():
  if data is not None and current[name] is not None and name not in recorded:
   raise ValueError(name+' belongs to another mod. The editor will not overwrite its loader or configuration.')
 entries=[]
 for name in FILES:
  # Disabling an unowned runtime never deletes somebody else's files.
  if desired[name] is None and name not in recorded:continue
  if current[name]!=desired[name]:entries.append({'name':name,'before':current[name],'after':desired[name]})
 receipt={'version':1,'project':project,'settings':v,'files':{n:sha(d)for n,d in desired.items()if d is not None}}if active else None
 if pilot:receipt.update(versusQueue=queue_key,versusRelics=True,versusNames=True,versusStats=True,versusAutoLaunch=True,versusSmallTeams=True,versusMaxTeamSize=max(versus.TEAM_SIZES))
 return {'entries':entries,'receipt':receipt,'settings':v,'public':{'pspSpriteCount':len(psp_sprites.CATALOG) if v[psp_sprites.KEY] else 0,'changed':[e['name']for e in entries],'enabled':enabled_labels(v),'requiresRestart':bool(entries),'adopted':adopted}}
def snapshot_restore(config,plan,atomic):
 for e in plan['entries']:
  p=runtime_path(config,e['name'])
  if e['before']is None:
   if p.exists():p.unlink()
  else:atomic(p,e['before'])
def deploy(config,plan,atomic):
 entries=plan['entries']
 if not entries:return plan['receipt'],[]
 assert_game_closed(config)
 for e in entries:
  p=runtime_path(config,e['name']);current=p.read_bytes()if p.exists()else None
  if current!=e['before']:raise ValueError('Menu runtime changed during preview; reload before applying')
 backup=config.backup_root.parent/('menu-runtime-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S')+'-'+uuid.uuid4().hex[:8]);backup.mkdir(parents=True)
 for e in entries:
  if e['before']is not None:
   path=backup/e['name'];path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(e['before'])
 (backup/'manifest.json').write_text(json.dumps({'files':[{'name':e['name'],'before':sha(e['before'])if e['before']is not None else None,'after':sha(e['after'])if e['after']is not None else None}for e in entries],'settings':plan['settings']},indent=2))
 try:
  for e in entries:
   p=runtime_path(config,e['name'])
   if e['after']is None:
    if p.exists():p.unlink()
   else:
    p.parent.mkdir(parents=True,exist_ok=True)
    atomic(p,e['after'])
   if(p.read_bytes()if p.exists()else None)!=e['after']:raise OSError('Menu runtime installation did not verify')
 except Exception:
  snapshot_restore(config,plan,atomic);raise
 return plan['receipt'],[e['name']for e in entries]
def info(config):
 name=config.open_project();value=selected(config,name);owned=config.state().get('menuRuntime')or{};available=True;error=None
 try:
  public={'changed':[],'enabled':enabled_labels(value),'requiresRestart':False} if value['specialClassChange'] or value.get(rivals.KEY) or value[multiplayer.KEY] or value[psp_sprites.KEY] else prepare(config,value,name)['public']
 except(ValueError,OSError)as e:available=False;error=str(e);public={'changed':[],'enabled':enabled_labels(value),'requiresRestart':False}
 editor=config.project(name).get('editor',{}) if name else {}
 groups=modprep_groups.settings(editor.get('communityClassGroups'))
 builtin=modprep_groups.override_settings(editor.get(modprep_groups.OVERRIDES))
 sets=modprep_sets.settings(editor.get('communityEquipmentSets'))
 spell_sets=modprep_spellsets.settings(editor.get('communitySpellSets'))
 skill_sets=modprep_spellsets.settings(editor.get('communitySkillSets'),'skill')
 permissions=modprep_equipperms.settings(editor.get('communityEquipmentPermissions'))
 menu=(class_change.ROOT/'linked-512/modprep-classmenu.bin').read_bytes()
 icons=class_change.menu_class_icons(menu)
 class_ids=[int(klass) for klass in icons if int(klass)>=80]
 return {'version':1,'project':name,'settings':value,'installed':bool(owned),'installedSettings':settings(owned.get('settings')),'available':available,'error':error,'plan':public,
         'pspRankedGroups':psp_ranked_skills.CONTROLS,
         'rogueBalanceFields':weapon_mods.ROGUE_BALANCE_GROUPS,
         'throwFinisherFields':weapon_mods.THROW_FINISHER_FIELDS,
         'worldEventExpansionRequired':world_map.requires_expansion(editor),
         'shopHiringRoster':shop_hiring.settings(editor.get(shop_hiring.ROSTER))[:shop_hiring.SLOTS],
         shop_hiring.PLAN:shop_hiring.configuration(editor,value),
         'shopHiringPresets':shop_hiring.presets(),'shopHiringMaxChoices':shop_hiring.MAX_CHOICES,'shopHiringMaxPool':shop_hiring.MAX_POOL,
         'stockShopHiringRoster':shop_hiring.stock(),
         shop_hiring.ROTATE:editor.get(shop_hiring.ROTATE) is True,
         shop_hiring.REOPEN:editor.get(shop_hiring.REOPEN) is True,
         'versusLegacy':bool((pilot:=editor.get(versus.PILOT_KEY)) and not pilot.get('queueOnly')),
         'capacityPlan':modprep_groups.PLAN,'itemPool':class_change.item_pool(class_change.recipe()),
         'communityClassGroups':groups,'additionalClassChoices':class_ids,'communityEquipmentSets':sets,
         'builtinClassGroups':class_change.group_catalog(value['advancedBeastFamilies']) if value['specialClassChange'] else [],
         modprep_groups.OVERRIDES:builtin,'specialClassMenuIcons':icons if value['specialClassChange'] else {},
         'specialClassMarks':class_change.menu_class_marks(menu) if value['specialClassChange'] else {},
         'equipmentSetSlots':{'first':modprep_sets.FIRST,'limit':modprep_sets.LIMIT},
         'communitySpellSets':spell_sets,'spellSetSlots':{'first':modprep_spellsets.FIRST,'limit':modprep_spellsets.LIMIT},
         'communitySkillSets':skill_sets,'skillSetSlots':{'first':modprep_spellsets.FIRST,'limit':modprep_spellsets.SKILL_LIMIT},
         'communityEquipmentPermissions':permissions,'equipmentPermissionSlots':{'first':modprep_equipperms.FIRST,'limit':modprep_equipperms.LIMIT},
         custom_people.KEY:custom_people.settings(editor.get(custom_people.KEY))}
def validate_versus(config,name,value,meta):
 rush_mode.validate(value,battle_capacity_supported(config))
 if value[multiplayer.KEY]:
  if not name:raise ValueError('Open a project to enable local multiplayer')
  if not battle_capacity_supported(config):raise ValueError('Local multiplayer requires Steam 1.0.8.0')
  if value[versus.MOD_KEY]:raise ValueError('Turn off AI Versus Mode to play local multiplayer')
 if value[versus.MOD_KEY]:
  if not name:raise ValueError('Open a project to use Versus')
  if not battle_capacity_supported(config):raise ValueError('Versus requires Steam 1.0.8.0')
  if value['formationLimit'] not in (0,1):raise ValueError('Versus needs one spectator slot. Set Formation Limit to one or disable it.')
 else:
  legacy=meta.get('editor',{}).get(versus.PILOT_KEY)
  if legacy and not legacy.get('queueOnly'):
   raise ValueError('This project contains a built-in Training fight. Use a separate project for regular Training.')

def save(config,body,atomic):
 if not isinstance(body,dict)or 'settings'not in body or body.get('project')!=config.open_project()or body.get('dataRoot')!=str(config.data_root):raise ValueError('Game/project changed or settings are missing; reload before saving menu settings')
 value=settings(body.get('settings'));name=config.open_project()
 meta=config.project(name) if name else {}
 if name and 'liftThrow' not in body['settings']:value['liftThrow']=project_settings(meta)['liftThrow']
 if name and multiplayer.KEY not in body['settings']:value[multiplayer.KEY]=project_settings(meta)[multiplayer.KEY]
 if name and rush_mode.KEY not in body['settings']:value[rush_mode.KEY]=project_settings(meta)[rush_mode.KEY]
 if name and versus.MOD_KEY not in body['settings']:value[versus.MOD_KEY]=versus.enabled_in(meta)
 if name and world_map.EXPANSION not in body['settings']:
  value[world_map.EXPANSION]=project_settings(meta)[world_map.EXPANSION]
 for key in (*shop_hiring.OPTIONS,'pspSpriteFilter'):
  if name and key not in body['settings']:
   value[key]=project_settings(meta)[key]
 if name and body.get('keepSavedExpandedBattleLimit') is True:
  value[battle_encounters.KEY]=project_settings(meta)[battle_encounters.KEY] or any(value[k] for k in battle_encounters.FIGHTS)
 validate_versus(config,name,value,meta)
 validate_world_event_expansion(config,name,value)
 validate_expanded_loadout(config,name,value)
 if value[battle_encounters.KEY]:
  if not name:raise ValueError('Open a project to use the expanded battle limit')
  if not battle_capacity_supported(config):raise ValueError('The expanded battle limit and its encounters require Steam 1.0.8.0')
 if value[rivals.KEY] and (not name or not battle_capacity_supported(config)):raise ValueError('Open a Steam 1.0.8.0 project for Rivals of Valeria')
 if value['classLevels'] and not name:raise ValueError('Open a project to apply Class levels, Class EXP Charms and the results layout')
 if value['dorgaluaXLFix'] and not name:raise ValueError('Open a project to use the XL Dorgalua fix')
 if value['pspSpriteFilter'] and not name:raise ValueError('Open a project to filter battle sprites')
 if value['pspSpriteFilter'] and not battle_capacity_supported(config):raise ValueError('Retro Sprite Mod requires Steam 1.0.8.0')
 if value['genericClassBodies'] and not name:raise ValueError('Open a project to use the generic class fix')
 if value['pspSpellRuntime'] and not name:raise ValueError('Open a project to use the PSP spell status fixes')
 if psp_ranked_skills.enabled(value) and (not name or not battle_capacity_supported(config)):raise ValueError('Ranked PSP skills require a project and Steam 1.0.8.0')
 if value['pspSupportSkills'] or value['pspResistSkills']:
  if not value['pspSpellRuntime']:raise ValueError('PSP support and Resist skills need PSP spell restoration')
  if not battle_capacity_supported(config):raise ValueError('PSP support and Resist skills require Steam 1.0.8.0')
 if value[psp_action_skills.KEY]:
  if not name:raise ValueError('Open a project to use experimental PSP action skills')
  if not battle_capacity_supported(config):raise ValueError('Experimental PSP action skills require Steam 1.0.8.0')
 if value[psp_resource_skills.KEY]:
  if not name:raise ValueError('Open a project to use experimental PSP resource skills')
  if not battle_capacity_supported(config):raise ValueError('Experimental PSP resource skills require Steam 1.0.8.0')
 if not name and any(value[k] for k in ENEMY_LOADOUT_FIELDS):raise ValueError('Open a project to use the enemy loadout options')
 if value['aiChoices']and not name:raise ValueError('Open a project to add Buff / Debuff Auto Battle buttons')
 if value.get('aiPlusProfiles') and not name:raise ValueError('Open a project to change the integrated AI Plus profiles')
 if value['aiChoices']and not(value['aiStatus']or value['aiStatusAll']):raise ValueError('Enable AI status scoring with the Buff / Debuff buttons')
 if value['levelCap99']and not name:raise ValueError('Open a project to raise the player level cap')
 if value['enemyLevelScaling']and not name:raise ValueError('Open a project to scale enemy levels')
 if value['equipmentSetBonuses']and not name:raise ValueError('Open a project to use Equipment Set Bonuses')
 if value['modPreparation']and not name:raise ValueError('Open a project to use Mod Preparation')
 if not name and (any(value[key] for key in shop_hiring.OPTIONS) or any(key in body for key in (shop_hiring.ROSTER,shop_hiring.PLAN,shop_hiring.ROTATE,shop_hiring.REOPEN))):
  raise ValueError('Open a project to customize shop hiring')
 if name:
  editor=meta.setdefault('editor',{})
  if editor.get(world_map.KEY):
   world_map.custom(value,editor)
  editor['menuMods']=stored_settings(editor,value)
  if 'communityClassGroups' in body:editor['communityClassGroups']=modprep_groups.settings(body['communityClassGroups'])
  if modprep_groups.OVERRIDES in body:editor[modprep_groups.OVERRIDES]=modprep_groups.override_settings(body[modprep_groups.OVERRIDES])
  if 'communityEquipmentSets' in body:editor['communityEquipmentSets']=modprep_sets.settings(body['communityEquipmentSets'])
  if 'communitySpellSets' in body:editor['communitySpellSets']=modprep_spellsets.settings(body['communitySpellSets'])
  if 'communitySkillSets' in body:editor['communitySkillSets']=modprep_spellsets.settings(body['communitySkillSets'],'skill')
  if 'communityEquipmentPermissions' in body:editor['communityEquipmentPermissions']=modprep_equipperms.settings(body['communityEquipmentPermissions'])
  if custom_people.KEY in body:editor[custom_people.KEY]=custom_people.settings(body[custom_people.KEY])
  if shop_hiring.ROSTER in body:
   editor[shop_hiring.ROSTER]=shop_hiring.settings(body[shop_hiring.ROSTER])
  if shop_hiring.PLAN in body:
   editor[shop_hiring.PLAN]=shop_hiring.plan(body[shop_hiring.PLAN])
  if shop_hiring.PLAN in editor:
   value.update(shop_hiring.flags(shop_hiring.plan(editor[shop_hiring.PLAN])))
  for key in (shop_hiring.ROTATE,shop_hiring.REOPEN):
   if key in body:
    if type(body[key]) is not bool:raise ValueError('Invalid shop hiring rotation setting')
    editor[key]=body[key]
  config.save_project(name,meta);return {'saved':True,'project':name,'gameChanged':False,'expandedBattleLimit':value[battle_encounters.KEY]}
 if any(k in body for k in (modprep_groups.OVERRIDES,'communityClassGroups','communityEquipmentSets','communitySpellSets','communitySkillSets','communityEquipmentPermissions',custom_people.KEY)):raise ValueError('Open a project to save class groups and sets')
 installed=settings((config.state().get('menuRuntime')or{}).get('settings'))
 if value.get(icon_import.STOCK_SKILL_ICONS) or installed.get(icon_import.STOCK_SKILL_ICONS):
  raise ValueError('Open the applied project to change its icons')
 if (config.state().get('applied') or {}).get('playableGilbaldFiles') or any(installed[key] for key in shop_hiring.OPTIONS):
  raise ValueError('Open a project and use Apply Project to change shop hiring.')
 runtime_files=(config.state().get('menuRuntime')or{}).get('files',{})
 if installed[multiplayer.KEY]:raise ValueError('Open the applied project to change local multiplayer')
 if (config.state().get('menuRuntime') or {}).get('versusQueue') or any(installed[k] for k in ENEMY_LOADOUT_FIELDS) or installed[battle_encounters.KEY] or installed[world_map.EXPANSION] or any(installed[key] for key in shop_hiring.OPTIONS) or installed.get(rivals.KEY) or installed['classLevels'] or installed['pspSpellRuntime'] or installed[psp_action_skills.KEY] or installed[psp_resource_skills.KEY] or psp_ranked_skills.enabled(installed) or installed['specialClassChange'] or installed['dorgaluaXLFix'] or installed[psp_sprites.KEY] or weapon_mods.active(installed) or installed['enemyArcherRange'] or installed['enemyLevelScaling'] or installed['levelCap99'] or cards_active(installed) or statuses.active(installed) or any(name in runtime_files for name in (modprep_sets.FILE,modprep_equipperms.FILE)):
  raise ValueError('Open the applied project to change its runtime options')
 plan=prepare(config,value);state=config.state();receipt,changed=deploy(config,plan,atomic)
 try:
  next_state=json.loads(json.dumps(state));next_state['menuRuntime']=receipt;config.save_state(next_state)
 except Exception:
  snapshot_restore(config,plan,atomic);config.save_state(state);raise
 return {'saved':True,'project':None,'gameChanged':bool(changed),'runtimeFiles':changed}
