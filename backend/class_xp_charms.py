"""Class Levels' five separate charms, inside the stock Charm menu's 604..731 scan."""
import struct
from functools import lru_cache

from . import item_text, weapon_mods
from .local_game_art import decode_texture, rebuild_texture, texture_bank
from tools.menu_mods.compiler.class_text import patch_archive, read_archive
from tools.menu_mods.compiler.spell_icons import TextureArc
from tools.menu_mods.compiler.tor_formats import Xlce

FIRST = 727
AMOUNTS = (100, 200, 400, 800, 1600)
EMPTY = bytes.fromhex("000000000000000000000000000000000001000000000000000000fa00000000000000000000000000000000000000000000000032190000")
PREFIX = 'COMMODITYTEXT_LC_COMMODITY_'
# Use the game's normal item_icon_NNNN_PP lookup. These five icons only
# ship as palette 00, so build 01 from the installed language's own 00.
PALETTE = 1
TEXT = {
    'en-us': ('Class EXP Charm', 'Grants {} EXP to the current class only. Cannot exceed the character or Union Level.'),
    'de-de': ('Klassen-EP-Talisman', 'Gewährt der aktuellen Klasse {} EP. Maximal bis zur Charakter- oder Truppenstufe.'),
    'es-es': ('Amuleto de EXP de clase', 'Otorga {} EXP solo a la clase actual, hasta el nivel del personaje o de la unión.'),
    'fr-fr': ("Charme d’EXP de classe", "Confère {} EXP à la classe actuelle, sans dépasser le niveau du personnage ni celui de l’union."),
    'ja-jp': ('クラス経験値のチャーム', '現在のクラスに経験値を{}付与する。本人のレベルとユニオンレベルを超えない。'),
    'ko-kr': ('클래스 경험치 참', '현재 클래스에만 경험치 {}을 부여한다. 캐릭터 및 유니온 레벨을 초과할 수 없다.'),
    'zh-cn': ('职业经验护符', '仅为当前职业增加{}点经验值，不能超过角色等级和军团等级。'),
    'zh-tw': ('職業經驗護符', '僅為目前職業增加{}點經驗值，不能超過角色等級與軍團等級。'),
}


# Unit Details captions point to menu_data entry 36. Static help entries
# resolve 9000 + row in entry 9 to localized SELECTHELP keys. Append two
# dedicated entries so every original help topic keeps its text and ID.
MENU = 'menu/menu_data.dat'
HELP_PREFIX = 'SELECTHELP_LC_SHTXT_'
HELP_TOPICS = ('CLASS_LEVEL', 'CLASS_EXP', 'SKILL_LEARN_LEVEL')
HELP_TEXT = {
    'en-us': (
        ('Class Level', 'Your level in the current class. Higher class levels unlock skills. Your class level cannot exceed your character level or Union Level.'),
        ('Class EXP', 'EXP earned in the current class and the amount needed for its next level. Battles and Class EXP Charms raise this gauge.'),
        ('Skill Learn Level', 'The class level at which this skill is learned. For an inherited skill, the named class is a trained class that grants it.')),
    'de-de': (
        ('Klassenstufe', 'Die Stufe der aktuellen Klasse. Sie schaltet Fertigkeiten frei und kann weder die Charakter- noch die Truppenstufe übersteigen.'),
        ('Klassen-EP', 'Bisherige EP der aktuellen Klasse und benötigte EP für die nächste Stufe. Kämpfe und Klassen-EP-Talismane füllen die Leiste.'),
        ('Lernstufe', 'Die Klassenstufe, auf der diese Fertigkeit erlernt wird. Bei übernommenen Fertigkeiten wird die ausgebildete Klasse angezeigt.')),
    'es-es': (
        ('Nivel de clase', 'El nivel de la clase actual desbloquea habilidades. No puede superar el nivel del personaje ni el de la unión.'),
        ('EXP de clase', 'EXP de la clase actual y EXP necesaria para el siguiente nivel. La barra se llena con batallas y amuletos de EXP de clase.'),
        ('Nivel de aprendizaje', 'Nivel de clase al que se aprende esta habilidad. Para una habilidad heredada se muestra la clase entrenada que la otorga.')),
    'fr-fr': (
        ('Niveau de classe', 'Le niveau de la classe actuelle débloque des compétences. Il ne peut dépasser le niveau du personnage ni celui de l’union.'),
        ('EXP de classe', 'EXP de la classe actuelle et EXP requise pour le prochain niveau. Les combats et les charmes d’EXP de classe remplissent cette jauge.'),
        ('Niveau d’apprentissage', 'Niveau de classe auquel cette compétence est apprise. Pour une compétence héritée, le nom indique la classe entraînée qui la confère.')),
    'ja-jp': (
        ('クラスレベル', '現在のクラスのレベル。上がるとスキルを習得する。本人のレベルとユニオンレベルを超えることはできない。'),
        ('クラス経験値', '現在のクラスの経験値と次のレベルに必要な経験値。戦闘やクラス経験値のチャームで増加する。'),
        ('スキル習得レベル', 'このスキルを習得するクラスレベル。他のクラスで習得した場合は、そのクラス名も表示されます。')),
    'ko-kr': (
        ('클래스 레벨', '현재 클래스의 레벨. 레벨이 오르면 스킬을 습득한다. 캐릭터 레벨과 유니온 레벨을 넘을 수 없다.'),
        ('클래스 경험치', '현재 클래스가 얻은 경험치와 다음 레벨에 필요한 경험치. 전투와 클래스 경험치 참으로 획득한다.'),
        ('스킬 습득 레벨', '이 스킬을 배우는 클래스 레벨입니다. 다른 클래스에서 배운 스킬은 해당 클래스 이름도 표시됩니다.')),
    'zh-cn': (
        ('职业等级', '当前职业的等级。提升职业等级可以学会技能。职业等级不能超过角色等级或军团等级。'),
        ('职业经验值', '当前职业的经验值与升至下一级所需的经验值。通过战斗或职业经验护符获得。'),
        ('技能习得等级', '学会此技能所需的职业等级。若技能继承自其他已训练的职业，则显示该职业的名称。')),
    'zh-tw': (
        ('職業等級', '目前職業的等級。提升職業等級可以學會技能。職業等級不能超過角色等級或軍團等級。'),
        ('職業經驗值', '目前職業的經驗值與升至下一級所需的經驗值。透過戰鬥或職業經驗護符取得。'),
        ('技能習得等級', '學會此技能所需的職業等級。若技能繼承自其他已訓練的職業，則顯示該職業的名稱。')),
}


