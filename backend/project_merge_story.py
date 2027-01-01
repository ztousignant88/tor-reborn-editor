"""Two projects' changes to the story, side by side.

A chapter file lists the story's steps, the rules that start them, their tasks and the spoken lines;
a scene file holds the scripts, the cast and the pictures of one place in the story. The editor adds
to all of them at once: a line, a guest who falls, a survivor who joins. Both projects take the next
free numbers of the chapter, so before the files are put together the added project's new pieces get
numbers nobody uses (`prepare`). Then everything new of both is kept (`Story.merge`).

Only where both change the same moment of the same battle or scene does somebody have to choose.
"""
from collections import defaultdict
import re
import struct

from .battle_encounters import CHAPTERS
from .project_merge_files import Pakd, Xlce, build_pack, pack_ids, put16, replaced, table_with, rows_of, u16
from .project_merge_numbers import Unsafe

CHAPTER = re.compile(r'event/chapter/chapter_(\w+)\.dat', re.I)
SCENE = re.compile(r'event/scene/(\w+)_ST_(\d+)\.dat', re.I)
STEP = 44
INDEX = 0x8000                       # the resource list of a script part
FLAGS = range(1, 30)                 # "already played" marks of one battle
JOINS = {1, 2, 3, 13}                # steps that add somebody: file number and character follow
NEXT, TRANSITION, TASK = 10, 0x24, 8
SCENE_NUMBERS = 0x8000
# Numbers below these belong to World Map Events (authoredSceneFloor in chapter.js).
FLOOR = {'C1': 240, 'C2A': 3296, 'C2B': 6176, 'C3A': 9312, 'C3B': 12224, 'C3C': 15280, 'C4': 22000, 'EP': 24176, 'DLC': 27264}

RULE_ARGS = {
    0: '', 1: 'HB', 2: 'HB', 3: 'BB', 4: 'B', 5: 'HH', 6: 'B', 7: 'B', 8: 'B', 9: 'B', 10: 'B', 11: 'B', 12: 'B', 13: 'B', 14: 'B',
    15: 'HB', 16: 'BB', 17: 'HB', 18: 'H', 19: 'B', 20: 'H', 21: 'HH', 22: 'H', 23: 'B', 24: '', 25: 'B', 26: 'B', 27: 'HB', 28: 'B',
    29: 'BB', 30: '', 31: 'BBB', 32: 'H', 33: 'B', 34: 'B', 35: 'H', 36: 'H', 37: 'B', 38: 'B', 39: 'HB', 40: 'HB',
    0x30: 'HBB', 0x31: 'HBB', 0x32: 'BB', 0x33: 'BH', 0x34: 'BB', 0x35: 'BBH', 0x36: 'BBH', 0x37: 'HH', 0x38: 'BBH', 0x39: 'BBH',
    0x3A: 'BBH', 0x3B: 'BBBH', 0x3C: 'HH', 0x3D: 'BBH', 0x3E: 'BH', 0x3F: 'BB', 0x40: 'BB', 0x41: 'BB', 0x42: 'BBH', 0x43: 'BBH',
    0x44: 'HBB', 0x45: 'HBB', 0x46: 'BB', 0x47: 'BBB', 0x48: 'BBB', 0x49: 'BBH', 0x4A: 'BBH', 0x4B: 'BH', 0x4C: 'BH', 0x4D: 'BB',
    0x4E: 'BH', 0x4F: 'BB', 0x50: 'BH', 0x51: 'BH', 0x52: 'BB', 0x53: 'BH', 0x54: 'BB', 0x55: 'HBB', 0x56: 'BB',
    **{op: 'B' for op in range(0x60, 0x72)}}
CHARACTER_ARG = {0x33: 1, 0x35: 2, 0x36: 2, 0x37: 1, 0x38: 2, 0x39: 2, 0x3A: 2, 0x3C: 1}
TASK_SIZES = [0, 3, 3, 2, 1, 4, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 2, 3, 2, 1, 2, 4, 2, 1, 0, 1, 1, 3, 1, 2, 0, 3, 2, 1, 1, 2, 2, 1, 1, 3, 3,
              0, 0, 0, 0, 0, 0, 0]
LOCAL_FLAG, GIVE_ITEM = 2, 0x14

# Script commands: where the character and the line stand among their arguments.
SPEAK = {**{n: 2 for n in range(27, 39)}, **{n: 3 for n in range(288, 300)}}
NOTICE = 268
ACTOR = {47: 2, 48: 2, 64: 2, 65: 2, 66: 2, 67: 1, 73: 1, 79: 1, 81: 3, 83: 3, 85: 2, 94: 2, 95: 4, 96: 4, 97: 4, 98: 3, 99: 3, 100: 3,
         101: 3, 102: 4, 103: 3, 104: 3, 105: 1, 130: 1, 135: 2, 136: 1, 137: 1, 138: 1, 139: 1, 140: 3, 141: 3, 142: 4, 143: 4, 153: 1,
         154: 1, 155: 1, 156: 1, 159: 3, 163: 3, 167: 2, 169: 3, 170: 4, 171: 3, 172: 3, 173: 2, 175: 1, 178: 1, 210: 2, 212: 2, 220: 1,
         224: 1, 258: 4, 259: 4}
# Keys with a meaning: what the numbers after the battle or scene stand for.
EVENT_KEY = re.compile(r'(SCENARIO_[^_]+_)(RETREAT|GUEST_DEATH|RECRUIT)_(\d+)_(\d+)_(\d+)(?:_(\d+))?_TEXT')
LINE_KEY = re.compile(r'(SCENARIO_[^_]+_)(\d+)_(\d+)_(\d+)_TEXT')


