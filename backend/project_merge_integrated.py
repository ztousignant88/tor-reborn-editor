"""The numbers integrated mods take for themselves, for example the weapons of Throw Reborn.

Integrated mods write their weapons, skills and texts into fixed places when a project goes into the game. A project
without such a mod may have put its own things there. When the two are merged, those things move out of the way.
The numbers stand in tools/integrated-numbers.json; tools/update_integrated_numbers.py measures them.
"""
import json
import struct
from pathlib import Path

from . import ai_choices_data
from .project_merge_files import Files, table_with

LIST = Path(__file__).resolve().parents[1] / 'tools/integrated-numbers.json'
TAKEN = b'\xfe'                  # stands for what the integrated mod has there


def table_with_profiles(table):
    rows = [table.row(number) for number in range(table.count)]
    for base, weights in ai_choices_data.PROFILES[table.count - ai_choices_data.STOCK_AI_ROWS:]:
        row = bytearray(table.row(base))
        for offset, weight in weights.items():
            struct.pack_into('<h', row, offset, weight)
        rows.append(bytes(row))
    return type(table)(table_with(table, rows))


class Integrated:
    """Looks like a project that contains only the integrated mods which one of the two projects uses."""
    name, editor, mods = 'Integrated Mods', {}, {}

    def __init__(self, *settings, without=None):
        self.files, self.numbers = Files({}, lambda path: None), {}
        self.profiles = any(mods.get('aiChoices') or mods.get('aiPlusProfiles') not in (None, '', 'remove') for mods in settings)
        for row in json.loads(LIST.read_text(encoding='utf-8')):
            if all(any(mods.get(key) for mods in settings) for key in row['when']):
                for kind, numbers in row.items():
                    if kind != 'when':
                        self.numbers.setdefault(kind, set()).update(numbers)
        if without is not None:                     # a project gets along with the mods it uses itself
            own = Integrated(without)
            self.numbers = {kind: rest for kind, numbers in self.numbers.items() if (rest := numbers - own.numbers.get(kind, set()))}
            self.profiles = self.profiles and not own.profiles

    def __bool__(self):
        return bool(self.numbers) or self.profiles

    def registrations(self):
        return []

    generated = registrations

    def table(self, kind, table):
        """The game's table with something else in every row that is taken."""
        if kind == 'ai' and self.profiles:          # AI Plus counts on its rows right behind the game's own
            return table_with_profiles(table)
        rows = {number: TAKEN * table.row_size for number in self.numbers.get(kind, ()) if number < table.count}
        return type(table)(table.replace(rows)) if rows else table

    def texts(self, texts):
        return {**texts, **dict.fromkeys(self.numbers.get('texts', ()), TAKEN)}

    def text_numbers(self, kind):
        first = kind.text[0]
        return {int(key[len(first):len(first) + kind.text[1]]) for key in self.numbers.get('texts', ()) if key.startswith(first)}
