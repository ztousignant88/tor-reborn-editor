"""Build the extra commodity name/help rows used by the menu runtime."""

import hashlib
import struct

from .ai_choices_data import append_xlce_strings, cstr, rebuild_pakd
from .class_change import BATTLE
from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd, Xlce


STOCK_ITEM_COUNT = 732
ITEM_LIMIT = 1000
STOCK_TEXT_START = 2463
EXTRA_TEXT_START = 4008
TEXT_ENTRY = 35


def _text_keys(item):
    prefix = f"COMMODITYTEXT_LC_COMMODITY_{item:03d}".encode("ascii")
    return prefix + b"_NAME", prefix + b"_HELP"


def _row_keys(table, index):
    _, name, help_text = struct.unpack("<3Q", table.row(index))
    return cstr(table.data, name), cstr(table.data, help_text)


def _extend_table(table, items):
    if table.row_size != 24 or table.count < STOCK_TEXT_START + STOCK_ITEM_COUNT:
        raise ValueError("Extended item names need the stock battle text layout")
    if _row_keys(table, STOCK_TEXT_START + STOCK_ITEM_COUNT - 1) != _text_keys(STOCK_ITEM_COUNT - 1):
        raise ValueError("Extended item names could not locate the stock commodity text range")
    fallback = _row_keys(table, STOCK_TEXT_START)
    targets = {EXTRA_TEXT_START + item - STOCK_ITEM_COUNT: _text_keys(item) for item in items}
    capacity = EXTRA_TEXT_START + ITEM_LIMIT - STOCK_ITEM_COUNT
    rows = []
    for index in range(table.count, capacity):
        name, help_text = targets.get(index, fallback)
        rows.append({8: name, 16: help_text})
    result = append_xlce_strings(table.data, rows, (8, 16)) if rows else table.data

    # An already-expanded archive can contain new items in previously empty slots.
    updated = bytearray(result)
    for index, keys in targets.items():
        if index >= table.count or _row_keys(table, index) == keys:
            continue
        if _row_keys(table, index) not in (fallback, (b"", b""), _row_keys(table, 0)):
            raise ValueError(f"Battle text row {index} is already used by another key")
        for field, key in zip((8, 16), keys):
            struct.pack_into("<Q", updated, table.header + index * table.row_size + field, len(updated))
            updated.extend(key + b"\0")
    updated.extend(b"\0" * (-len(updated) % 16))
    return bytes(updated)


def prepare(data):
    """Return the effective archive and an INI section bound to its exact bytes."""
    archive = DatArchive.read(data)
    pack = Pakd(archive.pack)
    table = Xlce(pack.entry(13))
    items = {item for item in range(STOCK_ITEM_COUNT, min(table.count, ITEM_LIMIT))
             if any(table.row(item))}
    if not items:
        return data, b""
    text = Xlce(pack.entry(TEXT_ENTRY))
    updated = _extend_table(text, items)
    if updated != text.data:
        data = archive.rebuild(rebuild_pakd(pack, {TEXT_ENTRY: updated}))
    digest = hashlib.sha256(data).hexdigest()
    section = f"\r\n[ModPreparationItemText]\r\nEnabled=1\r\nBattleSHA256={digest}\r\n"
    return data, section.encode("ascii")