class Clash(Exception):
    """Both projects change the same moment."""


def rule_commands(raw):
    out, at = [], 2
    while True:
        op = u16(raw, at)
        if op == 0xFFFF:
            return out
        if op not in RULE_ARGS:
            raise ValueError(f'Unknown story rule {op}')
        at += 2
        args = []
        for kind in RULE_ARGS[op]:
            args.append((at, 2 if kind == 'H' else 1, u16(raw, at) if kind == 'H' else raw[at]))
            at += 2 if kind == 'H' else 1
        out.append((op, args))


def task_commands(raw):
    out, at = [], 0
    while True:
        op = u16(raw, at)
        if op == 0xFFFF:
            return out
        if op >= len(TASK_SIZES):
            raise ValueError(f'Unknown story task {op}')
        end = at + 2 + TASK_SIZES[op]
        out.append(raw[at:end])
        at = end


def task_of(commands):
    return b''.join(commands) + b'\xff\xff'


def aligned(data, size):
    return data + bytes(-len(data) % size)


class Lines:
    """A table of spoken lines: number -> its rows (speaker, pages, unused, text key, extra)."""

    def __init__(self, data):
        table = Xlce(data)
        if table.row_size != 24:
            raise ValueError('Unknown layout of the spoken lines')
        self.head = data[:table.header]
        self.lines, self.order = {}, []
        for row in rows_of(table):
            number, speaker, pages, pad, key, extra = struct.unpack('<4H2Q', row)
            if number not in self.lines:
                self.lines[number] = []
                self.order.append(number)
            self.lines[number].append((speaker, pages, pad, data[key:data.index(0, key)], extra))

    def set(self, number, rows):
        if number not in self.lines:
            self.order.append(number)
        self.lines[number] = rows

    def drop(self, number):
        if self.lines.pop(number, None) is not None:
            self.order.remove(number)

    def build(self):
        rows = [(number, *row) for number in self.order for row in self.lines[number]]
        head = bytearray(self.head)
        struct.pack_into('<I', head, 4, len(rows))
        table, keys, at = bytearray(), bytearray(), len(head) + 24 * len(rows)
        for number, speaker, pages, pad, key, extra in rows:
            table += struct.pack('<4H2Q', number, speaker, pages, pad, at + len(keys), extra)
            keys += key + b'\0'
        return aligned(bytes(head) + table + keys + b'\0', 16)


class Chapter:
    def __init__(self, content):
        self.pack = Pakd(content)
        self.ids = pack_ids(self.pack)
        entries = {ident: self.pack.entry(i) for i, ident in enumerate(self.ids)}
        steps, rules, tasks = entries[1], entries[2], entries[3]
        if steps[:4] != b'PGRS' or rules[:4] != b'INVK' or tasks[:4] != b'TASK':
            raise ValueError('Unknown chapter layout')
        self.step_head = steps[:6]
        self.steps = [bytes(steps[8 + STEP * i:8 + STEP * (i + 1)]) for i in range(u16(steps, 6))]
        self.rule_head, self.groups = rules[:8], []
        for index in range(u16(rules, 4)):
            at = struct.unpack_from('<I', rules, 8 + 4 * index)[0]
            count, at, group = u16(rules, at), at + 2, []
            for _ in range(count):
                size = 2
                while u16(rules, at + size) != 0xFFFF:
                    op = u16(rules, at + size)
                    if op not in RULE_ARGS:
                        raise ValueError(f'Unknown story rule {op}')
                    size += 2 + sum(2 if kind == 'H' else 1 for kind in RULE_ARGS[op])
                group.append((u16(rules, at), bytes(rules[at:at + size + 2])))
                at += size + 2
            self.groups.append(group)
        self.task_head = tasks[:8]
        count = u16(tasks, 4)
        table = (8 + 2 * count + 3) & ~3
        self.tasks = {}
        for index in range(count):
            at = struct.unpack_from('<I', tasks, table + 4 * index)[0]
            end = at
            while u16(tasks, end) != 0xFFFF:
                end += 2 + TASK_SIZES[u16(tasks, end)]
            self.tasks[u16(tasks, 8 + 2 * index)] = bytes(tasks[at:end + 2])
        self.lines = Lines(entries[6])
        self.more = Lines(entries[7]) if entries.get(7, b'')[:4] == b'xlce' else None

    def build(self):
        out = {1: aligned(self.step_head + struct.pack('<H', len(self.steps)) + b''.join(self.steps) + b'\0', 16)}
        rules = bytearray(self.rule_head + bytes(4 * len(self.groups)))
        for index, group in enumerate(self.groups):
            struct.pack_into('<I', rules, 8 + 4 * index, len(rules))
            rules += aligned(struct.pack('<H', len(group)) + b''.join(raw for _, raw in group), 4)
        out[2] = bytes(rules)
        numbers = sorted(self.tasks)
        table = (8 + 2 * len(numbers) + 3) & ~3
        head = bytearray(self.task_head + bytes(table - 8 + 4 * len(numbers)))
        struct.pack_into('<H', head, 4, len(numbers))
        body, start = bytearray(), len(head)
        for index, number in enumerate(numbers):
            struct.pack_into('<H', head, 8 + 2 * index, number)
            struct.pack_into('<I', head, table + 4 * index, start + len(body))
            body += aligned(self.tasks[number], 4)
        out[3] = bytes(head + body)
        out[6] = self.lines.build()
        if self.more:
            out[7] = self.more.build()
        entries = [aligned(out.get(ident, self.pack.entry(i)), 16) for i, ident in enumerate(self.ids)]
        return build_pack(entries, self.ids)

    # ---- questions about the chapter
    def scenes(self):
        out = defaultdict(list)
        for row in self.steps:
            out[u16(row, 4)].append(row)
        return out

    def rules(self):
        """number -> [(group, raw)]"""
        out = defaultdict(list)
        for group, rules in enumerate(self.groups):
            for number, raw in rules:
                out[number].append((group, raw))
        return out

    def numbers(self):
        """Every scene and rule number in use."""
        return {u16(row, at) for row in self.steps for at in (4, 6, NEXT)} | {number for group in self.groups for number, _ in group}

    def stage_of_rules(self):
        out = defaultdict(set)
        for row in self.steps:
            for number in rule_fields(row):
                out[number].add(u16(row, 0))
        return out


