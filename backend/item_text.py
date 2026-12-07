"""Build the battle archive's item and effect name/help lookup rows."""

import hashlib
import struct

from .ai_choices_data import append_xlce_strings, cstr, rebuild_pakd
from .class_change import BATTLE
from tools.menu_mods.compiler.class_text import read_archive
from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd, Xlce


STOCK_ITEM_COUNT = 732
ITEM_LIMIT = 1000
STOCK_TEXT_START = 2463
EXTRA_TEXT_START = 4008
TEXT_ENTRY = 35
EFFECT_ENTRY = 16
EFFECT_STOCK_START = 761
EFFECT_STOCK_COUNT = 902
EFFECT_EXTRA_START = EXTRA_TEXT_START + ITEM_LIMIT - STOCK_ITEM_COUNT
EFFECT_LIMIT = 1000
ENGLISH = "localize/LocalizeText_en-us.dat"


def _text_keys(item):
    prefix = f"COMMODITYTEXT_LC_COMMODITY_{item:03d}".encode("ascii")
    return prefix + b"_NAME", prefix + b"_HELP"


def _row_keys(table, index):
    _, name, help_text = struct.unpack("<3Q", table.row(index))
    return cstr(table.data, name), cstr(table.data, help_text)


def _effect_keys(ident):
    prefix = f"EFFECTTEXT_LC_EFFECT_{ident:03d}".encode("ascii")
    return prefix + b"_NAME", prefix + b"_HELP"


def _effect_targets(pack, table, read):
    effects = Xlce(pack.entry(EFFECT_ENTRY))
    names = {struct.unpack_from("<H", effects.row(row), field)[0]
             for row in range(effects.count) for field in (0x94, 0x16)}
    extra = {EFFECT_EXTRA_START + ident - EFFECT_STOCK_COUNT: _effect_keys(ident)
             for ident in names if EFFECT_STOCK_COUNT <= ident < EFFECT_LIMIT}
    blanks = {ident: pair for ident in names if 0 < ident < EFFECT_STOCK_COUNT
              if b"" in (pair := _row_keys(table, EFFECT_STOCK_START + ident))}
    if not blanks:
        return {}, extra
    texts = read_archive(read(ENGLISH))
    fixes = {}
    for ident, pair in blanks.items():
        keys = _effect_keys(ident)
        values = [texts.get(key.decode("ascii"), b"").strip().upper() for key in keys]
        if any(value not in (b"", b"NOT USED") for value in values):
            fixes[EFFECT_STOCK_START + ident] = tuple(old or new for old, new in zip(pair, keys))
    return fixes, extra


def _stock_spellbook_fixes(books, effects, table, read):
    candidates = {}
    for item in range(min(books.count, STOCK_ITEM_COUNT)):
        row = books.row(item)
        if row[2] != 34:
            continue
        effect = struct.unpack_from("<H", row, 4)[0]
        if not 0 < effect < effects.count or not effects.row(effect)[2]:
            continue
        # The Arcana picker uses the book's text ID, even when its spell's
        # effect has its own valid name and description.
        for field in (42, 10):
            ident = struct.unpack_from("<H", row, field)[0] - 1000
            if not 0 < ident < STOCK_ITEM_COUNT or ident in candidates:
                continue
            index = STOCK_TEXT_START + ident
            pair = _row_keys(table, index)
            if b"" in pair:
                candidates[ident] = pair
    if not candidates:
        return {}
    texts = read_archive(read(ENGLISH))
    fixes = {}
    for ident, pair in candidates.items():
        keys = _text_keys(ident)
        fixed = tuple(old or (key if texts.get(key.decode("ascii"), b"").strip().upper()
                              not in (b"", b"NOT USED") else b"")
                      for old, key in zip(pair, keys))
        if fixed != pair:
            fixes[STOCK_TEXT_START + ident] = fixed
    return fixes


def _extend_table(table, fixes, targets, capacity):
    item_fallback = _row_keys(table, STOCK_TEXT_START)
    effect_fallback = _row_keys(table, EFFECT_STOCK_START)
    rows = []
    for index in range(table.count, capacity):
        fallback = item_fallback if index < EFFECT_EXTRA_START else effect_fallback
        name, help_text = targets.get(index, fallback)
        rows.append({8: name, 16: help_text})
    result = append_xlce_strings(table.data, rows, (8, 16)) if rows else table.data

    # An already-expanded archive can have new names in previously empty slots.
    for index, keys in targets.items():
        if index >= table.count:
            continue
        current = _row_keys(table, index)
        fallback = item_fallback if index < EFFECT_EXTRA_START else effect_fallback
        if current not in (keys, fallback, (b"", b""), _row_keys(table, 0)):
            raise ValueError(f"Battle text row {index} is already used by another key")
    updated = bytearray(result)
    for index, keys in (fixes | targets).items():
        if index >= table.count or _row_keys(table, index) == keys:
            continue
        for field, key in zip((8, 16), keys):
            struct.pack_into("<Q", updated, table.header + index * table.row_size + field, len(updated))
            updated.extend(key + b"\0")
    updated.extend(b"\0" * (-len(updated) % 16))
    return bytes(updated)


def prepare(data, read=None):
    """Return the effective archive and lookup switches bound to its exact bytes."""
    archive = DatArchive.read(data)
    pack = Pakd(archive.pack)
    table = Xlce(pack.entry(13))
    items = {item for item in range(STOCK_ITEM_COUNT, min(table.count, ITEM_LIMIT))
             if any(table.row(item))}
    text = Xlce(pack.entry(TEXT_ENTRY))
    if text.row_size != 24 or text.count < STOCK_TEXT_START + STOCK_ITEM_COUNT:
        raise ValueError("Custom item and effect names need the stock battle text layout")
    fixes, extra_effects = _effect_targets(pack, text, read) if read else ({}, {})
    if read:
        fixes.update(_stock_spellbook_fixes(table, Xlce(pack.entry(EFFECT_ENTRY)), text, read))
    if not (items or fixes or extra_effects):
        return data, b""
    targets = {EXTRA_TEXT_START + item - STOCK_ITEM_COUNT: _text_keys(item) for item in items}
    capacity = EFFECT_EXTRA_START if items else text.count
    if extra_effects:
        capacity = EFFECT_EXTRA_START + EFFECT_LIMIT - EFFECT_STOCK_COUNT
        targets.update(extra_effects)
    updated = _extend_table(text, fixes, targets, capacity)
    if updated != text.data:
        data = archive.rebuild(rebuild_pakd(pack, {TEXT_ENTRY: updated}))
    digest = hashlib.sha256(data).hexdigest()
    sections = []
    for enabled, name in ((items, "ModPreparationItemText"), (extra_effects, "ModPreparationEffectText")):
        if enabled:
            sections.append(f"\r\n[{name}]\r\nEnabled=1\r\nBattleSHA256={digest}\r\n")
    return data, "".join(sections).encode("ascii")
