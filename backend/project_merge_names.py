"""What the records of the game are called, for the questions of a merge: "Iron Sword, Attack: 40 or 45"."""
from functools import lru_cache
import json
from pathlib import Path
import re

from . import art_registry, battle_encounters, icon_import, world_map
from .project_merge_files import BATTLE, Pakd, Xlce, u16
from .project_merge_numbers import ENGLISH, KINDS, REFERENCES, UNIT, texts, words

DATA = Path(__file__).resolve().parents[1] / 'web/data'
CHAPTERS = {'C1': 'Chapter 1', 'C2A': 'Chapter 2 (Law)', 'C2B': 'Chapter 2 (Chaos)', 'C3A': 'Chapter 3 (Law)', 'C3B': 'Chapter 3 (Neutral)',
            'C3C': 'Chapter 3 (Chaos)', 'C4': 'Chapter 4', 'EP': 'Epilogue', 'DLC': 'Bonus chapter'}
NO_YES = ((0, 'No'), (1, 'Yes'))
FACING = ((0, 'East'), (1, 'South'), (2, 'West'), (3, 'North'))
ELEMENTS = tuple(enumerate(('None', 'Air', 'Earth', 'Lightning', 'Water', 'Fire', 'Ice', 'Light', 'Dark', 'From template')))


def field(at, label, size=1, options=(), signed=False):
    """The same form as a field in web/data/schemas."""
    return {'offset': at, 'size': size, 'label': label, 'type': 'int' if signed else 'uint', 'options': options}


# The fields of a unit in a battle (web/js/game/entryunit.js) and of a battle (stagefields.js, battleconditions.js).
UNIT_FIELDS = [
    field(0x00, 'Name', 2), field(0x02, 'Character sheet', 2), field(0x04, 'Script ID'), field(0x05, 'Random name set'), field(0x06, 'Class'),
    field(0x08, 'Level'), field(0x09, 'Level bonus', signed=True), field(0x0A, 'X', signed=True), field(0x0B, 'Y', signed=True),
    field(0x0C, 'Facing', options=FACING), field(0x0D, 'On the field', options=((0, 'No (story adds it)'), (1, 'At battle start'), (2, 'Random pool'))),
    field(0x0E, 'Random pool weight'), field(0x0F, 'Missing HP %'),
    field(0x10, 'Team', options=((1, 'Guest / friendly'), (2, 'Enemy'), (3, 'Neutral / ally'))), field(0x11, 'Guest', options=NO_YES),
    field(0x12, 'Leader', options=NO_YES), field(0x13, 'Defeat target', options=NO_YES),
    field(0x14, 'Alignment', options=((0, 'None'), (1, 'Lawful'), (2, 'Neutral'), (3, 'Chaotic'))), field(0x15, 'Loyalty'), field(0x16, 'Clan'),
    field(0x17, 'Faction'), field(0x19, 'Use unit from your army', options=NO_YES), field(0x1A, 'Summoned unit', options=NO_YES),
    field(0x1B, 'Auto spell profile'), field(0x1C, 'Auto equipment'), field(0x1E, 'Undead', options=NO_YES),
    field(0x1F, 'Shows tile marker', options=NO_YES), field(0x20, 'Starts without ready stance', options=NO_YES),
    *(part for i in range(8) for part in (field(0x22 + 4 * i, f'Skill {i + 1}', 2), field(0x24 + 4 * i, f'Skill {i + 1} rank', 2))),
    *(part for i in range(7) for part in (field(0x4A + 4 * i, f'Equipment {i + 1}', 2), field(0x4C + 4 * i, f'Equipment {i + 1} drop chance'))),
    *(part for i in range(4) for part in (field(0x66 + 4 * i, f'Item {i + 1}', 2), field(0x68 + 4 * i, f'Item {i + 1} setting'))),
    *(part for i in range(4) for part in (field(0x76 + 4 * i, f'Drop {i + 1}', 2), field(0x78 + 4 * i, f'Drop {i + 1} quantity'),
                                          field(0x79 + 4 * i, f'Drop {i + 1} chance'))),
    *(field(0x86 + 2 * i, f'Spell {i + 1}', 2) for i in range(4)), field(0x94, 'AI behaviour'), field(0x96, 'AI script', 2),
    field(0x98, 'Element', options=ELEMENTS), field(0x99, 'Scream voice'), field(0x9A, 'Cannot be persuaded', options=NO_YES),
    field(0x9B, 'Hidden until the story shows it', options=NO_YES), *(field(0x9C + 2 * i, f'Finisher {i + 1}', 2) for i in range(8)),
    field(0xAC, 'Auto finishers'), *(field(0xAD + i, f'Buff card {i + 1}') for i in range(4)),
    *(part for i in range(4) for part in (field(0xB2 + 4 * i, f'Story drop {i + 1}', 2), field(0xB4 + 4 * i, f'Story drop {i + 1} quantity'),
                                          field(0xB5 + 4 * i, f'Story drop {i + 1} chance'))),
    field(0xC2, 'Ignored when AI picks where to move', options=NO_YES), field(0xC3, 'Drops loot if down when battle ends', options=NO_YES)]
