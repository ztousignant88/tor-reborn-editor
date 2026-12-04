"""Project-defined offers for the game's ten shop-hiring slots."""

from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd, Xlce, u16

KEY = 'customShopHiring'
ROSTER = 'shopHiringRoster'
PLAN = 'shopHiringPlan'
ROTATE = 'shopHiringRotation'
REOPEN = 'shopHiringReopen'
MONSTERS = 'shopHiringLargeMonsters'
SLOTS = 10
POOL = 4
MAX_CHOICES = 64
MAX_POOL = 164  # Match HIRE_MAX_CHOICES in loader-source/shop_hiring.h.
NAME_BYTES = 56
BATTLE = 'battle/battle_data_release.dat'
UNUSED_PUMPKINHEAD_CLASS = 26

# Stock recruitable classes and the first templates of their four-sheet families.
LARGE_FAMILIES = ((range(27, 35), 211), ((35,), 215), (range(36, 40), 235),
                  ((40,), 219), ((41,), 223), ((42,), 227), ((43,), 231))
TRANSFORMATION_CLASSES = (17, 18)

# Generic racial sheets, with their stock playable jobs from the class-group table.
# Each tuple is the first of four templates, its name bank, and its class IDs.
# Divine Knight and Lich have their own preset.
HUMAN_CLASSES = (*range(1, 12), *range(13, 17))
HUMAN_FAMILIES = ((159, 1, HUMAN_CLASSES), (163, 2, HUMAN_CLASSES))
HUMANOID_FAMILIES = (
    (167, 1, (1, 2, 3, 4, 5, 14, 58)),     # Hawkman
    (171, 1, (1, 8, 19, 20, 21)),          # Lizardman
    (175, 2, (1, 2, 3, 15, 19, 20, 21)),   # Lamia
    (179, 1, (1, 2, 3, 5, 7, 8, 19, 20, 21)),  # Orc
    (199, 2, (14, 22)),                    # Faerie
    (203, 1, (1, 22)),                     # Gremlin
    (207, 2, (8, 22, 62)),                 # Pumpkinhead
)
UNDEAD_FAMILIES = (
    (183, 1, (1, 2, 3, 6, 7)), (187, 2, (1, 2, 3, 6, 7)),  # Skeleton
    (191, 1, (3, 15)), (195, 2, (3, 15)),                    # Ghost
)

POOL_FIELDS = {
    'includeMonsters': MONSTERS,
    'includeHumans': 'shopHiringHumans',
    'includeHumanoids': 'shopHiringHumanoids',
    'includeUndead': 'shopHiringUndead',
    'includeTransformations': 'shopHiringTransformations',
}
OPTIONS = (KEY, *POOL_FIELDS.values())


def family_choices(families):
    return [{'class': klass, 'templates': list(range(first, first + POOL)), 'bank': bank}
            for first, bank, classes in families for klass in classes]


def large_monsters():
    return family_choices((first, 3, classes) for classes, first in LARGE_FAMILIES)


def presets():
    choices = (
        ('Large monsters', large_monsters()),
        ('Human classes', family_choices(HUMAN_FAMILIES)),
        ('Humanoid races', family_choices(HUMANOID_FAMILIES)),
        ('Skeletons and ghosts', family_choices(UNDEAD_FAMILIES)),
        ('Divine Knight and Lich', family_choices(
            ((159, 1, TRANSFORMATION_CLASSES), (163, 2, TRANSFORMATION_CLASSES)))),
    )
    return [
        {'key': key, 'setting': setting, 'label': label, 'choices': rows}
        for (key, setting), (label, rows) in zip(POOL_FIELDS.items(), choices, strict=True)
    ]


def random_pool(value):
    rows = [row for row in value['pool']
            if value['includeCustom'] and
            (value['includeTransformations'] or row['class'] not in TRANSFORMATION_CLASSES)]
    def choice_key(row):
        return row['class'], tuple(row['templates']), row['bank']
    seen = {choice_key(row) for row in rows if 'identity' not in row}
    for pool in presets():
        if not value[pool['key']]:
            continue
        for row in pool['choices']:
            token = choice_key(row)
            if token not in seen:
                rows.append(row)
                seen.add(token)
    return rows


def stock():
    result = []
    for index in range(SLOTS):
        first = 159 if index < 5 else 163
        result.append({'class': index % 5 + 1, 'templates': list(range(first, first + POOL))})
    return result


