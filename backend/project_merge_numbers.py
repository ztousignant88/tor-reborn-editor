"""Give what the added project brings along numbers of its own, before two projects are merged.

Every project hands out the game's free numbers from the same starting point, so two mods often
use one number for different things: a new sword and a new helmet can both be equipment 686. This
moves the added project's clashing things to numbers neither project uses and follows every place
that refers to them:

  records     equipment, items, spells and abilities, skills, classes, character sheets, AI profiles
  names       their texts, and the names given to units
  pictures    custom icons and weapon sprites
  characters  sprite number, portrait number and file names, everywhere they are drawn
  battles     new battle files, and World Map Events on the same spot

Something both projects have in common (an earlier version, a mod added to both) stays one thing.
Bytes that are not understood but hold a moved number raise Unsafe: the merge then asks which
project's version to keep instead of guessing.
"""
from collections import defaultdict
import re
import struct

from . import art_registry, battle_encounters, icon_import, integrated_content, world_map
from .project_merge_integrated import Integrated
from .project_merge_files import (BATTLE, Pakd, Pictures, Xlce, build_pack, pack_ids, put16, renamed_object, rows_of, table_with,
                                  u16, visuals_of)
from tools.menu_mods.compiler.class_text import Txte
from tools.menu_mods.compiler.loadout_controls import ENTRY_SPELL_ID_MASK, ENTRY_SPELL_TAGS

MENU = 'menu/menu_data.dat'
SYSTEM, WORLD = battle_encounters.SYSTEM, battle_encounters.WORLD
ENGLISH = 'localize/LocalizeText_en-us.dat'
FACES, UNIT_FACES = 'menu/menu_classface.dat', 'menu/texture_x4/com_unit.dat'
LOCALIZE = re.compile(r'localize/LocalizeText_[\w-]+\.dat')
ENTRY = re.compile(r'battle/entry/entry_unit_\w+\.dat', re.I)
SCENE = re.compile(r'event/scene/\w+_ST_\d+\.dat', re.I)
SHOPS, AUCTIONS = 26, 29
UNIT_ROW, ACTORS, PICTURES, RELICS, ACCESS = 196, 74, 1, 64, 51
SKILLS_NOT_FREE = {230, 263, 283, 288, 289, 293, 321, 322, 327, 346}
FREE_NAMES = range(155, 223)     # unit names the game leaves empty
PORTRAIT, SPRITE, UNIT_COPY = 0x11000, 0x50000, 0xD000
STAGES, POOLS, PAIRS, REWARDS = 17, 67, 68, 70           # bonus objectives: battle -> list -> pair -> reward
COMMON_VISUALS, INDICES, MAGIC = 'effect/global/common/c_all.efz', 'effect/global/common/indices.bin', 609


class Unsafe(ValueError):
    pass


class Kind:
    def __init__(self, table, title, own=(), names=(), text=None, limit=None):
        self.table, self.title, self.own, self.names, self.text, self.limit = table, title, own, names, text, limit

    def keys(self, number):
        prefix, width, endings = self.text
        return [f'{prefix}{number:0{width}d}{ending}' for ending in endings]


NAME_HELP = ('_NAME', '_HELP')
FIRST_EQUIPMENT, FIRST_ITEM = 686, 825            # like the editor's New window; items 732 to 824 belong to Special Class Change
# own: fields with the record's own number (plus a fixed amount); names: fields with its text numbers
KINDS = {
    'equipment': Kind(11, 'Equipment', ((0x90, 0),), (0x86, 0x62), ('ARMSTEXT_LC_ARMS_', 3, NAME_HELP)),
    'item': Kind(13, 'Item', ((0x0A, 1000), (0x2A, 1000), (0x30, 1000)), (), ('COMMODITYTEXT_LC_COMMODITY_', 3, NAME_HELP), 1000),
    'class': Kind(14, 'Class', (), (0xB2, 0xB4), ('CLASS_TEXT_DATA_CLASS', 4, ('_MALE', '_FEMALE', '_HELP'))),
    'effect': Kind(16, 'Spell or ability', ((0x90, 0),), (0x94, 0x16), ('EFFECTTEXT_LC_EFFECT_', 3, NAME_HELP), 1000),
    'sheet': Kind(23, 'Character sheet', limit=65534),
    'skill': Kind(25, 'Skill', ((0x52, 0),), (0x5A, 0x5C), ('SKILLTEXT_LC_SKILL_', 3, NAME_HELP)),
    'ai': Kind(27, 'AI profile', limit=256),
}
OF_TABLE = {kind.table: name for name, kind in KINDS.items()}


def every(start, step, count, size, kind):
    return [(start + step * i, size, kind) for i in range(count)]


# Which bytes of a record name another record: (offset, size, kind). 'thing' is equipment below 1000, an item above.
REFERENCES = {
    11: [(0x44, 2, 'effect'), (0x47, 2, 'skill'), (0x4C, 2, 'skill'), (0x88, 2, 'skill'), (0x6C, 2, 'picture'), (0x6E, 2, 'picture')],
    13: [(0x04, 2, 'effect')],
    14: [(0x4A, 2, 'equipment'), (0x4C, 2, 'equipment'), (0x90, 2, 'actor'), (0x92, 2, 'actor'), *every(0x68, 2, 14, 2, 'face')],
    16: [(0x7C, 1, 'class')],
    17: [(0x28, 2, 'roster'), (0xDA, 2, 'roster')],
    23: [(0x32, 2, 'equipment'), (0x34, 2, 'equipment'), (0x3A, 2, 'actor'), *every(0x40, 2, 7, 2, 'face')],
    25: [(0x04, 2, 'effect'), (0x0A, 2, 'skill')],
    44: every(0, 2, 12, 2, 'thing'),
    RELICS: [(0, 2, 'equipment')],
    72: [(0, 1, 'class'), *every(2, 2, 7, 2, 'effect')],
    73: every(2, 2, 9, 2, 'effect'),
}
UNIT = [(0x00, 2, 'name'), (0x02, 2, 'sheet'), (0x06, 1, 'class'), (0x94, 1, 'ai'), *every(0x22, 4, 8, 2, 'skill'),
        *every(0x4A, 4, 7, 2, 'equipment'), *every(0x66, 4, 4, 2, 'thing'), *every(0x76, 4, 4, 2, 'thing'),
        *every(0x86, 2, 4, 2, 'effect'), *every(0x9C, 2, 8, 2, 'effect'), *every(0xB2, 4, 4, 2, 'thing')]
SHOP = [(0, 2, 'thing')]
# Tables whose fields are all known and that name none of the moved things.
PLAIN = {18, 19, 20, 21, 26, 27, 49, 51, 54, 67, 68, 69, 79, 45}


def blank(row):
    return not any(row) or all(value == 255 for value in row)


def unused(name, row, class_names):
    """Is this one of the free slots the game's own table has?"""
    if name == 'equipment':
        return not u16(row, 0x86)
    if name in ('item', 'effect'):
        return not row[2]
    if name == 'skill':
        return not any(row[:102])
    if name == 'class':
        return u16(row, 0xB2) not in class_names
    return False


def texts(content):
    out = {}
    if content is not None:
        pack = Pakd(content)
        for index in range(len(pack)):
            if pack.entry(index)[:4] == b'txte':
                out.update(Txte(pack.entry(index)).mapping())
    return out


def words(value):
    """A name to compare and show: the game's control codes left out."""
    text = re.sub(b'\xef\xa3\xbf(?:\x81..|\x9a.|.)', b'', value or b'', flags=re.S).decode('utf-8', 'replace')
    return ' '.join(text.split())


