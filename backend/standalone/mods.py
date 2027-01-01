"""The integrated mods a project uses, for its read me and its mod page.

Names are those of the Integrated Mods page. A mod that is one thing is only named, a collection also says what
is on in it. Every switch of the editor belongs to a row here (tests/test_mods.py checks that).
"""
from backend import menu_runtime as menu
from backend import (psp_action_skills, psp_equipment_ranks, psp_ranked_skills, psp_resource_skills, shop_hiring,
                     starting_status_settings as statuses)

# name -> switches; the name alone goes into the list
MODS = {
    'Rivals of Valeria': ('rivals',),
    'AI Plus': ('aiStatus', 'aiStatusAll', 'aiChoices', 'aiEnemyMpRecovery', 'aiDefaultBuffWeight', 'aiDefaultHealingWeights'),
    'Tactics Ogre Class Experience Mod': ('classLevels', 'classLevelsActiveAtCharLevel', 'enemyClassLevels'),
    'Expand Skill & Spell Slots': ('expandedLoadout',),
    'Mod Preparation': ('modPreparation',),
    'Special Characters Can Change Class': ('specialClassChange', 'advancedBeastFamilies', 'genericSpecialRecruitment'),
    'Proficiency II': ('proficiencyII',),
    'Throw Reborn': ('throwReborn',),
    'Rouges Reborn': ('rougesReborn',),
    'Multiplayer': ('multiplayer',),
    'PSP Random Battles': ('randomEncounters',),
    'Shop hiring': (shop_hiring.KEY, *(pool['setting'] for pool in shop_hiring.presets())),
    'Retro Sprite Mod': ('pspSpriteFilter',),
    'World Map Event Expansion': ('worldEventExpansion',),
}
# name -> switches; what is on is listed behind the name
COLLECTIONS = {
    'Menu controls': ('fastForward', 'chariot', 'autoBattle', 'unionLevel', 'skipChapterVideos', 'battleLevelSync',
                      'disableBuffCardSpawns', 'cardObjectiveReplace', 'guestPlayerControl', 'expandedBattleLimit',
                      'finalShowdown', 'walkingDead', 'finalShowdownOneTime', 'walkingDeadOneTime'),
    'PSP Restoration': ('pspSpellRuntime', psp_action_skills.KEY, psp_resource_skills.KEY, 'pspSupportSkills', 'pspResistSkills',
                        *psp_ranked_skills.KEYS, *psp_equipment_ranks.PARENTS),
    'Equipment Mods': ('equipmentSetBonuses', 'equipmentSetFreeSkills', *menu.EQUIPMENT_SECTIONS),
    'Hard Mode': ('enemyArcherRange', 'enemyLevelScaling', 'enemyStartingCards', 'enemyStartingStatus',
                  *(key for key in menu.ENEMY_LOADOUT_FIELDS if key != 'enemyClassLevels')),
    'Miscellaneous': (*menu.MISC_SECTIONS, 'openingPortrait', 'liftThrow'),
    'Bug Fixes': (*menu.BUG_FIX_SECTIONS, 'genericClassBodies'),
    'Cheats': ('guaranteedRecruit', 'levelCap99', 'formationLimit', 'playerStartingCards', 'playerStartingStatus'),
}
NEVER = ('rushMode', 'versusEnabled')           # cannot be part of a standalone project (apply_result.EXCLUDED)
NAMES = {
    'enemyStartingCards': 'Enemy starting cards', 'playerStartingCards': 'Player starting cards',
    'openingPortrait': 'Name-entry portrait', 'formationLimit': 'Larger formation',
    'battleLevelSync': 'No battle level sync', 'disableBuffCardSpawns': 'No battlefield card spawns',
    psp_action_skills.KEY: 'PSP action skills', psp_resource_skills.KEY: 'PSP resource skills',
    **{key: label for key, (_section, label) in statuses.LOADOUTS.items()},
}


def _on(value):
    if isinstance(value, dict):
        return bool(value.get('conditions', value))
    return any(value) if isinstance(value, list) else bool(value)


def listed(settings):
    """[(name of the mod, [what is on in it])]"""
    rows = [(name, []) for name, keys in MODS.items() if any(_on(settings.get(key)) for key in keys)]
    for name, keys in COLLECTIONS.items():
        on = [NAMES.get(key) or menu.LABELS[key] for key in keys if _on(settings.get(key))]
        if on:
            rows.append((name, on))
    return rows


def lines(rows):
    return [name + (': ' + ', '.join(on) if on else '') for name, on in rows]