STAGE_FIELDS = [
    field(0x04, 'Objective'), field(0x05, 'Objective target'), field(0x10, 'Your units'), field(0x11, 'Allied units'), field(0x12, 'Enemies'),
    field(0x13, 'Team 3 units'), field(0x14, 'Enemy reinforcements and summons'), field(0x15, 'Team 3 reinforcements'),
    field(0x1B, 'Third army allegiance'), field(0x23, 'Fixed weather', options=NO_YES), field(0x24, 'Require Denam', options=NO_YES),
    field(0x28, 'Battle file number', 2), field(0x2A, 'Victory experience (hundreds)', 2), field(0x2D, 'Enemy level'),
    *(field(0x30 + 2 * i, f'Bonus objectives {i + 1}', 2) for i in range(5)),
    *(field(0x3C + 3 * i, f'Reinforcement point {i + 1}', 3) | {'type': 'bytes'} for i in range(6)),
    *(field(0x4E + 2 * i, f'Defeat message {i + 1}') for i in range(3)),
    *(field(0x54 + 6 * i, f'Buried treasure {i + 1}', 6) | {'type': 'bytes'} for i in range(6)),
    field(0xC8, 'Turns the enemy boss holds position'), *(field(0xCA + i, f'Enemy count by story progress {i + 1}') for i in range(5)),
    field(0xD4, 'Minimum reinforcement wait'), field(0xD5, 'Maximum reinforcement wait'), field(0xD6, 'AI may enter poison or lava', options=NO_YES),
    field(0xD7, 'Scaling level bonus', signed=True), field(0xD9, 'Alternate roster chance (%)'), field(0xDA, 'Alternate roster file number', 2)]


def set_fields(count):
    """Which classes learn a spell, and when: one byte for each spell set."""
    names = data('schemas/sets.json')['effect']
    return [field(at, f'{names[at] if at < len(names) else "Set"} (set {at})', options=((255, 'Not learned'),)) for at in range(count)]


@lru_cache(maxsize=None)
def data(name):
    return json.loads((DATA / name).read_bytes())