class Numbers:
    """Works on the added project (`side`); `other` is the project it is added to."""

    def __init__(self, side, other, common, stock_files, class_names=frozenset(), integrated=None):
        self.side, self.other, self.common = side, other, common
        self.files, self.theirs = side.files, other.files     # Files of each project
        self.stock_files, self.class_names = stock_files, class_names
        self.integrated = integrated                          # what the integrated mods of both projects add
        self.leaves = isinstance(other, Integrated)           # only moves out of their way, takes nothing over
        self.moves = defaultdict(dict)                        # kind -> {old number: new number}
        self.notes = []
        self.same_things = set()                              # (table, number) both projects have
        self.text_moves = {}                                  # old key -> new key, None if the text goes
        self.placed = set()                                   # (table, number) of rows taken over from the other project
        self.rewards = {}                                     # bonus rewards, old number -> new one
        self.stems = {}                                       # old file name of a character -> new one
        self._texts = {}

    # ---- what each project holds ----------------------------------------------------------
    def get(self, side, path):
        content = side.files.content(path)
        return self.common(path) if content is None else content

    def table(self, side, index, path=BATTLE):
        if isinstance(side, Integrated):
            table = self.table(None, index, path)
            return table and side.table(OF_TABLE.get(index), table)
        content = self.common(path) if side is None else self.get(side, path)
        if content is None or content[:4] != b'pakd':
            return None
        pack = Pakd(content)
        if index >= len(pack) or pack.entry(index)[:4] != b'xlce':
            return None
        return Xlce(pack.entry(index))

    def texts(self, side, path=ENGLISH):
        key = (id(side), path)
        if key not in self._texts:
            self._texts[key] = (side.texts(self.texts(None, path)) if isinstance(side, Integrated)
                                else texts(self.common(path) if side is None else self.get(side, path)))
        return self._texts[key]

    def registered(self, side, directory):
        rows = art_registry.registrations(side.editor.get('artEntries'))
        return {row['id']: row['path'] for row in rows if row['directory'] == directory}

    def move(self, kind, old, new):
        self.moves[kind][old] = new

    # ---- the whole job -----------------------------------------------------------------------
    def run(self):
        for path in {BATTLE, *(path for path in (MENU, FACES) if path in self.files)}:
            if (path in self.files or path in self.theirs) and self.common(path) is None:
                raise Unsafe(f'The game’s own {path} is not on this computer any more. Verify the game files in Steam first.')
        self.events()
        self.characters()
        self.records()
        self.visuals()
        self.unit_names()
        self.icons()
        self.pictures()
        self.rosters()
        self.record_names()
        self.shops()
        self.references()
        self.bonuses()
        self.story()
        self.settings()
        self.move_texts()
        return self

    def make_room(self):
        """Battles the other project gets from an integrated mod have fixed numbers: this project's own go elsewhere."""
        self.events(fixed=True)
        self.rosters(fixed=True)
        if self.moves['roster']:
            self.references()
            self.story()
        return self

    def leave(self):
        """Things of this project where an integrated mod of the other one has its own."""
        self.records()
        self.record_names()
        self.shops()
        self.references()
        self.settings()
        self.move_texts()
        return self

    # ---- records ------------------------------------------------------------------------------
    def label(self, side, name, number, row):
        kind = KINDS[name]
        if name == 'sheet':
            for record in art_registry.characters(side.editor.get('customCharacters')):
                if record['template'] == number:
                    return record['name']
            return ''
        if not kind.text:
            return ''
        key = kind.keys(u16(row, kind.names[0]) if kind.names else number)[0]
        return words(self.texts(side).get(key))

    def shape(self, name, row):
        """The record without its own numbers and without the numbers of other things."""
        row = bytearray(row)
        for at, _ in KINDS[name].own:
            row[at:at + 2] = b'\0\0'
        for at in KINDS[name].names:
            row[at:at + 2] = b'\0\0'
        for at, size, _ in REFERENCES.get(KINDS[name].table, ()):
            row[at:at + size] = bytes(size)
        if name in ('equipment', 'item', 'effect'):
            at = {'equipment': 0x70, 'item': 0x16, 'effect': 0xAA}[name]
            row[at:at + 2] = b'\0\0'
        return bytes(row)

    def records(self):
        for name, kind in KINDS.items():
            old, mine, new = (self.table(side, kind.table) for side in (None, self.other, self.side))
            if None in (old, mine, new) or new.data == old.data:
                continue
            if len({(t.header, t.row_size) for t in (old, mine, new)}) != 1 or min(mine.count, new.count) < old.count:
                continue
            known = self.moves[name]          # characters added before already have their sheet here
            clash, given = [], []
            for number in range(1, new.count):
                row = new.row(number)
                if number in known:
                    clash.append(number)
                    continue
                if number < old.count:
                    first = old.row(number)
                    if row == first or mine.row(number) == first or not self.leaves and not unused(name, first, self.class_names):
                        continue
                elif blank(row) or number >= mine.count or blank(mine.row(number)):
                    continue
                if self.same(name, number, mine.row(number), row):
                    self.same_things.add((kind.table, number))
                    if self.leaves and number < old.count:
                        given.append(number)
                    continue
                clash.append(number)
            if not clash and not given:
                continue
            rows = rows_of(new)
            for number in given:
                row = new.row(number)
                rows[number] = old.row(number)
                self.text_moves.update((key, None) for text in ([u16(row, at) for at in kind.names] or [number]) if text
                                       for key in kind.keys(text) if key in self.integrated.numbers.get('texts', ()))
                self.notes.append(f'{kind.title} “{self.label(self.side, name, number, row)}” (#{number + (1000 if name == "item" else 0)}) now comes from the integrated mod.')
            rows += [mine.row(number) for number in range(new.count, mine.count)]
            self.placed.update((kind.table, number) for number in range(new.count, mine.count))
            taken = set()
            for number in clash:
                row = new.row(number)
                target = known.get(number) or (None if self.leaves else self.twin(name, row, number, old, mine))
                if target is None:
                    target = self.free(name, number, rows, taken, old, mine, new)
                    if target >= len(rows):
                        rows += [bytes(old.row_size)] * (target + 1 - len(rows))
                    taken.add(target)
                    self.placed.discard((kind.table, target))
                    moved = bytearray(row)
                    for at, plus in kind.own:
                        if u16(moved, at) == number + plus:
                            put16(moved, at, target + plus)
                    rows[target] = bytes(moved)
                    if name == 'item':
                        self.text_moves.update(zip(kind.keys(number), kind.keys(target)))
                    called = self.label(self.side, name, number, row)
                    shown = 1000 if name == 'item' else 0
                    self.notes.append(f"{kind.title} #{number + shown}{f' ({called})' if called else ''} is now #{target + shown}.")
                rows[number] = old.row(number) if number < old.count else mine.row(number)
                self.placed.add((kind.table, number))
                if number >= old.count:
                    self.same_things.add((kind.table, number))
                known[number] = target
            self.put_table(kind.table, new, rows)
            if name == 'effect':
                self.follow_effects(known, rows)

    def same(self, name, number, mine, row):
        added = self.label(self.side, name, number, row)
        if self.leaves and KINDS[name].text:
            # Something left over in the game, like a skill of the PSP version, that both bring back where it has always been.
            kind = KINDS[name]
            key = kind.keys(u16(row, kind.names[0]) if kind.names else number)[0]
            return bool(added) and added != 'nothing' and self.texts(None).get(key) == self.texts(self.side).get(key)
        ours = self.label(self.other, name, number, mine)
        if ours or added:
            return ours.casefold() == added.casefold()
        return mine == row

    def twin(self, name, row, number, old, mine):
        """The same thing under another number: a mod that is already part of this project."""
        called = self.label(self.side, name, number, row)
        if not called or name == 'sheet':
            return None
        shape = self.shape(name, row)
        for other in range(1, mine.count):
            found = mine.row(other)
            if (other >= old.count or found != old.row(other)) and self.shape(name, found) == shape \
                    and self.label(self.other, name, other, found).casefold() == called.casefold():
                self.notes.append(f'{KINDS[name].title} “{called}” is already in this project (#{other}).')
                return other
        return None

    def free(self, name, number, rows, taken, old, mine, new):
        kind = KINDS[name]
        fixed = self.table(self.integrated, kind.table) if self.integrated else None
        if kind.limit:
            target = max(len(rows), FIRST_ITEM) if name == 'item' else len(rows)
            if target >= kind.limit:
                raise Unsafe(f'All {kind.title.lower()} numbers are in use.')
            return target
        names = set()
        if name in ('skill', 'equipment'):
            names = {u16(row, at) for row in (*rows_of(mine), *rows) for at in kind.names}
        goods = self.goods() if name in ('equipment', 'item') else {}       # shops sell some free numbers already
        # The places where the editor puts new things come first.
        order = range(300, min(347, old.count)) if name == 'skill' else range(1, old.count)
        if name == 'equipment':
            order = [*range(FIRST_EQUIPMENT, old.count), *range(1, FIRST_EQUIPMENT)]
        for target in reversed(order) if name == 'skill' else order:
            first = old.row(target)
            if (target in taken or target in names or target + (1000 if name == 'item' else 0) in goods or not unused(name, first, self.class_names)
                    or mine.row(target) != first or new.row(target) != first or fixed and fixed.row(target) != first
                    or name == 'skill' and target in SKILLS_NOT_FREE
                    or name == 'equipment' and (u16(first, 0x62) or first[0x66] or u16(first, 0x6C))):
                continue
            return target
        raise Unsafe(f'All {kind.title.lower()} numbers are in use.')

    def put_table(self, index, table, rows):
        if len(rows) == table.count:
            data = table.replace({i: row for i, row in enumerate(rows) if row != table.row(i)})
        else:
            data = table_with(table, rows)
        self.files.put_entries(BATTLE, {index: data})

    def follow_effects(self, moved, effects):
        """Which classes may learn a spell stands in a table with the spell's number."""
        old, mine, new = (self.table(side, ACCESS) for side in (None, self.other, self.side))
        if None in (old, mine, new):
            return
        rows = rows_of(new)
        for number, target in moved.items():
            if number >= new.count or number < old.count or blank(new.row(number)):
                continue
            rows += [b'\xff' * old.row_size] * (target + 1 - len(rows))
            rows[target] = new.row(number)
            rows[number] = mine.row(number) if number < mine.count else b'\xff' * old.row_size
        if rows != rows_of(new):
            self.put_table(ACCESS, new, rows)

    # ---- texts --------------------------------------------------------------------------------------
    def record_names(self):
        """Two records may use one text number for different texts: the added one takes a free number."""
        base, mine, new = (self.texts(side) for side in (None, self.other, self.side))
        integrated = self.texts(self.integrated) if self.integrated else {}
        for name, kind in KINDS.items():
            if not kind.names:
                continue
            old, ours, table = (self.table(side, kind.table) for side in (None, self.other, self.side))
            if None in (old, ours, table) or table.data == old.data or table.row_size != ours.row_size:
                continue
            used = {u16(row, at) for t in (old, ours, table) for row in rows_of(t) for at in kind.names}
            ours_new = {u16(ours.row(i), at) for i in range(ours.count) for at in kind.names
                        if i >= old.count or ours.row(i) != old.row(i)}
            in_use = {u16(old.row(i), at) for i in range(1, old.count) if not unused(name, old.row(i), self.class_names)
                      for at in kind.names}
            if self.integrated:
                fixed = self.integrated.text_numbers(kind)
                used |= fixed
                ours_new |= self.other.text_numbers(kind) if self.leaves else set()
            renamed, changes = {}, {}
            for number in range(1, table.count):
                row = table.row(number)
                if number < old.count and row == old.row(number) or number < ours.count and row == ours.row(number) \
                        or (kind.table, number) in self.same_things | self.placed:
                    continue
                row = bytearray(row)
                for at in kind.names:
                    text = u16(row, at)
                    keys = kind.keys(text)
                    if not text:
                        continue
                    if any(key in base for key in keys) and (text in in_use or not (
                            number >= old.count or unused(name, old.row(number), self.class_names))):
                        continue                    # a text of the game's own
                    if text not in renamed:
                        different = any(key in mine and mine[key] != new.get(key) for key in keys) and (
                            text in ours_new or not any(key in base for key in keys))
                        if not different and not (text in ours_new and number not in self.moves[name]
                                                  and text not in {number}):
                            continue
                        choices = [number, *range(1, 10 ** kind.text[1])]
                        target = next((n for n in choices if n not in used and not any(
                            key in t for key in kind.keys(n) for t in (base, mine, new, integrated))), None)
                        if target is None:
                            raise Unsafe(f'All text numbers for {kind.title.lower()} are in use.')
                        used.add(target)
                        renamed[text] = target
                        self.text_moves.update(zip(keys, kind.keys(target)))
                    put16(row, at, renamed[text])
                if row != table.row(number):
                    changes[number] = bytes(row)
            if changes:
                self.files.put_entries(BATTLE, {kind.table: table.replace(changes)})

    def unit_names(self):
        base, mine, new = (self.texts(side) for side in (None, self.other, self.side))

        def key(number):
            return f'UNITNAME{number >> 8}_LC_UNITNAME_{number:04d}_TEXT'
        ours = {words(mine[key(n)]).casefold(): n for n in FREE_NAMES if mine.get(key(n)) and key(n) not in base}
        free = [n for n in FREE_NAMES if not any(t.get(key(n)) for t in (base, mine, new))]
        for number in FREE_NAMES:
            text = new.get(key(number))
            if not text or key(number) in base or mine.get(key(number)) in (None, b'', text):
                continue
            called = words(text)
            target = ours.get(called.casefold())
            if target is None:
                if not free:
                    raise Unsafe('All free unit names are in use.')
                target = free.pop(0)
                self.notes.append(f'The unit name “{called}” has a new number.')
                self.text_moves[key(number)] = key(target)
            else:
                self.text_moves[key(number)] = None
            self.move('name', number, target)

    def move_texts(self):
        if not self.text_moves:
            return
        moves = self.text_moves
        for path in [path for path in self.files.rows if LOCALIZE.fullmatch(path)]:
            base = self.texts(None, path)
            mine = self.texts(self.other, path)
            pack, changes = self.files.pack(path), {}
            for index in range(len(pack)):
                if pack.entry(index)[:4] != b'txte':
                    continue
                table = Txte(pack.entry(index))
                now = table.mapping()
                put, gone = {}, []
                for old, new in moves.items():
                    if old not in now:
                        continue
                    if new:
                        put[new] = now[old]
                    # The old number belongs to the other project, or to nobody.
                    before = base.get(old) if self.leaves else mine.get(old, base.get(old))
                    if before is None:
                        gone.append(old)
                    elif old not in put:
                        put[old] = before
                if put or gone:
                    changes[index] = table.rebuild(put, [key for key in gone if key not in put])
            self.files.put_entries(path, changes)

    # ---- pictures ---------------------------------------------------------------------------------------
    def icons(self):
        ours = {icon_import.identity(row): row for row in icon_import.catalog(self.other.editor.get('customIcons'))}
        rows = icon_import.catalog(self.side.editor.get('customIcons'))
        used = set(ours) | {icon_import.identity(row) for row in rows}
        renames, result = defaultdict(dict), []
        for row in rows:
            path, other = icon_import.archive_path(row['bank']), ours.get(icon_import.identity(row))
            if other is None or self.picture(self.files, row) == self.picture(self.theirs, other) or path not in self.files:
                result.append(row)
                continue
            number = next((n for n in range(icon_import.FIRST_FREE, 10000) if (row['bank'], n) not in used), None)
            if number is None:
                raise Unsafe('All custom icon numbers are in use.')
            used.add((row['bank'], number))
            pattern = icon_import.BANKS[row['bank']]
            renames[path][pattern.format(row['id'])] = pattern.format(number)
            self.move('icon:' + row['bank'], row['id'], number)
            result.append({**row, 'id': number})
        for path, names in renames.items():
            self.files.put_entries(path, {0: Pictures(self.files.pack(path).entry(0)).renamed(names)})
        if renames:
            self.side.editor['customIcons'] = result

    @staticmethod
    def picture(files, row):
        pack = files.pack(icon_import.archive_path(row['bank']))
        if pack is None:
            return None
        return Pictures(pack.entry(0)).body(icon_import.BANKS[row['bank']].format(row['id']))

    def pictures(self):
        """New weapon sprites stand at the end of one list; the added project's go behind the other's."""
        if BATTLE not in self.files:
            return
        packs = []
        for content in (self.common(BATTLE), self.get(self.other, BATTLE), self.files.content(BATTLE)):
            packs.append(Pakd(Pakd(content).entry(PICTURES)))
        old, mine, new = packs
        if len(new) <= len(old) or len(mine) <= len(old):
            return
        entries = [new.entry(i) if i < len(old) else mine.entry(i) for i in range(len(mine))]
        ids = pack_ids(new)
        known = {mine.entry(i): i for i in range(len(old), len(mine))}
        for index in range(len(old), len(new)):
            data = new.entry(index)
            target = known.get(data)
            if target is None:
                target = len(entries)
                entries.append(data)
            if target != index:
                self.move('picture', index, target)
        if ids:
            theirs = pack_ids(mine) or []
            ids = [*theirs, *range(max([*ids, *theirs]) + 1, max([*ids, *theirs]) + 1 + len(entries) - len(theirs))]
        self.files.put_entries(BATTLE, {PICTURES: build_pack(entries, ids)})

    def visuals(self):
        """Spell visuals made in the editor: sequences at the end of the game's own list, named by the abilities."""
        for path in [path for path in self.files.rows if path.endswith('.efz') and path in self.theirs]:
            contents = [self.common(path), self.theirs.content(path), self.files.content(path)]
            if any(content is None or content[:4] != b'EFX0' for content in contents):
                continue
            old, mine, new = map(visuals_of, contents)
            clash = [n for n in new if n not in old and n in mine and new[n] != mine[n]]
            if not clash:
                continue
            index = self.common(INDICES)
            count, at = struct.unpack_from('<II', index, 4)
            starts = struct.unpack_from(f'<{count}I', index, at)
            used, moves = {*mine, *new}, {}
            for side in (self.other, self.side):         # numbers an ability already asks for stay out as well
                table = self.table(side, 16)
                for row in rows_of(table) if table else ():
                    used.update(root for at in (0x84, 0xAE) if (root := self.root(row, at, path, starts)))
            for number in clash:
                moves[number] = max(used) + 1
                used.add(moves[number])
            raw = bytearray(contents[2])
            for start, _, op, owner in visuals_of(contents[2], chunks=True):
                if op in (0x600, 0x610, 0x620) and owner in moves:
                    put16(raw, start + 12, moves[owner])
            self.files.put(path, bytes(raw))

            def rebind(number, row):
                if (16, number) in self.placed:
                    return
                for at in (0x84, 0xAE):
                    root = self.root(row, at, path, starts)
                    if root in moves:
                        animation, variant = self.binding(u16(row, at), moves[root], starts)
                        put16(row, at, animation)
                        row[at + 2] = variant
            self.files.edit_rows(BATTLE, 16, rebind)
            names = (self.side.editor.get('spellVisuals') or {}).get(path)
            if isinstance(names, dict):
                moved = {}
                for number, entry in names.items():
                    target = moves.get(int(number), int(number))
                    if target != int(number):
                        animation, variant = self.binding(entry['animation'], target, starts)
                        entry = {**entry, 'animation': animation, 'variant': variant}
                    moved[str(target)] = entry
                self.side.editor['spellVisuals'] = {**self.side.editor['spellVisuals'], path: moved}

    @staticmethod
    def root(row, at, path, starts):
        animation = u16(row, at)
        if animation < MAGIC:
            return starts[animation] + row[at + 2] if path == COMMON_VISUALS and animation < len(starts) else None
        return 1 + row[at + 2] if path == f'effect/global/magic/m{animation - MAGIC:04d}.efz' else None

    @staticmethod
    def binding(animation, number, starts):
        """How an ability names this sequence (newBinding in visualauthor.js)."""
        start = starts[animation] if animation < MAGIC else 1
        if 0 <= number - start <= 255:
            return animation, number - start
        if animation < MAGIC:
            found = next((i for i, start in enumerate(starts[:MAGIC]) if 0 <= number - start <= 255), None)
            if found is not None:
                return found, number - starts[found]
        raise Unsafe('The two projects have more new spell visuals than fit into one list.')

    def bonuses(self):
        """Bonus objectives: every battle names lists, a list names pairs, a pair a condition and a reward."""
        parts = (REWARDS, PAIRS, POOLS, STAGES)
        old, mine, new = ({index: self.table(side, index) for index in parts} for side in (None, self.other, self.side))
        if any(None in tables.values() for tables in (old, mine, new)) or all(
                new[i].data == old[i].data or mine[i].data == old[i].data for i in parts[:3]):
            return

        def appended(index, change):
            """Rows at the end of the list: equal ones are shared, the others go behind the other project's."""
            count, added, moves = old[index].count, rows_of(mine[index])[old[index].count:], {}
            for number in range(count, new[index].count):
                row = change(new[index].row(number))
                if row not in added:
                    added.append(row)
                moves[number] = count + added.index(row)
            return moves, [*rows_of(new[index])[:count], *added]
        rewards, rows = appended(REWARDS, bytes)
        self.rewards = {old: new for old, new in rewards.items() if old != new}
        if len(rows) > 256:
            raise Unsafe('All bonus reward numbers are in use.')
        self.put_table(REWARDS, new[REWARDS], rows)

        def named(table, count):
            """The lists the battles use, and the pairs in them."""
            pools = {u16(table[STAGES].row(n), 0x30 + 2 * k) for n in range(1, table[STAGES].count) for k in range(5)}
            return {u16(table[POOLS].row(pool), 2 + 2 * k) for pool in pools if 0 < pool < table[POOLS].count for k in range(10)}
        in_game, taken = named(old, 0), named(old, 0) | named(mine, 0) | named(new, 0)
        pairs, moved = [bytearray(row) for row in rows_of(new[PAIRS])], {}
        limit = min(640, old[PAIRS].count)
        for number, row in enumerate(pairs):
            if number >= old[PAIRS].count or row == old[PAIRS].row(number):
                continue
            row[1] = rewards.get(row[1], row[1])
            if number in in_game or mine[PAIRS].row(number) in (old[PAIRS].row(number), bytes(row)):
                continue
            target = next((n for n in range(1, limit) if n not in taken and mine[PAIRS].row(n) == old[PAIRS].row(n)
                           and new[PAIRS].row(n) == old[PAIRS].row(n)), None)
            if target is None:
                raise Unsafe('All bonus objective numbers are in use.')
            taken.add(target)
            moved[number] = target
        for number, target in moved.items():
            pairs[target] = pairs[number]
            pairs[number] = bytearray(mine[PAIRS].row(number))
        self.put_table(PAIRS, new[PAIRS], [bytes(row) for row in pairs])

        def pool(row):
            row = bytearray(row)
            for k in range(10):
                put16(row, 2 + 2 * k, moved.get(u16(row, 2 + 2 * k), u16(row, 2 + 2 * k)))
            return bytes(row)
        pools, rows = appended(POOLS, pool)
        self.put_table(POOLS, new[POOLS], rows)

        def stage(number, row):
            if row != old[STAGES].row(number):
                for k in range(5):
                    put16(row, 0x30 + 2 * k, pools.get(u16(row, 0x30 + 2 * k), u16(row, 0x30 + 2 * k)))
        self.files.edit_rows(BATTLE, STAGES, stage)

    def story(self):
        from . import project_merge_story as stories
        try:
            for story in stories.chapters(self):
                story.prepare()
        except (ValueError, IndexError, KeyError, struct.error) as error:
            raise error if isinstance(error, Unsafe) else Unsafe(f'A chapter uses a layout the editor does not know ({error}).')

    def rename_text(self, old, new):
        """A text under another key; a second new name counts from the first one."""
        first = next((key for key, value in self.text_moves.items() if value == old), old)
        self.text_moves[first] = new

    # ---- characters -----------------------------------------------------------------------------------------
    def characters(self):
        rows = art_registry.registrations(self.side.editor.get('artEntries'))
        mine = art_registry.registrations(self.other.editor.get('artEntries'))
        ours = {(row['directory'], row['id']): row['path'] for row in mine}
        paths = {row['path'].casefold() for row in mine} | {path.casefold() for table in self.stock_files.values() for path in table.values()}
        records = art_registry.characters(self.side.editor.get('customCharacters'))
        theirs = art_registry.characters(self.other.editor.get('customCharacters'))
        stems, taken = {}, {directory: {*self.stock_files.get(directory, {}), *(i for d, i in ours if d == directory),
                                        *(row['id'] for row in rows if row['directory'] == directory)} for directory in (20, 30)}
        changed = []
        for row in rows:
            directory, path = row['directory'], row['path']
            if directory not in (20, 30):
                changed.append(row)
                continue
            stem = re.sub(r'(00)?\.dat$', '', path[7:]) if directory == 30 else path[7:-4]
            if stem not in stems:
                stems[stem] = self.stem(stem, records, theirs, paths)
            new_stem = stems[stem]
            if new_stem is None:                    # the same character in both projects
                changed.append(row)
                continue
            number = row['id']
            if (directory, number) in ours:
                number = max(taken[directory], default=0) + 1
                taken[directory].add(number)
                self.move('actor' if directory == 20 else 'face', row['id'], number)
            new_path = f"object/{new_stem}{'00' if directory == 30 else ''}.dat"
            changed.append({'directory': directory, 'id': number, 'path': new_path})
            if new_path != path:
                content = renamed_object(self.files.content(path), stem, new_stem)
                self.files.put(path, content)
                kind, member, _ = self.files.contents[path]
                self.files.move(path, new_path, member.replace(stem, new_stem) if member else None)
        self.stems = {stem: new for stem, new in stems.items() if new and new != stem}
        if not self.moves['actor'] and not self.moves['face'] and not self.stems:
            return
        self.side.editor['artEntries'] = changed
        for row in changed:
            if row['directory'] == 30 and row['path'] in self.files:
                pack = self.files.pack(row['path'])
                ids = pack_ids(pack)
                if ids:
                    now = [self.moves['face'].get(i - 0x10000, i - 0x10000) + 0x10000 if 0x10000 <= i < 0x20000
                           else self.moves['actor'].get(i, i) for i in ids]
                    if now != ids:
                        self.files.put(row['path'], build_pack([pack.entry(i) for i in range(len(pack))], now))
        for record in records:
            stem = self.stems.get(record['stem'], record['stem'])
            actor, face = self.moves['actor'].get(record['actor'], record['actor']), self.moves['face'].get(record['appearance'], record['appearance'])
            if (stem, actor, face) != (record['stem'], record['actor'], record['appearance']):
                record.update(stem=stem, actor=actor, appearance=face)
        self.side.editor['customCharacters'] = records
        self.menu_faces()

    def stem(self, stem, records, theirs, paths):
        """A file name for this character that is not in use, None if the other project has the same character."""
        path = f'object/{stem}.dat'
        if path in self.files and path in self.theirs:
            record = next((r for r in records if r['stem'] == stem), None)
            other = next((r for r in theirs if r['stem'] == stem), None)
            numbers = ('name', 'template', 'actor', 'appearance')
            if record and other and all(record[key] == other[key] for key in numbers) or self.files.content(path) == self.theirs.content(path):
                return None
        if path.casefold() not in paths and f'object/{stem}00.dat'.casefold() not in paths:
            return stem
        for letter in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ':
            name = stem[:17] + letter
            if f'object/{name}.dat'.casefold() not in paths and f'object/{name}00.dat'.casefold() not in paths:
                return name
        raise Unsafe(f'No free file name for the character {stem}.')

    def menu_faces(self):
        """The faces in the menus: one list by portrait number, one by file name."""
        pack = self.files.pack(FACES)
        if pack is not None and self.moves['face']:
            old = Pakd(self.common(FACES))
            base = set(pack_ids(old) or ())
            ids = pack_ids(pack)
            now = [i if i in base else self.moves['face'].get(i, i) for i in ids]
            entries = [pack.entry(i) for i in range(len(pack))]
            for i, ident in enumerate(ids):
                if ident not in base:
                    for stem, new in self.stems.items():
                        entries[i] = renamed_object(entries[i], stem, new)
            self.files.put(FACES, build_pack(entries, now))
        if self.stems and UNIT_FACES in self.files:
            pack = self.files.pack(UNIT_FACES)
            arc = Pictures(pack.entry(0))
            names = {}
            for stem, new in self.stems.items():
                start = f'com_unit_face_{stem.lower()}_'
                names.update({name: f'com_unit_face_{new.lower()}_' + name[len(start):] for name in arc.rows if name.lower().startswith(start)})
            if names:
                self.files.put_entries(UNIT_FACES, {0: arc.renamed(names)})

    # ---- battles ------------------------------------------------------------------------------------------------
    def rosters(self, fixed=False):
        """A new battle file whose number the other project uses for another battle."""
        rows = art_registry.registrations(self.side.editor.get('artEntries'))
        mine = {row['id']: row['path'] for row in (self.other.generated() if fixed else self.other.registrations()) if row['directory'] == 1001}
        stock = self.stock_files.get(1001, {})
        own = {row['id'] for row in rows if row['directory'] == 1001}
        paths = {path.casefold() for path in (*mine.values(), *stock.values())} | {row['path'].casefold() for row in rows}
        renamed = {}
        for row in rows:
            if row['directory'] != 1001:
                continue
            number, path = row['id'], row['path']
            if path in self.theirs and mine.get(number) == path and self.theirs.content(path) == self.moved_units(path):
                continue
            if number not in mine and path.casefold() not in {p.casefold() for p in mine.values()}:
                continue
            target = max([606, *mine, *stock, *own]) + 1
            own.add(target)
            name = next(n for n in range(2100, 65000) if f'battle/entry/entry_unit_{n}.dat' not in paths)
            new_path = f'battle/entry/entry_unit_{name}.dat'
            paths.add(new_path)
            self.move('roster', number, target)
            renamed[path] = {'directory': 1001, 'id': target, 'path': new_path}
            if path in self.files:
                self.files.move(path, new_path, f'entry_unit_{name}.pack')
            self.notes.append(f'The battle file {path.rsplit("/", 1)[-1][:-4]} is now {new_path.rsplit("/", 1)[-1][:-4]}.')
        if renamed:
            self.side.editor['artEntries'] = [renamed.get(row['path'], row) for row in rows]

    def moved_units(self, path):
        """The battle file as it will be: the same bytes can mean other weapons in each project."""
        before = self.files.content(path)
        self.units(path)
        after = self.files.content(path)
        self.files.put(path, before)
        return after

    def events(self, fixed=False):
        """World Map Events of both projects on the same spot: the added one goes to a free spot."""
        ours, added = (world_map.edits(side.editor.get(world_map.KEY)) for side in (self.other, self.side))
        builtin = {slot: key for slot, key in world_map.LEGACY_SLOTS.items() if key}
        busy = {slot for slot, key in builtin.items() if self.other.mods.get(key) or self.side.mods.get(key)}
        busy |= set() if fixed else set(ours['events'])
        clash = [slot for slot in added['events'] if slot in busy and added['events'][slot] != ours['events'].get(slot)]
        if not clash:
            return
        order = [*world_map.LEGACY_SLOTS, *(slot for slot in world_map.SLOTS if slot not in world_map.LEGACY_SLOTS)]
        free = [slot for slot in order if slot not in busy and slot not in added['events'] and slot not in ours['events']]
        moved = {}
        for slot in clash:
            if not free:
                raise Unsafe(f'All {art_registry.WORLD_EVENT_CAPACITY} spots for World Map Events are in use.')
            moved[slot] = free.pop(0)
            self.notes.append(f'The world map battle “{added["events"][slot]["title"]}” has a new spot on the map.')
        move_events(self.side, added['events'], moved)

    # ---- everything that refers to a moved number -------------------------------------------------------------------
    def now(self, kind, value):
        if kind == 'thing':
            if value >= 1000:
                return self.moves['item'].get(value - 1000, value - 1000) + 1000
            kind = 'equipment'
        return self.moves[kind].get(value, value) if kind in self.moves else value

    def rewrite(self, row, fields, where):
        for at, size, kind in fields:
            value = row[at] if size == 1 else u16(row, at)
            new = self.now(kind, value)
            if new == value:
                continue
            if size == 1:
                if new > 255:
                    raise Unsafe(f'{where} has room for numbers up to 255 only; {new} does not fit.')
                row[at] = new
            else:
                put16(row, at, new)

    def icon_field(self, name, row):
        at, bank = {'equipment': (0x70, 'itemicon'), 'item': (0x16, 'itemicon')}.get(name, (0xAA, None))
        if name == 'effect':
            bank = {1: 'spell_icon', 2: 'skill_icon', 3: 'finishblow_icon'}.get(row[0xAC])
        value = u16(row, at)
        if bank and value >= icon_import.FIRST_FREE:
            put16(row, at, self.moves['icon:' + bank].get(value, value))

    def watched(self):
        """Numbers that would be suspicious in bytes nobody has explained."""
        out = {}
        for kind, moves in self.moves.items():
            if kind in ('item', 'equipment', 'effect', 'skill', 'sheet', 'actor', 'face', 'roster'):
                for number in moves:
                    out[number + (1000 if kind == 'item' else 0)] = kind
        return out

    def references(self):
        self.moves = defaultdict(dict, {kind: {a: b for a, b in moves.items() if a != b}
                                        for kind, moves in self.moves.items()})
        if not any(self.moves.values()):
            return
        if BATTLE in self.files:
            self.battle_data()
        for path in list(self.files.rows):
            if ENTRY.fullmatch(path):
                self.units(path)
            elif path == MENU:
                self.menu()
            elif SCENE.fullmatch(path):
                self.scene(path)

    def battle_data(self):
        base, pack = Pakd(self.common(BATTLE)), self.files.pack(BATTLE)
        watched, changes = self.watched(), {}
        for index in range(len(pack)):
            before, after = base.entry(index), pack.entry(index)
            if before == after or index == PICTURES:
                continue
            if index in REFERENCES or index in OF_TABLE or index in (70, ACTORS):
                old, table = Xlce(before), Xlce(after)
                new = {}
                for number in range(table.count):
                    row = table.row(number)
                    if (number < old.count and row == old.row(number) or (index, number) in self.placed) and index != ACTORS:
                        continue
                    row = bytearray(row)
                    self.rewrite(row, REFERENCES.get(index, ()), 'A record')
                    if index in (11, 13, 16):
                        self.icon_field(OF_TABLE[index], row)
                    if index == 70:
                        for kind_at, at in ((1, 2), (6, 8)):
                            if row[kind_at] == 1:
                                self.rewrite(row, [(at, 2, 'thing')], 'A bonus reward')
                    if index == ACTORS and number >= old.count:
                        struct.pack_into('<I', row, 8, self.now('actor', struct.unpack_from('<I', row, 8)[0]))
                    if row != table.row(number):
                        new[number] = bytes(row)
                data = table.replace(new) if new else after
                if index == ACTORS and self.stems:
                    data = rename_actors(data, old.count, {old_.lower(): new_.lower() for old_, new_ in self.stems.items()})
                changes[index] = data
            elif index not in PLAIN and watched:
                for at in range(0, len(after) - 1):
                    if (at + 1 >= len(before) or after[at:at + 2] != before[at:at + 2]) and u16(after, at) in watched:
                        kind = KINDS.get(watched[u16(after, at)])
                        raise Unsafe(f'Battle data table {index} was changed in “{self.side.name}” and may name '
                                     f'{(kind.title if kind else "sprite").lower()} #{u16(after, at)}, which needs a new number.')
        self.files.put_entries(BATTLE, changes)

    def unit_row(self, row, where):
        self.rewrite(row, UNIT, where)
        if self.moves['effect'] and all(u16(row, 0x42 + 2 * k) & 0xF000 == tag for k, tag in enumerate(ENTRY_SPELL_TAGS)):
            for k, tag in enumerate(ENTRY_SPELL_TAGS):
                new = self.now('effect', u16(row, 0x42 + 2 * k) & ENTRY_SPELL_ID_MASK)
                if new > ENTRY_SPELL_ID_MASK:
                    raise Unsafe(f'{where} uses an extra spell slot; spell #{new} does not fit there.')
                put16(row, 0x42 + 2 * k, tag | new)

    def unit_table(self, data, before, where):
        table = Xlce(data)
        if table.row_size != UNIT_ROW:
            raise Unsafe(f'{where} uses an unknown layout.')
        old = Xlce(before) if before is not None and before[:4] == b'xlce' else None
        same = {bytes(old.row(i)) for i in range(old.count)} if old and old.row_size == UNIT_ROW else set()
        changes = {}
        for number in range(table.count):
            if table.row(number) in same:
                continue
            row = bytearray(table.row(number))
            self.unit_row(row, where)
            if row != table.row(number):
                changes[number] = bytes(row)
        return table.replace(changes) if changes else data

    def units(self, path):
        pack = self.files.pack(path)
        if pack is None or len(pack) != 2 or pack.entry(0)[:4] != b'xlce':
            return
        base = self.common(path)
        old = Pakd(base) if base is not None else None
        changes = {0: self.unit_table(pack.entry(0), old and old.entry(0), path)}
        sprites = bytearray(pack.entry(1))
        count = min(struct.unpack_from('<I', sprites)[0], (len(sprites) - 16) // 8)
        if self.moves['actor'] or self.moves['face']:
            for number in range(count):
                actor, face = struct.unpack_from('<II', sprites, 16 + 8 * number)
                struct.pack_into('<II', sprites, 16 + 8 * number, self.now('actor', actor), self.now('face', face))
        changes[1] = bytes(sprites)
        self.files.put_entries(path, changes)

    def goods(self, own=False):
        table = self.table(None, SHOPS, MENU) if self.common(MENU) is not None else None
        out = {u16(row, 0): row for row in rows_of(table)} if table else {}
        if self.integrated and not own:
            out.update(dict.fromkeys(self.integrated.numbers.get('shop', ())))
        return out

    def shops(self):
        """The game's shop list has rows for some free numbers. What a mod put there is sold under its new number as well."""
        old = self.goods(own=True)
        moved = [key for key in old if self.now('thing', key) != key]
        if not moved:
            return
        self.files.take(MENU)
        table = self.files.table(MENU, SHOPS)
        rows = {u16(row, 0): row for row in rows_of(table)}
        if len(rows) != table.count:
            return
        for key in moved:
            row = rows.get(key)
            if row is not None:
                new = bytearray(row)
                self.rewrite(new, SHOP, 'A shop')
                rows.setdefault(u16(new, 0), bytes(new))
            rows[key] = old[key]
        self.files.put_entries(MENU, {SHOPS: table_with(table, list(rows.values()))})

    def menu(self):
        base = Pakd(self.common(MENU)) if self.common(MENU) is not None else None
        pack = self.files.pack(MENU)
        watched = {number for number, kind in self.watched().items() if kind in ('item', 'equipment') and number > 255}
        for index in range(len(pack)):
            before = base.entry(index) if base else b''
            after = pack.entry(index)
            if before == after:
                continue
            if index in (SHOPS, AUCTIONS) and after[:4] == b'xlce':
                old = {bytes(row) for row in rows_of(Xlce(before))} if before else set()

                def change(number, row):
                    if bytes(row) not in old:
                        self.rewrite(row, SHOP, 'A shop')
                self.files.edit_rows(MENU, index, change)
            elif any(u16(after, at) in watched for at in range(len(after) - 1) if after[at:at + 2] != before[at:at + 2]):
                raise Unsafe(f'{MENU} (part {index}) may name an item or equipment that needs a new number.')

    def scene(self, path):
        """Who appears in a scene, their pictures, and the units that join there."""
        pack = self.files.pack(path)
        ids = pack_ids(pack) if pack is not None else None
        if not ids:
            return
        base = self.common(path)
        old = Pakd(base) if base is not None and base[:4] == b'pakd' else None
        old_ids = pack_ids(old) if old and len(old) else None
        before = dict(zip(old_ids, (old.entry(i) for i in range(len(old))))) if old_ids else {}
        entries = [pack.entry(i) for i in range(len(pack))]
        now = list(ids)
        for i, ident in enumerate(ids):
            data = entries[i]
            if before.get(ident) == data:
                continue
            if UNIT_COPY < ident < UNIT_COPY + 0x1000 and data[:4] == b'xlce':
                entries[i] = self.unit_table(data, before.get(ident), path)
                now[i] = UNIT_COPY + self.now('roster', ident - UNIT_COPY)
            elif PORTRAIT <= ident < PORTRAIT + 0x1000:
                now[i] = PORTRAIT + self.now('face', ident - PORTRAIT)
                for stem, new in getattr(self, 'stems', {}).items():
                    entries[i] = renamed_object(entries[i], stem, new)
            elif SPRITE <= ident < SPRITE + 0x10000:
                now[i] = SPRITE + self.now('actor', ident - SPRITE)
                for stem, new in getattr(self, 'stems', {}).items():
                    entries[i] = renamed_object(entries[i], stem, new)
            elif data[:4] == b'xlce' and Xlce(data).row_size == 12:
                table = Xlce(data)
                old_table = Xlce(before[ident]) if ident in before else None
                changes = {}
                for number in range(table.count):
                    if old_table and number < old_table.count and table.row(number) == old_table.row(number):
                        continue
                    row = bytearray(table.row(number))
                    self.rewrite(row, [(0, 2, 'name'), (2, 2, 'face'), (6, 2, 'actor')], path)
                    changes[number] = bytes(row)
                entries[i] = table.replace(changes) if changes else data
        order = sorted(range(len(now)), key=lambda i: now[i])
        if now != ids or any(entries[i] != pack.entry(i) for i in range(len(pack))):
            self.files.put(path, build_pack([entries[i] for i in order], [now[i] for i in order]))

    # ---- settings of the added project ---------------------------------------------------------------------------------
    def settings(self):
        editor, moves = self.side.editor, self.moves
        random = (editor.get('menuMods') or {}).get('randomEncounterValues') if self.rewards else None
        if isinstance(random, dict):
            random = {**random, **{key: self.rewards.get(random[key], random[key]) for key in ('bonusReward', 'fallbackReward') if key in random},
                      'bonusExtra': [[condition, self.rewards.get(reward, reward)] for condition, reward in random.get('bonusExtra') or ()]}
            editor['menuMods'] = {**editor['menuMods'], 'randomEncounterValues': random}
        if not any(moves.values()):
            return

        def listed(kind, values):
            return sorted({self.now(kind, value) for value in values})
        for key, fields in {'communityClassGroups': {'templates': 'sheet', 'classes': 'class'}, 'communitySpellSets': {'classes': 'class'},
                            'communitySkillSets': {'classes': 'class'}, 'communityEquipmentSets': {'members': 'equipment'},
                            'communityEquipmentPermissions': {'classes': 'class', 'equipment': 'equipment'}}.items():
            if isinstance(editor.get(key), list):
                editor[key] = [{**row, **{name: listed(kind, row[name]) for name, kind in fields.items() if name in row}}
                               for row in editor[key]]
        if isinstance(editor.get('communityEquipmentSets'), list):
            editor['communityEquipmentSets'] = [{**row, 'skill': self.now('skill', row.get('skill', 0))} for row in editor['communityEquipmentSets']]
        for key, kind in (('communitySpellSets', 'effect'), ('communitySkillSets', 'skill')):
            if moves[kind] and isinstance(editor.get(key), list):
                for row in editor[key]:
                    levels = list(row['levels'])
                    for old, new in moves[kind].items():
                        if old < len(row['levels']):
                            levels += [255] * (new + 1 - len(levels))
                            levels[new], levels[old] = row['levels'][old], 255
                    row['levels'] = levels
        groups = editor.get('builtinClassGroupOverrides')
        if isinstance(groups, dict):
            editor['builtinClassGroupOverrides'] = {
                group: {str(self.now('sheet' if group == 'sheets' else 'class', int(number))): value for number, value in rows.items()}
                for group, rows in groups.items()}
        if editor.get('customCharacters'):
            editor['customCharacters'] = [{**row, 'template': self.now('sheet', row['template']), 'classId': self.now('class', row['classId']),
                                           'baseTemplate': self.now('sheet', row['baseTemplate'])}
                                          for row in art_registry.characters(editor['customCharacters'])]
        if isinstance(editor.get('customPeople'), list):
            editor['customPeople'] = [{**row, 'template': self.now('sheet', row.get('template'))} for row in editor['customPeople']]
        for key in ('shopHiringRoster',):
            if isinstance(editor.get(key), list):
                editor[key] = [self.hire(row) for row in editor[key]]
        plan = editor.get('shopHiringPlan')
        if isinstance(plan, dict) and isinstance(plan.get('pool'), list):
            editor['shopHiringPlan'] = {**plan, 'pool': [self.hire(row) for row in plan['pool']]}
        mods = editor.get('menuMods')
        if isinstance(mods, dict):
            mods = editor['menuMods'] = dict(mods)
            if isinstance(mods.get('alwaysAvailableClasses'), list):
                mods['alwaysAvailableClasses'] = [c for c in listed('class', mods['alwaysAvailableClasses']) if c < 80]  # the menu stops at 80
            if isinstance(mods.get('enemyEquipmentOverrides'), dict):
                mods['enemyEquipmentOverrides'] = {str(self.now('equipment', int(number))): value for number, value in mods['enemyEquipmentOverrides'].items()}
            if isinstance(mods.get('trapAiProfile'), int):
                mods['trapAiProfile'] = self.now('ai', mods['trapAiProfile'])
            for key, kind in (('enemySkillRules', 'skill'), ('enemyClassMinimums', 'class')):      # one value for each number, from 1 on
                if moves[kind] and isinstance(mods.get(key), list):
                    from .menu_runtime import settings as plain
                    values, usual = list(mods[key]), plain()[key]
                    for old in moves[kind]:
                        if 0 < old <= len(values):
                            values[old - 1] = usual[old - 1]
                    for old, new in moves[kind].items():
                        if 0 < old <= len(values) and new and new <= len(values):
                            values[new - 1] = mods[key][old - 1]
                    mods[key] = values
            if moves['ai'] and mods.get('aiPlusReplacements'):
                raise Unsafe('Both projects add AI profiles, and the added project replaces some of them by others.')
            if icon_import.STOCK_SKILL_ICONS in mods:
                icons = icon_import.stock_skill_icons(mods)
                mods[icon_import.STOCK_SKILL_ICONS] = {
                    bank: {str(self.now('skill' if bank == 'skill' else 'effect', int(number))): icon for number, icon in choices.items()}
                    for bank, choices in icons.items()}

    def hire(self, row):
        row = dict(row)
        if 'class' in row:
            row['class'] = self.now('class', row['class'])
        if isinstance(row.get('templates'), list):
            row['templates'] = [self.now('sheet', number) for number in row['templates']]
        if isinstance(row.get('identity'), dict) and 'nameId' in row['identity']:
            row['identity'] = {**row['identity'], 'nameId': self.now('name', row['identity']['nameId'])}
        return row


# ---- helpers for whole parts ---------------------------------------------------------------------------------------
def rename_actors(data, first, names):
    """Rows of the sprite list name the sprite's files."""
    table = Xlce(data)
    out = bytearray(data)
    for number in range(first, table.count):
        at = table.header + number * table.row_size
        text = struct.unpack_from('<Q', data, at)[0]
        name = data[text:data.index(0, text)].decode('ascii')
        if name in names:
            while len(out) % 16:
                out.append(0)
            struct.pack_into('<Q', out, at, len(out))
            out += names[name].encode('ascii') + b'\0'
    while len(out) % 16:
        out.append(0)
    return bytes(out)


def move_events(side, events, moved):
    """World Map Events to other spots, with their battlefield, units, scenes and hand-made map details."""
    editor, files = side.editor, side.files
    before = {slot: world_map.slot_recipe(slot, events) for slot in moved}
    kept = {moved.get(slot, slot): event for slot, event in events.items()}
    editor[world_map.KEY] = {**editor[world_map.KEY], 'events': kept}
    after = {slot: world_map.slot_recipe(new, kept) for slot, new in moved.items()}
    rosters = editor.get(battle_encounters.ROSTER_EDITS)
    if isinstance(rosters, dict):
        editor[battle_encounters.ROSTER_EDITS] = {
            'world-' + moved.get(key[6:], key[6:]) if key.startswith('world-') else key: value for key, value in rosters.items()}
    numbers = {name: {before[slot][name]: after[slot][name] for slot in moved} for name in ('node', 'road', 'stage')}
    renames, resources = {}, {}
    for slot, new in moved.items():
        a, b = before[slot], after[slot]
        renames[a['path']] = b['path']
        renames[f'bg/{world_map.MAP_IDS[slot][0]}.dat'] = f'bg/{world_map.MAP_IDS[new][0]}.dat'
        for directory in battle_encounters.SCENE_DIRECTORY_PREFIXES:
            old_path, new_path = (battle_encounters.scene_path(row, directory) for row in (a, b))
            renames[old_path] = new_path
            shift = [battle_encounters.custom_scene_resource({'sceneSlot': world_map.MAP_IDS[s][3]}, directory) for s in (slot, new)]
            resources[old_path] = shift
    for path, (old, new) in resources.items():
        pack = files.pack(path)
        ids = pack_ids(pack) if pack is not None and len(pack) else None
        if ids:
            now = [ident + new - old if ident & 0x7FFF in (old, old + 3, old + 6, old + 9) and ident < 0x10000 else ident for ident in ids]
            order = sorted(range(len(now)), key=lambda i: now[i])
            files.put(path, build_pack([pack.entry(i) for i in order], [now[i] for i in order]))
    # Two steps, so that a chain of moves cannot overwrite a file.
    present = [path for path in renames if path in files]
    for number, path in enumerate(present):
        files.move(path, f'.moving/{number}')
    for number, path in enumerate(present):
        stem, new = path.rsplit('/', 1)[-1][:-4], renames[path].rsplit('/', 1)[-1][:-4]
        member = files.contents[f'.moving/{number}'][1]
        files.move(f'.moving/{number}', renames[path], member.replace(stem, new) if member else None)
    backdrops = editor.get('mapBackdrops')
    if isinstance(backdrops, dict):
        maps = {world_map.MAP_IDS[slot][0]: world_map.MAP_IDS[new][0] for slot, new in moved.items()}
        editor['mapBackdrops'] = {maps.get(name, name): value for name, value in backdrops.items()}
    saved = editor.get(integrated_content.KEY)
    if isinstance(saved, dict):
        editor[integrated_content.KEY] = {path: event_details(path, tables, numbers) for path, tables in saved.items()}


def event_details(path, tables, numbers):
    """Hand-made details of the generated map records, kept by record number."""
    keys = {(BATTLE, '17'): 'stage', (SYSTEM, '2'): 'node', (SYSTEM, '3'): 'road', (WORLD, '23'): 'node', (WORLD, '24'): 'road'}
    nodes = {(SYSTEM, '2'): (5,), (SYSTEM, '3'): (1, 2), (SYSTEM, '4'): (0, 1, 2), (WORLD, '24'): (0, 2)}
    out = {}
    for entry, records in tables.items():
        moves = numbers.get(keys.get((path, entry)), {})
        places = nodes.get((path, entry), ())
        changed = {}
        for number, (a, b) in records.items():
            pair = []
            for text in (a, b):
                row = bytearray.fromhex(text)
                for at in places:
                    if at < len(row):
                        row[at] = numbers['node'].get(row[at], row[at])
                pair.append(bytes(row).hex())
            changed[str(moves.get(int(number), int(number))) if number.isdecimal() else number] = pair
        out[entry] = changed
    return out