def _help_key(topic, field):
    return HELP_PREFIX + 'TOR_' + topic + '_' + field


def _menu_help(data):
    from .ai_choices_data import append_xlce_strings, cstr, rebuild_pakd
    archive, pack = weapon_mods.unpack(data)
    keys, links = Xlce(pack.entry(9)), Xlce(pack.entry(36))
    if (keys.row_size, links.row_size) != (16, 8):
        raise ValueError('Unsupported Select Help tables')
    def topic(row, source=keys):
        return tuple(cstr(source.data, ptr) for ptr in struct.unpack('<QQ', source.row(row)))
    for node, key, suffix in ((155, 126, 'UNITSORT03'), (316, 408, 'ORG_TCS_EXP')):
        if (struct.unpack('<II', links.row(node)) != (0, 9000+key)
                or topic(key)[1] != (HELP_PREFIX + suffix + '_TEXT').encode()):
            raise ValueError('Unexpected character help mapping')
    names = [tuple(_help_key(t, f).encode() for f in ('NAME', 'TEXT')) for t in HELP_TOPICS]
    rows = [struct.pack('<II', 0, 9423+i) for i in range(len(names))]
    existing = min(len(names), keys.count-423, links.count-334)
    if existing < 0 or any(topic(423+i) != names[i] or links.row(334+i) != rows[i] for i in range(existing)):
        raise ValueError('Class Level help slots already in use')
    if existing == len(names):
        return data
    if (keys.count, links.count) != (423+existing, 334+existing):
        raise ValueError('Class Level help slots already in use')
    rows = rows[existing:]
    new_keys = append_xlce_strings(keys.data, [{0: a, 8: b} for a, b in names[existing:]], [0, 8])
    end = links.header + links.count * links.row_size
    new_links = bytearray(links.data[:end] + b''.join(rows) + links.data[end:])
    struct.pack_into('<I', new_links, 4, links.count+len(rows))
    return archive.rebuild(rebuild_pakd(pack, {9: new_keys, 36: bytes(new_links)}))


def _localize_help(data, lang):
    edits = {}
    for topic, (title, body) in zip(HELP_TOPICS, HELP_TEXT[lang]):
        edits[_help_key(topic, 'TEXT')] = title.encode() + b'\xef\xa3\xbf\x80' + body.encode()
    return patch_archive(data, edits, HELP_PREFIX)