def rule_fields(row):
    """The rules a step names: the one that starts it, and the one that picks this branch."""
    return [n for n in (u16(row, 6), u16(row, 0x1A) if row[0x19] == 4 else 0) if n]


def flags_of(raw):
    return {args[0][2] for op, args in rule_commands(raw) if op == 0x31}


def task_flags(raw):
    return {u16(command, 2) for command in task_commands(raw) if u16(command, 0) == LOCAL_FLAG}


# ---- scene scripts ----------------------------------------------------------------------------------------
def script_part(data):
    return len(data) >= 0x64 and struct.unpack_from('<I', data)[0] & 0xFFFF0000 == 0x80000000


def script_edit(data, lines, people):
    """Other numbers for lines and characters in the commands of a script part."""
    out = bytearray(data)
    heads, ints = struct.unpack_from('<I', data, 0x18)[0], struct.unpack_from('<I', data, 0x20)[0]
    for index in range(struct.unpack_from('<i', data, heads)[0]):
        at, count = struct.unpack_from('<Ii', data, heads + 4 + 48 * index + 8)
        pushed = []
        for _ in range(count):
            op = data[at]
            value = struct.unpack_from('<h', data, at + 1)[0] if 72 <= op <= 99 else None
            if op == 79:
                pushed.append((at, value))
            elif op == 78:
                pushed.append((at, struct.unpack_from('<i', data, ints + 4 + 4 * value)[0]))
            elif op in (88, 93):
                changes = []
                if value in SPEAK and len(pushed) >= SPEAK[value]:
                    who, line = pushed[-SPEAK[value]:][:2]
                    changes = [(who, people), (line, lines)]
                elif value == NOTICE and pushed:
                    changes = [(pushed[-1], lines)]
                elif value in ACTOR and len(pushed) >= ACTOR[value]:
                    changes = [(pushed[-ACTOR[value]], people)]
                for push, moves in changes:
                    if push and push[1] in moves:
                        out[push[0]] = 79
                        struct.pack_into('<h', out, push[0] + 1, moves[push[1]])
                pushed = []
            elif 62 <= op <= 65 or op in (72, 80):
                pushed.append(None)
            else:
                pushed = [None] * 8 if op not in (45,) else []      # something is computed here
            at += 3 if 72 <= op <= 99 else 1
    return bytes(out)


