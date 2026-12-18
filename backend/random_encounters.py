"""PSP random battles (Steam loader module modules/random_encounters.c).

Reborn kept the PSP's random-battle bank (event_data entries 10-12: 22 rules,
one per place and stage) but removed the roll that starts it. The loader
module rolls it again on world-map arrivals, restores the four PSP stages
Reborn left empty (250, 486, 488, 489), gives the enemies skills and
elements, and gives the battles a bonus objective. This file validates the project setting and
writes the [RandomEncounters] section of menu-mods.ini.
"""

KEY = 'randomEncounters'
VALUES = 'randomEncounterValues'

# Places with a random-battle rule (bank C), in rule order.
PLACES = (2, 3, 4, 8, 10, 12, 14, 16, 17, 18, 19, 22, 24, 29, 34, 40, 41, 46, 48, 49)
PLACE_SLOTS = 64

# The stock bonus objective Reborn uses for Phorampa: "Obtain a buff card."
# (condition 2) for Bronze Oberyth x30 (reward 80), always given. The
# fallback, used while buff cards are off: "Perform an attack with 100%
# accuracy." (condition 3) for the same reward.
CARD_CONDITION = 2

BOOLEANS = {
    'pspChance': True,
    'partyLevel': True,
    'retreat': True,
    'pspBattles': True,
    'enemySkills': True,
    # Reborn's random rosters give every enemy element 0 (None); the loader
    # picks one by how Reborn's own enemies of the same class are spread.
    'enemyElements': True,
    'bonusObjectives': True,
    'fromStart': False,
    'ignoreWeather': False,
    'logOnly': False,
    'crashLog': False,
    # Roll only at the place the player clicked, not at places passed on
    # the way (FFT's "Smart Encounters"). Off: every stop, as on the PSP.
    'smartEncounters': False,
}
NUMBERS = {
    # key: (default, low, high, label)
    'chance': (25, 0, 100, 'Battle chance'),
    'levelBonus': (0, -10, 10, 'Level bonus'),
    'bonusCondition': (2, 1, 255, 'Default bonus objective'),
    'bonusReward': (80, 1, 255, 'Default bonus reward'),
    'fallbackCondition': (3, 1, 255, 'Fallback bonus objective'),
    'fallbackReward': (80, 1, 255, 'Fallback bonus reward'),
    # How many of the default objectives a battle shows (stock pools show 1-3).
    'bonusShown': (1, 1, 3, 'Objectives shown'),
}
# Default objectives after the first (bonusCondition/bonusReward), as
# [condition, reward] pairs; the loader takes up to ten in all.
EXTRA = 'bonusExtra'
EXTRA_MAX = 9


def defaults():
    return {**BOOLEANS, **{key: rule[0] for key, rule in NUMBERS.items()}, 'places': list(PLACES), EXTRA: []}


def values(settings):
    incoming = settings.get(VALUES, {})
    if incoming is None:
        incoming = {}
    allowed = {*BOOLEANS, *NUMBERS, 'places', EXTRA}
    if not isinstance(incoming, dict) or incoming.keys() - allowed:
        raise ValueError('Invalid random battle settings')
    result = {}
    for key, default in BOOLEANS.items():
        value = incoming.get(key, default)
        if type(value) is not bool:
            raise ValueError('Invalid random battle switch')
        result[key] = value
    for key, (default, low, high, label) in NUMBERS.items():
        value = incoming.get(key, default)
        if type(value) is not int or not low <= value <= high:
            raise ValueError(f'{label} must be a whole number from {low} to {high}')
        result[key] = value
    places = incoming.get('places', list(PLACES))
    if (not isinstance(places, list) or any(type(place) is not int or place not in PLACES for place in places)
            or len(set(places)) != len(places)):
        raise ValueError('Random battle places must come from the PSP random-battle list')
    result['places'] = [place for place in PLACES if place in places]
    extra = incoming.get(EXTRA, [])
    if (not isinstance(extra, list) or len(extra) > EXTRA_MAX or any(
            not isinstance(entry, list) or len(entry) != 2 or
            any(type(n) is not int or not 1 <= n <= 255 for n in entry) for entry in extra)):
        raise ValueError(f'Random battle bonus objectives: up to {EXTRA_MAX + 1} objective and reward pairs')
    listed = [(result['bonusCondition'], result['bonusReward']), *(tuple(entry) for entry in extra)]
    if len(set(listed)) != len(listed):
        raise ValueError('Random battle bonus objectives: the same objective and reward is listed twice')
    if result['bonusShown'] > len(listed):
        raise ValueError('Random battle bonus objectives: more objectives shown than listed')
    result[EXTRA] = [list(entry) for entry in extra]
    return result


def bonus_list(value):
    pairs = [(value['bonusCondition'], value['bonusReward']), *(tuple(entry) for entry in value[EXTRA])]
    return ','.join(f'{condition}:{reward}' for condition, reward in pairs)


def places_text(places):
    chosen = set(places)
    return ''.join('1' if place in chosen else '0' for place in range(PLACE_SLOTS))


def ini(value):
    flag = lambda key: str(int(value[key]))
    return ('\r\n[RandomEncounters]\r\n'
            'Enabled=1\r\n'
            f"PspChance={flag('pspChance')}\r\n"
            f"Chance={value['chance']}\r\n"
            f"Places={places_text(value['places'])}\r\n"
            f"PartyLevel={flag('partyLevel')}\r\n"
            f"LevelBonus={value['levelBonus']}\r\n"
            'ApproachSide=0\r\n'
            'SideOrder=0123\r\n'
            f"LogOnly={flag('logOnly')}\r\n"
            f"FromStart={flag('fromStart')}\r\n"
            'RepairFlags=1\r\n'
            f"Retreat={flag('retreat')}\r\n"
            f"PspBattles={flag('pspBattles')}\r\n"
            f"EnemySkills={flag('enemySkills')}\r\n"
            f"EnemyElements={flag('enemyElements')}\r\n"
            f"BonusObjectives={flag('bonusObjectives')}\r\n"
            f"BonusCondition={value['bonusCondition']}\r\n"
            f"BonusReward={value['bonusReward']}\r\n"
            f"FallbackCondition={value['fallbackCondition']}\r\n"
            f"FallbackReward={value['fallbackReward']}\r\n"
            f"BonusList={bonus_list(value)}\r\n"
            f"BonusShown={value['bonusShown']}\r\n"
            f"SmartEncounters={flag('smartEncounters')}\r\n"
            f"IgnoreWeather={flag('ignoreWeather')}\r\n"
            f"CrashLog={flag('crashLog')}\r\n")