def assets(languages):
    for path in languages:
        lang = path.rsplit('_', 1)[-1].split('.')[0]
        yield path, lang, f'menu/texture_x4/{lang}/itemicon.dat'


def files(languages):
    return [MENU, item_text.BATTLE, *(path for text, _, icons in assets(languages) for path in (text, icons))]


def battle_data(data, amounts=AMOUNTS):
    archive, pack = weapon_mods.unpack(data)
    items = Xlce(pack.entry(13))
    lookup = Xlce(pack.entry(item_text.TEXT_ENTRY))
    if items.row_size != 56 or items.count < FIRST + len(AMOUNTS):
        raise ValueError('Class EXP Charms need the standard item table')
    rows = {}
    if len(amounts) != len(AMOUNTS) or any(type(n) is not int or not 1 <= n <= 65535 for n in amounts):
        raise ValueError('Set five Class EXP Charm awards from 1 to 65535')
    for i, amount in enumerate(amounts):
        j = FIRST + i
        row = bytearray(items.row(621 + i))
        if row[2] != 38 or row[44] != 2 or struct.unpack_from('<H', row, 22)[0] != 783 + i:
            raise ValueError(f'Class EXP Charm source item {1621 + i} has been replaced')
        for offset in (10, 42, 48):
            struct.pack_into('<H', row, offset, 1000 + j)
        struct.pack_into('<H', row, 20, 1000 + j)
        row[24] = PALETTE
        struct.pack_into('<H', row, 46, amount)
        if items.row(j) not in (EMPTY, bytes(56), bytes(row)):
            raise ValueError(f'Class EXP Charm item {1000 + j} is already in use')
        if item_text._row_keys(lookup, item_text.STOCK_TEXT_START + j) != item_text._text_keys(j):
            raise ValueError(f'Class EXP Charm item {1000 + j} has a different text link')
        rows[j] = bytes(row)
    if sum(items.row(j)[2] == 38 for j in range(604, FIRST)) + len(rows) > 32:
        raise ValueError('The Charm menu has room for 32 different charms')
    if all(items.row(j) == row for j, row in rows.items()):
        return data
    return archive.rebuild(weapon_mods.rebuild_pakd(pack, {13: items.replace(rows)}))


@lru_cache(maxsize=64)
def palette_variant(original, name):
    # Map the warm shades to turquoise. Leave the numeral, neutral ink,
    # transparent edges and the source texture intact.
    image = decode_texture(original)
    variant = image.copy()
    for i, (r, g, b, a) in enumerate(image.pixels):
        warm = max(0, r - b)
        if a and warm >= 8:
            variant.pixels[i] = (max(0, b - warm // 2), min(255, r + warm // 3),
                                 min(255, g + warm // 2), a)
    return rebuild_texture(original, name, variant, original=image)


def icon_bank(data):
    bank = texture_bank(data)
    additions = {}
    for num in range(783, 788):
        key = f'item_icon_{num:04d}_'
        name = key + f'{PALETTE:02d}'
        if key + '00' not in bank:
            raise ValueError('Missing Experience Charm icon ' + key + '00')
        variant = palette_variant(bank[key + '00'], name)
        if name in bank:
            if bank[name] != variant:
                raise ValueError('Class EXP Charm palette already in use: ' + name)
        else:
            additions[name] = variant
    if not additions:
        return data
    archive, pack = weapon_mods.unpack(data)
    return archive.rebuild(weapon_mods.rebuild_pakd(pack, {0: TextureArc(pack.entry(0)).append(additions)}))


def project(read, languages, amounts=AMOUNTS):
    result = {item_text.BATTLE: battle_data(read(item_text.BATTLE), amounts), MENU: _menu_help(read(MENU))}
    for path, lang, icons in assets(languages):
        title, description = TEXT.get(lang, TEXT['en-us'])
        data = read(path)
        current = read_archive(data)
        edits = {}
        for i, number in enumerate(('I', 'II', 'III', 'IV', 'V')):
            name, help_key = (key.decode('ascii') for key in item_text._text_keys(FIRST + i))
            edits[name] = f'{title} {number}'.encode('utf8')
            edits[help_key] = description.format(amounts[i]).encode('utf8')
        for key, value in edits.items():
            if current.get(key, b'').strip() not in (b'', value):
                raise ValueError('Class EXP Charm text is already used: ' + key)
        result[path] = _localize_help(patch_archive(data, edits, PREFIX), lang)
        result[icons] = icon_bank(read(icons))
    return result