# ---- the added project's new pieces get numbers of their own ----------------------------------------------
class Story:
    """One chapter of both projects and the scene files that belong to it."""

    def __init__(self, path, numbers):
        self.path, self.n = path, numbers
        self.prefix = 'C' + CHAPTER.fullmatch(path)[1].upper()
        self.prefix = {'CEP': 'EP', 'CDLC': 'DLC'}.get(self.prefix, self.prefix)
        self.base = Chapter(numbers.common(path))
        self.mine = Chapter(numbers.get(numbers.other, path))
        self.new = Chapter(numbers.files.content(path)) if path in numbers.files else Chapter(numbers.common(path))
        self.moved = {}                # scene and rule numbers of the added project
        self.line_moves = {}

    def scene_files(self, files):
        for path in list(files.rows):
            match = SCENE.fullmatch(path)
            if match and match[1].upper() == self.prefix:
                yield path, int(match[2])

    # ---- prepare
    def prepare(self):
        self.references()
        self.flags()
        self.tasks()
        self.speech()
        self.scripts(self.line_moves, self.n.moves['name'])
        self.parts()
        self.store()

    def fresh(self, row):
        return row not in self.base_steps

    @property
    def base_steps(self):
        if not hasattr(self, '_base_steps'):
            self._base_steps = set(self.base.steps)
        return self._base_steps

    def key(self, rows, index, new):
        speaker, pages, pad, key, extra = rows[index]
        self.n.rename_text(key.decode(), new)
        rows[index] = (speaker, pages, pad, new.encode(), extra)

    def references(self):
        """Characters, items and battle files with new numbers, where the story names them."""
        n = self.n
        if not any(n.moves[kind] for kind in ('sheet', 'name', 'item', 'equipment', 'roster')):
            return
        sheets, people = n.moves['sheet'], n.moves['name']
        known = {(group, raw) for group, rules in enumerate(self.base.groups) for _, raw in rules}
        for group, rules in enumerate(self.new.groups):
            for index, (number, raw) in enumerate(rules):
                if (group, raw) in known:
                    continue
                commands, out = rule_commands(raw), bytearray(raw)
                for op, args in commands:
                    if op in CHARACTER_ARG:
                        at, _, value = args[CHARACTER_ARG[op]]
                        if value in sheets:
                            put16(out, at, sheets[value])
                        elif op == 0x3C and len(commands) == 2 and value in people:
                            put16(out, at, people[value])
                rules[index] = (number, bytes(out))
        for number, raw in self.new.tasks.items():
            if raw == self.base.tasks.get(number):
                continue
            commands = [bytearray(command) for command in task_commands(raw)]
            for command in commands:
                if u16(command, 0) == GIVE_ITEM:
                    put16(command, 2, n.now('thing', u16(command, 2)))
            self.new.tasks[number] = task_of(commands)
        steps = []
        for row in self.new.steps:
            if self.fresh(row) and row[0x1F] in JOINS:
                row = bytearray(row)
                put16(row, 0x20, n.now('roster', u16(row, 0x20)))
                if row[0x1F] != 3:
                    put16(row, 0x22, people.get(u16(row, 0x22), sheets.get(u16(row, 0x22), u16(row, 0x22))))
                row = bytes(row)
            steps.append(row)
        self.new.steps = steps
        for number, rows in self.new.lines.lines.items():
            if rows == self.base.lines.lines.get(number):
                continue
            for i, row in enumerate(rows):
                rows[i] = row = (people.get(row[0], row[0]), *row[1:])
                match = EVENT_KEY.fullmatch(row[3].decode())
                if match:
                    name, sheet = int(match[5]), match[6] and int(match[6])
                    new = f'{match[1]}{match[2]}_{match[3]}_{match[4]}_{people.get(name, name)}'
                    new += f'_{sheets.get(sheet, sheet)}_TEXT' if sheet else '_TEXT'
                    if new != match[0]:
                        self.key(rows, i, new)

    def flags(self):
        """One battle has 29 marks for moments that already happened; both projects start with the first."""
        base_rules, base_stages = self.base.rules(), self.base.stage_of_rules()

        def used(chapter):
            out, stages = defaultdict(lambda: defaultdict(set)), chapter.stage_of_rules()
            for number, rules in chapter.rules().items():
                for group, raw in rules:
                    for flag in flags_of(raw):
                        for stage in stages.get(number, ()):
                            out[stage][flag].add((group, raw[2:]))
            for row in chapter.steps:
                for at in (TASK, 12):
                    for flag in task_flags(chapter.tasks[u16(row, at)]) if u16(row, at) in chapter.tasks else ():
                        out[u16(row, 0)][flag].add(('task',))
            return out
        base, mine, new = used(self.base), used(self.mine), used(self.new)
        for stage in new:
            taken = {*base[stage], *mine[stage], *new[stage]}
            moves = {}
            for flag, rules in new[stage].items():
                ours = mine[stage].get(flag)
                if flag >= 30 or flag in base[stage] or not ours or {r for r in rules if r != ('task',)} <= ours:
                    continue
                target = next((f for f in FLAGS if f not in taken), None)
                if target is None:
                    raise Unsafe(f'One battle of {self.prefix} has more moments of its own than the game can remember.')
                taken.add(target)
                moves[flag] = target
            if moves:
                self.move_flags(stage, moves, base_rules, base_stages)

    def move_flags(self, stage, moves, base_rules, base_stages):
        steps, copies = [], {}
        numbers = set()
        for row in self.new.steps:
            if u16(row, 0) == stage:
                numbers.update(n for n in rule_fields(row) if n not in base_rules)
                row = bytearray(row)
                for at in (TASK, 12):
                    number = u16(row, at)
                    raw = self.new.tasks.get(number)
                    if not raw or not task_flags(raw) & set(moves):
                        continue
                    if number not in copies:
                        commands = [bytearray(command) for command in task_commands(raw)]
                        for command in commands:
                            if u16(command, 0) == LOCAL_FLAG:
                                put16(command, 2, moves.get(u16(command, 2), u16(command, 2)))
                        copies[number] = max([0, *self.new.tasks, *self.mine.tasks, *self.base.tasks]) + 1
                        self.new.tasks[copies[number]] = task_of(commands)
                    put16(row, at, copies[number])
                row = bytes(row)
            steps.append(row)
        self.new.steps = steps
        for rules in self.new.groups:
            for index, (number, raw) in enumerate(rules):
                if number in numbers:
                    out = bytearray(raw)
                    for op, args in rule_commands(raw):
                        if op == 0x31 and args[0][2] in moves:
                            put16(out, args[0][0], moves[args[0][2]])
                    rules[index] = (number, bytes(out))
        self.drop_unused_tasks(copies)

    def drop_unused_tasks(self, numbers):
        used = {u16(row, at) for row in self.new.steps for at in (TASK, 12)}
        for number in numbers:
            if number not in used and number not in self.base.tasks:
                self.new.tasks.pop(number, None)

    def tasks(self):
        moves, taken = {}, {0, *self.base.tasks, *self.mine.tasks, *self.new.tasks}
        for number, raw in list(self.new.tasks.items()):
            if number in self.base.tasks or self.mine.tasks.get(number) in (None, raw):
                continue
            moves[number] = max(taken) + 1
            taken.add(moves[number])
        if moves:
            self.new.tasks = {moves.get(number, number): raw for number, raw in self.new.tasks.items()}
            self.new.steps = [self.moved_step(row, {TASK: moves, 12: moves}) for row in self.new.steps]

    @staticmethod
    def moved_step(row, fields):
        out = bytearray(row)
        for at, moves in fields.items():
            put16(out, at, moves.get(u16(row, at), u16(row, at)))
        return bytes(out)

    def speech(self):
        """New lines: their numbers, and the names of their texts."""
        n = self.n
        base, mine, new = n.texts(None), n.texts(n.other), n.texts(n.side)
        old_name = {b: a for a, b in n.text_moves.items() if b}
        old = {**(self.base.more.lines if self.base.more else {}), **self.base.lines.lines}
        ours = self.mine.lines.lines
        taken = {0, *old, *ours, *self.new.lines.lines, *(self.mine.more.lines if self.mine.more else ())}
        free = max(taken) + 1
        for number in list(self.new.lines.order):
            rows = self.new.lines.lines[number]
            if rows == self.base.lines.lines.get(number):
                continue
            fresh = {row[3] for row in self.base.lines.lines.get(number, ())}
            for index, row in enumerate(rows):
                key = row[3].decode()
                if row[3] in fresh or key in base or key not in mine or mine[key] == new.get(old_name.get(key, key)):
                    continue
                match = LINE_KEY.fullmatch(key)
                if not match:
                    continue                      # the same moment in both projects: somebody has to choose
                count = int(match[3])
                while True:
                    count += 1
                    candidate = f'{match[1]}{match[2]}_{count:03d}_{match[4]}_TEXT'
                    if not any(candidate in t for t in (base, mine, new)) and candidate not in old_name:
                        break
                self.key(rows, index, candidate)
                old_name[candidate] = old_name.pop(key, key)
            if number in self.base.lines.lines or number not in ours:
                continue
            if ours[number] == rows and all(mine.get(r[3].decode()) == new.get(old_name.get(r[3].decode(), r[3].decode())) for r in rows):
                continue
            self.line_moves[number] = free
            free += 1
        if free > 0x7FFF:
            raise Unsafe(f'{self.prefix} has no room for more lines.')
        if self.line_moves:
            lines = self.new.lines
            lines.lines = {self.line_moves.get(number, number): rows for number, rows in lines.lines.items()}
            lines.order = [self.line_moves.get(number, number) for number in lines.order]

    def scripts(self, lines, people):
        if not lines and not people:
            return
        for path, _ in self.scene_files(self.n.files):
            pack, before = self.n.files.pack(path), scene_entries(self.n.common(path))
            changes = {}
            for index, ident in enumerate(pack_ids(pack) or ()):
                data = pack.entry(index)
                if script_part(data) and data != before.get(ident):
                    changes[index] = script_edit(data, lines, people)
            self.n.files.put_entries(path, changes)

    def parts(self):
        """Scene and rule numbers. The same number stands for the step, its rule and its script."""
        base_numbers = self.base.numbers()
        mine, new = ((c.scenes(), c.rules()) for c in (self.mine, self.new))
        fresh = sorted({n for n in (*new[0], *new[1]) if n not in base_numbers})
        ours = self.mine.numbers()
        taken = base_numbers | ours | self.new.numbers()
        following = max(max(taken, default=0) + 1, FLOOR.get(self.prefix, 1))

        def told(chapter, data, number, files):
            """All there is about one number, to see whether both projects mean the same moment."""
            steps, rules = data
            rows = [(row, chapter.tasks.get(u16(row, TASK)), chapter.tasks.get(u16(row, 12))) for row in steps.get(number, ())]
            script = [scene_entries(files(self.scene_path(u16(row, 0)))).get(number) for row, _, _ in rows]
            return rows, rules.get(number), script
        theirs = self.n
        for number in fresh:
            if number not in ours:
                continue
            if told(self.mine, mine, number, lambda p: theirs.get(theirs.other, p)) == \
                    told(self.new, new, number, lambda p: theirs.get(theirs.side, p)):
                continue
            self.moved[number] = following
            following += 1
        if following >= SCENE_NUMBERS:
            raise Unsafe(f'{self.prefix} has no room for more scenes.')
        if not self.moved:
            return
        moves = self.moved
        steps = []
        for row in self.new.steps:
            fields = {4: moves, 6: moves, NEXT: moves}
            if row[0x19] == 4:
                fields[0x1A] = moves
            steps.append(self.moved_step(row, fields))
        self.new.steps = steps
        self.new.groups = [[(moves.get(number, number), struct.pack('<H', moves.get(number, number)) + raw[2:])
                            for number, raw in rules] for rules in self.new.groups]
        for number, rows in self.new.lines.lines.items():
            if number in self.base.lines.lines:
                continue
            for index, row in enumerate(rows):
                match = EVENT_KEY.fullmatch(row[3].decode())
                if match and match[2] == 'RECRUIT' and int(match[4]) in moves:
                    self.key(rows, index, f'{match[1]}RECRUIT_{match[3]}_{moves[int(match[4])]}_{match[5]}_TEXT')
        for path, _ in self.scene_files(self.n.files):
            pack = self.n.files.pack(path)
            ids = pack_ids(pack) or []
            now = [moves.get(i, i) if i < INDEX else moves.get(i - INDEX, i - INDEX) + INDEX if i < 2 * INDEX and i - INDEX in moves
                   and i - INDEX in ids else i for i in ids]
            if now != ids:
                order = sorted(range(len(now)), key=lambda i: now[i])
                self.n.files.put(path, build_pack([pack.entry(i) for i in order], [now[i] for i in order]))

    def scene_path(self, stage):
        name = f'event/scene/{self.prefix}_ST_{stage:03d}.dat'.casefold()
        if not hasattr(self, '_paths'):
            self._paths = {path.casefold(): path for path in (*self.n.theirs.rows, *self.n.files.rows)}
        return self._paths.get(name, name)

    def store(self):
        if self.path in self.n.files:
            content = self.new.build()
            if Chapter(self.n.files.content(self.path)).build() != content:
                self.n.files.put(self.path, content)