class Names:
    """english: contents of the English texts, tables: contents of the battle data; the open project's come first."""

    def __init__(self, english, tables, characters=(), events=()):
        self.texts = {}
        for content in reversed([content for content in english if content is not None]):
            self.texts.update(texts(content))
        self.packs = [Pakd(content) for content in tables if content is not None and content[:4] == b'pakd']
        self.characters = {row['template']: row['name'] for row in reversed(list(characters))}
        self.events = {world_map.slot_recipe(slot, events)['path'].casefold(): event['title'] for slot, event in dict(events).items()}

    def text(self, key):
        return words(self.texts.get(key))

    def row(self, index, number):
        for pack in self.packs:
            table = Xlce(pack.entry(index))
            if number < table.count and any(table.row(number)):
                return table.row(number)
        return None

    def plain(self, kind, number):
        """The name alone, '' if it has none."""
        if kind == 'thing':
            return self.plain('item', number - 1000) if number >= 1000 else self.plain('equipment', number)
        if kind == 'name':
            return self.text(f'UNITNAME{number >> 8}_LC_UNITNAME_{number:04d}_TEXT')
        if kind == 'sheet':
            return self.characters.get(number) or re.sub(r'^<not used>\s*', '', data('schemas/template.json')['labels'].get(str(number), ''), flags=re.I)
        record = KINDS.get(kind)
        if record is None or not record.text:
            return ''
        if record.names:
            row = self.row(record.table, number)
            if row is None:
                return ''
            number = u16(row, record.names[0])
        return self.text(record.keys(number)[0])

    def of(self, kind, number):
        if not number:
            return 'None'
        called = self.plain(kind, number)
        return f'{called} (#{number})' if called else f'#{number}'

    def record(self, index, number):
        """What a row of a battle table is about."""
        kind = next((name for name, record in KINDS.items() if record.table == index), None)
        if index == 17:
            return self.stage(number)
        if kind == 'item':
            return f'{self.plain("item", number) or "Item"} (#{number + 1000})'
        if kind:
            return f'{self.plain(kind, number) or KINDS[kind].title} (#{number})'
        if index == 51:
            return self.of('effect', number)
        return {49: f'Level {number + 2}', 79: f'Level {number}', 54: f'Season {number + 1}'}.get(index, f'Entry {number}')

    def place(self, number):
        return self.text(f'{battle_encounters.STRONGHOLD}{number:03d}_NAME')

    def battle(self, path):
        """entry_unit_003.dat -> Almorica Castle"""
        name = path.rsplit('/', 1)[-1].rsplit('.', 1)[0]
        event = self.events.get(path.casefold())
        link = data('battle_links.json')['battles'].get(name.casefold())
        place = event or link and self.place(link['place'])
        return f'{place} ({name})' if place else name

    def stage(self, number):
        for name, rows in data('battle_links.json')['stages'].items():
            if any(row['stage'] == number for row in rows):
                return self.battle(name).replace(f'({name})', f'(battle {number})')
        return f'Battle {number}'

    def scene(self, prefix, number):
        chapter = CHAPTERS.get(prefix.upper(), prefix)
        file = f'{prefix}_ST_{number:03d}'.casefold()
        for link in data('battle_links.json')['battles'].values():
            if any(scene.casefold() == file for scene in link['scenes']):
                place = self.place(link['place'])
                return f'{chapter}, {place} (scene {number})' if place else f'{chapter}, scene {number}'
        return f'{chapter}, scene {number}'

    def icons(self, path):
        """{picture: "Aeroguard icon"} for one archive: what the picture is first used for."""
        bank, out = path.rsplit('/', 1)[-1][:-4], {}
        for index, kind, at, types in ((11, 'equipment', 0x70, None), (13, 'item', 0x16, None), (16, 'effect', 0xAA, {1: 'spell_icon', 2: 'skill_icon', 3: 'finishblow_icon'})):
            if bank not in icon_import.BANKS or types is None and bank != 'itemicon':
                continue
            for pack in self.packs:
                table = Xlce(pack.entry(index))
                for number in range(1, table.count):
                    row = table.row(number)
                    called = self.plain(kind, number) if types is None or types.get(row[0xAC]) == bank else ''
                    if called:
                        out.setdefault(icon_import.BANKS[bank].format(u16(row, at)), f'Icon of {called}')
        return out

    @staticmethod
    def fights(prefix):
        """[(scene number, battle file)] of a chapter's battles."""
        out = []
        for name, link in data('battle_links.json')['battles'].items():
            for scene in link['scenes']:
                match = re.fullmatch(rf'{prefix}_ST_(\d+)', scene, re.I)
                if match:
                    out.append((int(match[1]), f'battle/entry/{name}.dat'))
        return out

    def reference(self, index, at, size):
        """What the number in this field stands for: the kind of thing it names."""
        rows = UNIT if index == 'unit' else REFERENCES.get(index, ())
        found = next((kind for start, length, kind in rows if (start, length) == (at, size)), None)
        return found if found in ('thing', 'name', *KINDS) else None

    def key(self, key):
        """What a text is for: SKILLTEXT_LC_SKILL_300_HELP -> (name of the skill, Description)"""
        for record in KINDS.values():
            if not record.text:
                continue
            prefix, width, endings = record.text
            match = re.fullmatch(re.escape(prefix) + rf'(\d{{{width},}})({"|".join(endings)})', key)
            if match:
                called = self.text(prefix + match[1] + endings[0]) or record.title
                return called, 'Description' if match[2] == '_HELP' else 'Name'
        match = re.fullmatch(r'UNITNAME\d+_LC_UNITNAME_(\d+)_TEXT', key)
        if match:
            return f'Unit name #{int(match[1])}', ''
        match = re.fullmatch(r'SCENARIO_([^_]+)_(\d+)_.*', key)
        if match:
            return self.scene(match[1], int(match[2])), 'Dialogue ' + key[len('SCENARIO_'):].removesuffix('_TEXT')
        match = re.fullmatch(re.escape(battle_encounters.STRONGHOLD) + r'(\d+)_(\w+)', key)
        if match:
            return self.place(int(match[1])) or 'Place', match[2].replace('_', ' ').capitalize()
        return key, ''


def of_projects(sides, common):
    """Names for two projects that are being merged. sides: first the open one."""
    events = {}
    for side in reversed(sides):
        events.update(world_map.edits(side.editor.get(world_map.KEY))['events'])
    return Names([*(side.files.content(ENGLISH) for side in sides), common(ENGLISH)],
                 [*(side.files.content(BATTLE) for side in sides), common(BATTLE)],
                 [row for side in sides for row in art_registry.characters(side.editor.get('customCharacters'))], events)