def stock_pool():
    return [{**row, 'bank': 1 + i // 5} for i, row in enumerate(stock())]


def settings(value, *, pool=False):
    if value is None:
        return stock_pool() if pool else stock()
    minimum = 0 if pool else SLOTS
    if not isinstance(value, list) or not minimum <= len(value) <= MAX_CHOICES:
        raise ValueError(f'Shop hiring supports up to {MAX_CHOICES} choices and needs {SLOTS} slots for a fixed roster.')
    result = []
    for i, row in enumerate(value, 1):
        needs_bank = pool or i > SLOTS
        keys = {'class', 'templates', 'bank'} if needs_bank else {'class', 'templates'}
        if not isinstance(row, dict) or row.keys() - {'identity'} != keys:
            raise ValueError(f'Invalid shop hiring choice {i}.')
        klass, templates = row['class'], row['templates']
        if type(klass) is not int or not 1 <= klass <= 255:
            raise ValueError(f'Shop hiring choice {i} needs a class between 1 and 255.')
        if (not isinstance(templates, list) or len(templates) != POOL or
                any(type(ident) is not int or not 1 <= ident <= 65535 for ident in templates)):
            raise ValueError(f'Shop hiring choice {i} needs four character template IDs.')
        choice = {'class': klass, 'templates': list(templates)}
        if needs_bank:
            if type(row['bank']) is not int or row['bank'] not in (1, 2):
                raise ValueError(f'Shop hiring choice {i} needs a male or female name bank.')
            choice['bank'] = row['bank']
        if 'identity' in row:
            identity = row['identity']
            if (len(set(templates)) != 1 or not isinstance(identity, dict) or
                    identity.keys() not in ({'name', 'clan'}, {'nameId', 'clan'})):
                raise ValueError(f'Shop hiring choice {i} needs a single sheet for a fixed name and clan.')
            clan = identity['clan']
            if type(clan) is not int or not 0 <= clan <= 7:
                raise ValueError(f'Shop hiring choice {i} has an invalid clan.')
            if 'nameId' in identity:
                name_id = identity['nameId']
                if type(name_id) is not int or not 1 <= name_id <= 65535:
                    raise ValueError(f'Shop hiring choice {i} has an invalid character name ID.')
                choice['identity'] = {'nameId': name_id, 'clan': clan}
            else:
                name = identity['name']
                if (not isinstance(name, str) or not name.strip() or not name.isprintable() or
                        len(name.encode('utf8')) > NAME_BYTES):
                    raise ValueError(f'Shop hiring choice {i} needs a printable name up to {NAME_BYTES} UTF-8 bytes.')
                choice['identity'] = {'name': name.strip(), 'clan': clan}
        result.append(choice)
    return result


def plan(value):
    keys = {'mode', 'pool', 'includeCustom', 'includeMonsters', 'afterBattle', 'onOpen'}
    if (not isinstance(value, dict) or not keys <= value.keys() <= keys | POOL_FIELDS.keys() or
            value['mode'] not in ('stock', 'fixed', 'random') or
            any(type(value[key]) is not bool for key in value.keys() - {'mode', 'pool'})):
        raise ValueError('Invalid shop hiring mode or random pool settings.')
    return {**dict.fromkeys(POOL_FIELDS, False), **value, 'pool': settings(value['pool'], pool=True)}


def configuration(editor, value):
    if PLAN in editor:
        return plan(editor[PLAN])
    custom = bool(value.get(KEY))
    pools = {option: bool(value.get(key)) for option, key in POOL_FIELDS.items()}
    after, reopen = (editor.get(key) is True for key in (ROTATE, REOPEN))
    random = any(pools.values()) or (custom and (after or reopen))
    existing = settings(editor.get(ROSTER))
    if random and custom:
        pool = [{**row, 'bank': row.get('bank', 1 if i < 5 else 2)} for i, row in enumerate(existing)]
    else:
        pool = existing[SLOTS:] or stock_pool()
    return {'mode': 'random' if random else 'fixed' if custom else 'stock',
            'pool': pool, 'includeCustom': custom or not any(pools.values()), **pools,
            'afterBattle': after, 'onOpen': reopen}


def flags(value):
    mode = value['mode']
    return {KEY: mode == 'fixed' or (mode == 'random' and value['includeCustom']),
            **{key: mode == 'random' and value[option] for option, key in POOL_FIELDS.items()}}


def validate(data, roster):
    pack = Pakd(DatArchive.read(data).pack)
    classes, templates = (Xlce(pack.entry(index)) for index in (14, 23))
    for i, row in enumerate(roster, 1):
        klass = row['class']
        if klass >= classes.count or not any(classes.row(klass)):
            raise ValueError(f'Shop hiring choice {i} references unavailable class #{klass}.')
        class_row = classes.row(klass)
        if (klass == UNUSED_PUMPKINHEAD_CLASS and not class_row[0x56]
                and u16(class_row, 0xB2) == UNUSED_PUMPKINHEAD_CLASS):
            raise ValueError(f'Shop hiring choice {i} uses the unused Pumpkinhead class #26. Choose a different class.')
        for ident in set(row['templates']):
            if ident >= templates.count or not u16(templates.row(ident), 0x18):
                raise ValueError(f'Shop hiring choice {i} references unavailable character sheet #{ident}.')
            sheet = templates.row(ident)
            # A sheet without its own sprite wears its class's (+0x90 male, +0x92
            # female). Boss classes such as Death Knight have none, and the game
            # crashes building that offer when the shop opens.
            if not u16(sheet, 0x3a) and not u16(class_row, 0x92 if sheet[3] == 1 else 0x90):
                raise ValueError(f'Shop hiring choice {i}: class #{klass} has no battle sprite for character '
                                 f'sheet #{ident}. Turn on Bug Fixes > Generic units in special-character classes, '
                                 'or use that class with a character that has its own sprite.')


def ini(roster, rotate=False, reopen=False, random=False):
    lines = ['', '[ShopHiring]', 'Enabled=1']
    if rotate:
        lines.append('RotateAfterBattle=1')
    if reopen:
        lines.append('RotateOnOpen=1')
    if random:
        lines.extend(('UsePool=1', 'WholePool=1'))
    choices = roster if random else roster[:SLOTS]
    lines.append(f'ChoiceCount={len(choices)}')
    for i, row in enumerate(choices, 1):
        lines.append(f"Class{i}={row['class']}")
        lines.extend(f'Template{i}_{j}={ident}' for j, ident in enumerate(row['templates'], 1))
        if 'bank' in row:
            lines.append(f"Bank{i}={row['bank']}")
        if identity := row.get('identity'):
            if 'nameId' in identity:
                lines.append(f"NameId{i}={identity['nameId']}")
            else:
                lines.append(f"Name{i}={identity['name'].encode('utf8').hex()}")
            lines.append(f"Clan{i}={identity['clan']}")
    return ('\r\n'.join(lines) + '\r\n').encode('ascii')