def chapters(numbers):
    """The chapters the added project changes something in."""
    out = []
    files = set(numbers.files.rows)
    for suffix in CHAPTERS:
        path = f'event/chapter/chapter_{suffix}.dat'
        prefix = 'C' + suffix.upper() if suffix[0].isdigit() else suffix.upper()
        if path in files or any((match := SCENE.fullmatch(name)) and match[1].upper() == prefix for name in files):
            if numbers.common(path) is None:
                raise Unsafe(f'The game’s own {path} is not on this computer any more. Verify the game files in Steam first.')
            out.append(Story(path, numbers))
    return out


def scene_entries(content):
    if content is None or content[:4] != b'pakd' or len(content) < 32:
        return {}
    pack = Pakd(content)
    ids = pack_ids(pack)
    return {ident: pack.entry(i) for i, ident in enumerate(ids)} if ids else {}


# ---- putting both together --------------------------------------------------------------------------------------
class Together:
    """The merged chapter. `ask(stage, reason)` answers 'current' or 'incoming' for a scene both changed."""

    def __init__(self, prefix, base, mine, new, scenes, crowded, ask, choose):
        self.prefix, self.ask, self.choose = prefix, ask, choose
        self.base, self.mine, self.new = (Chapter(content) for content in (base, mine, new))
        self.scenes = scenes              # stage -> (base, mine, new) contents of its scene file
        self.crowded = crowded            # stages whose battle got other units in both: scene and units stay together
        self.lost = {}                    # stage -> the side whose version of it is left out
        self.merged = {}                  # stage -> its merged scene file
        self.links, self.extra_tasks = {}, {}

    def run(self):
        for stage in self.shared_stages():
            steps, links, extra = self.new.steps, dict(self.links), dict(self.extra_tasks)
            try:
                if stage in self.crowded:
                    raise Clash('Both projects add units to this battle. Its units and its scene stay together.')
                if stage in self.scenes:
                    self.merged[stage] = self.scene(stage)
                self.check(stage)
            except (Clash, ValueError) as reason:
                self.new.steps, self.links, self.extra_tasks = steps, links, extra
                self.merged.pop(stage, None)
                keep = self.ask(stage, str(reason) if isinstance(reason, Clash) else 'Both projects change this scene.')
                self.lost[stage] = 'incoming' if keep == 'current' else 'current'
                self.undo(self.new if keep == 'current' else self.mine, stage)
        out = self.mine
        out.steps = self.steps()
        out.groups = [self.rules(index) for index in range(len(self.base.groups))]
        out.tasks = self.all_tasks()
        self.speech(out)
        return out.build()

    def changed(self, chapter, stage):
        before = [row for row in self.base.steps if u16(row, 0) == stage]
        after = [row for row in chapter.steps if u16(row, 0) == stage]
        if before != after:
            return True
        rules, old = chapter.rules(), self.base.rules()
        return any(rules.get(n) != old.get(n) for row in after for n in rule_fields(row)) or any(
            chapter.tasks.get(u16(row, at)) != self.base.tasks.get(u16(row, at)) for row in after for at in (TASK, 12))

    def shared_stages(self):
        stages = {u16(row, 0) for chapter in (self.mine, self.new) for row in chapter.steps}
        return sorted({stage for stage in stages if self.changed(self.mine, stage) and self.changed(self.new, stage)} | self.scenes.keys() | self.crowded)

    def events(self, chapter, stage):
        """Moments with a meaning: who retreats, falls, joins."""
        out = {}
        for number, rows in chapter.lines.lines.items():
            match = EVENT_KEY.fullmatch(rows[0][3].decode())
            if number not in self.base.lines.lines and match and int(match[3]) == stage:
                who = match[6] or match[5]
                out[match[2], int(match[5]), who] = rows
        return out

    def joins(self, chapter, stage):
        known = set(self.base.steps)
        return {(row[0x1F], u16(row, 0x20), u16(row, 0x22)): row for row in chapter.steps
                if u16(row, 0) == stage and row not in known and row[0x1F] in (1, 2, 13)}

    def check(self, stage):
        both = self.events(self.mine, stage).keys() & self.events(self.new, stage).keys()
        mine, new = self.events(self.mine, stage), self.events(self.new, stage)
        words = {'RETREAT': 'the same unit retreat', 'GUEST_DEATH': 'the same guest speak when they fall', 'RECRUIT': 'the same unit join'}
        for event in both:
            if mine[event] != new[event]:
                raise Clash(f'Both projects let {words[event[0]]} here.')
        ours, theirs = self.joins(self.mine, stage), self.joins(self.new, stage)
        for join in ours.keys() & theirs.keys():
            if ours[join] != theirs[join]:
                raise Clash('Both projects let the same unit join here.')
        base, l, r = (chapter.scenes() for chapter in (self.base, self.mine, self.new))
        for scene in l.keys() & r.keys():
            if any(u16(row, 0) == stage for row in (*l[scene], *r[scene])):
                self.group(scene, base.get(scene), l[scene], r[scene])
        l, r, old = self.mine.rules(), self.new.rules(), self.base.rules()
        numbers = {n for chapter in (self.mine, self.new) for row in chapter.steps if u16(row, 0) == stage for n in rule_fields(row)}
        for number in numbers:
            if l.get(number) != r.get(number) and l.get(number) != old.get(number) and r.get(number) != old.get(number):
                raise Clash('Both projects change when the same moment happens.')
        for chapter in (self.new,):
            for row in chapter.steps:
                if u16(row, 0) == stage:
                    for at in (TASK, 12):
                        self.task(u16(row, at))

    def group(self, scene, base, mine, new):
        """The rows of one scene number, from three versions."""
        if mine == new or new == base:
            return mine
        if mine == base:
            return new
        if base is None or not len(base) == len(mine) == len(new):
            raise Clash('Both projects change how the story goes on from the same moment.')
        return [self.step(*rows) for rows in zip(base, mine, new)]

    def step(self, base, mine, new):
        if mine == new or new == base:
            return mine
        if mine == base:
            return new
        out = bytearray(mine)
        both_go_on = u16(mine, NEXT) != u16(base, NEXT) and u16(new, NEXT) != u16(base, NEXT) and u16(mine, NEXT) != u16(new, NEXT)
        for at in (*range(0, 0x16, 2), 0x1A, 0x20, 0x22):
            a, b, c = (u16(row, at) for row in (base, mine, new))
            if c == a or b == c:
                continue
            if b == a:
                put16(out, at, c)
            elif at == NEXT and both_go_on:
                self.tail(base, mine, new)
            elif at == TASK and a == 0:
                put16(out, at, self.joint_task(b, c))
            else:
                raise Clash('Both projects change the same step of the story.')
        for at in (0x16, 0x17, 0x18, 0x19, 0x1C, 0x1D, 0x1E, 0x1F, *range(0x24, STEP)):
            if new[at] != base[at] and new[at] != mine[at]:
                if mine[at] != base[at]:
                    raise Clash('Both projects change the same step of the story.')
                out[at] = new[at]
        return bytes(out)

    def tail(self, base, mine, new):
        """Both let something follow the same step: the added project's steps come after the others."""
        known, goal = {u16(row, 4) for row in self.base.steps}, u16(base, NEXT)
        rows, reached, ends = self.mine.scenes(), {u16(mine, NEXT)}, []
        waiting = list(reached)
        while waiting:
            number = waiting.pop()
            if number in known or number not in rows:
                raise Clash('Both projects change how the story goes on from the same moment.')
            for row in rows[number]:
                following = u16(row, NEXT)
                if following == goal:
                    ends.append(row)
                elif following not in reached:
                    reached.add(following)
                    waiting.append(following)
        moved = base[TRANSITION] and not mine[TRANSITION] and not new[TRANSITION]
        if not ends or (base[TRANSITION] and not moved):
            raise Clash('Both projects change how the story goes on from the same moment.')
        for row in ends:
            out = bytearray(row)
            put16(out, NEXT, u16(new, NEXT))
            if moved:
                out[TRANSITION] = 0
            self.links[row] = bytes(out)

    def joint_task(self, mine, new):
        a, b = task_commands(self.mine.tasks[mine]), task_commands(self.new.tasks[new])
        raw = task_of([*a, *(command for command in b if command not in a)])
        if raw == self.mine.tasks[mine]:
            return mine
        for number, known in self.extra_tasks.items():
            if known == raw:
                return number
        number = max([0, *self.base.tasks, *self.mine.tasks, *self.new.tasks, *self.extra_tasks]) + 1
        self.extra_tasks[number] = raw
        return number

    def task(self, number):
        base, mine, new = (chapter.tasks.get(number) for chapter in (self.base, self.mine, self.new))
        if mine == new or new == base:
            return mine
        if mine == base:
            return new
        if base is not None:
            old, a, b = (task_commands(raw) for raw in (base, mine, new))
            if a[:len(old)] == old and b[:len(old)] == old:          # both add something, a reward for example
                return task_of([*a, *b[len(old):]])
        raise Clash('Both projects change what happens at the same moment.')

    def undo(self, chapter, stage):
        """Leave one project's changes to this stage out."""
        gone = [row for row in chapter.steps if u16(row, 0) == stage]
        before = [row for row in self.base.steps if u16(row, 0) == stage]
        rest = [row for row in chapter.steps if u16(row, 0) != stage]
        chapter.steps = sorted([*rest, *before], key=lambda row: u16(row, 4))
        still = {n for row in chapter.steps for n in rule_fields(row)}
        numbers = {n for row in (*gone, *before) for n in rule_fields(row)}
        old = [{number: raw for number, raw in rules} for rules in self.base.groups]
        for index, rules in enumerate(chapter.groups):
            kept = [(number, raw) if number not in numbers else (number, old[index][number])
                    for number, raw in rules if number not in numbers or number in old[index]]
            for number in numbers & old[index].keys():
                if number not in dict(kept):
                    kept.append((number, old[index][number]))
            chapter.groups[index] = [rule for rule in kept if rule[0] in still or rule[0] in old[index]]
        used = {u16(row, at) for row in chapter.steps for at in (TASK, 12)}
        for number in {u16(row, at) for row in (*gone, *before) for at in (TASK, 12)}:
            if number in self.base.tasks:
                chapter.tasks[number] = self.base.tasks[number]
            elif number not in used:
                chapter.tasks.pop(number, None)
        for number in list(chapter.lines.order):
            match = EVENT_KEY.fullmatch(chapter.lines.lines[number][0][3].decode()) or LINE_KEY.fullmatch(chapter.lines.lines[number][0][3].decode())
            if match and number not in self.base.lines.lines and int(match[3 if match.re is EVENT_KEY else 2]) == stage:
                chapter.lines.drop(number)

    def scene(self, stage):
        """The scene file with the additions of both."""
        base, mine, new = self.scenes[stage]
        old, l, r = (scene_entries(content) for content in (base, mine, new))
        copies, steps = {}, list(self.new.steps)
        for ident in l.keys() & r.keys():
            # Units that join from this scene stand in a list; the added project's go behind the others.
            if not 0xD000 < ident < 0xE000 or l[ident] == r[ident] or old.get(ident) in (l[ident], r[ident]):
                continue
            first = rows_of(Xlce(old[ident])) if ident in old else []
            rows, theirs = rows_of(Xlce(l[ident])), rows_of(Xlce(r[ident]))
            if theirs[:len(first)] != first or Xlce(l[ident]).row_size != Xlce(r[ident]).row_size:
                raise Clash('Both projects change the same units of this scene.')
            places = {}
            for index in range(len(first), len(theirs)):
                if theirs[index] not in rows:
                    rows.append(theirs[index])
                places[index + 1] = rows.index(theirs[index]) + 1
            copies[ident] = rows
            for i, row in enumerate(steps):
                if u16(row, 0) == stage and row[0x1F] == 3 and u16(row, 0x20) == ident - 0xD000 and u16(row, 0x22) in places:
                    steps[i] = Story.moved_step(row, {0x22: places})

        def clash(*_):
            raise Clash('Both projects change the same moment of this scene.')
        content = merge_scene(base, mine, new, clash, copies)
        self.new.steps = steps
        return content

    def steps(self):
        base, mine, new = (chapter.scenes() for chapter in (self.base, self.mine, self.new))
        out = {scene: self.group(scene, base.get(scene), rows, new[scene]) if scene in new else
               None if scene in base and rows == base[scene] else rows for scene, rows in mine.items()}
        for scene, rows in new.items():
            if scene not in mine and rows != base.get(scene):
                out[scene] = rows
        links = self.links
        order = [scene for scene in out if out[scene] is not None]
        return [links.get(row, row) for scene in sorted(order) for row in out[scene]]

    def rules(self, index):
        base, mine, new = (dict_of(chapter.groups[index]) for chapter in (self.base, self.mine, self.new))
        merged = [(number, raw) for number, raw in self.mine.groups[index]]
        at = -1
        for number, raws in new.items():
            places = [i for i, (n, _) in enumerate(merged) if n == number]
            if places:
                if mine[number] != raws and base.get(number) not in (mine[number], raws):
                    if self.choose(('Story', f'{self.prefix}, rule {number}'), mine[number], raws,
                                   'Both projects change when the same moment happens.') == 'incoming':
                        mine[number] = base.get(number)
                if mine[number] != raws and mine[number] == base.get(number):
                    merged[places[0]:places[-1] + 1] = [(number, raw) for raw in raws]
                    at = places[0] + len(raws) - 1
                else:
                    at = places[-1]
                continue
            if raws == base.get(number):
                continue                        # the other project took it out
            merged[at + 1:at + 1] = [(number, raw) for raw in raws]
            at += len(raws)
        gone = {number for number in base if number not in new and mine.get(number) == base[number]}
        return [rule for rule in merged if rule[0] not in gone]

    def all_tasks(self):
        out = dict(self.mine.tasks)
        for number in self.new.tasks:
            try:
                raw = self.task(number)
            except Clash as reason:
                keep = self.choose(('Story', f'{self.prefix}, task {number}'), self.mine.tasks.get(number), self.new.tasks[number], str(reason))
                raw = (self.mine if keep == 'current' else self.new).tasks.get(number)
            if raw is not None:
                out[number] = raw
        out.update(self.extra_tasks)
        return out

    def speech(self, out):
        for name in ('lines', 'more'):
            base, mine, new = (getattr(chapter, name) for chapter in (self.base, self.mine, self.new))
            if new is None or mine is None:
                continue
            for number in new.order:
                old, a, b = base.lines.get(number), mine.lines.get(number), new.lines[number]
                if b == a or b == old:
                    continue
                if a is None or a == old:
                    mine.set(number, b)
                else:
                    if self.choose(('Story', f'{self.prefix}, line {number}'), a, b, 'Both projects change the pages of this line.') == 'incoming':
                        mine.set(number, b)


def dict_of(rules):
    out = {}
    for number, raw in rules:
        out.setdefault(number, []).append(raw)
    return out


def merge_scene(base, mine, new, choose, copies=None):
    """One scene file from three versions. choose(part, base, mine, new) settles what both changed."""
    old, l, r = (scene_entries(content) for content in (base, mine, new))
    out = {}
    for ident in sorted({*l, *r}):
        a, b, c = old.get(ident), l.get(ident), r.get(ident)
        if copies and ident in copies:
            template = Xlce(b)
            out[ident] = table_with(template, copies[ident])
        elif b == c or c == a:
            out[ident] = b
        elif b == a:
            out[ident] = c
        elif b is None or c is None:
            out[ident] = b or c                                    # one side took out what the other changed
        elif all(data and data[:4] == b'xlce' and Xlce(data).row_size == 12 for data in (b, c)) and (a is None or a[:4] == b'xlce'):
            out[ident] = merge_cast(a, b, c, lambda row, *rows: choose('cast', *rows))
        elif INDEX < ident < 2 * INDEX and ident - INDEX in l and script_part(l[ident - INDEX]):
            continue                                                # goes with its script
        else:
            out[ident] = choose(ident, a, b, c)
    for ident in sorted({*l, *r}):
        if ident not in out and INDEX < ident < 2 * INDEX and ident - INDEX in out:
            out[ident] = (l if out[ident - INDEX] == l.get(ident - INDEX) else r).get(ident) or l.get(ident) or r.get(ident)
    ids = [ident for ident in sorted(out) if out[ident] is not None]
    return build_pack([out[ident] for ident in ids], ids)


def merge_cast(base, mine, new, choose):
    """Who appears: the scene's own rows one by one, then the people either project adds."""
    old, l, r = (rows_of(Xlce(data)) if data else [] for data in (base, mine, new))
    rows = list(l)
    for index, row in enumerate(r):
        before = old[index] if index < len(old) else None
        if index < len(old):
            if index < len(l) and row not in (before, l[index]):
                rows[index] = row if l[index] == before else choose(index, before, l[index], row)
        elif row not in rows and not any(other[:2] == row[:2] for other in l[len(old):]):
            if not u16(row, 0) or u16(row, 0) == 255:
                raise ValueError('An added cast member has no character number')
            rows.append(row)
    return table_with(Xlce(mine), rows)
