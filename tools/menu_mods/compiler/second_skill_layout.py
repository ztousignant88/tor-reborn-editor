"""Equipment second granted skill: a second spot in the item card's Battle Ability row.

The item tabs come from the part pt_item_info (menu/menu_parts.dat entry 24). It is
placed in Unit Details (screen node 1063) and the shop (screen node 1568). Its Battle
Ability row has one spot, grp_info_07_other_03_item (1356), holding the skill icon
(1672) and name (1357). This copies that spot into the right half of the same row with
fixed node ids. The loader (equipment_second_skill.c) fills the copy with the item's
second granted skill (armament bytes 0x47-0x48).

The copied name keeps the original's help row (record +0x18), so F1 gives it a help
point. The loader tags it with the skill number the same way the game tags the first.
"""
import struct

from backend.ai_choices_data import rebuild_pakd
from . import class_level_layout as cl, loadout_layout
from .tor_formats import DatArchive, Pakd


KEY = 'equipmentSecondSkillFix'
PARTS = 'menu/menu_parts.dat'
ENTRY = 24
PART = 'pt_item_info'
ROW = b'grp_info_07_other_03'
SOURCE = b'grp_info_07_other_03_item'
PREFIX = b'ss_'
# Fixed ids keep the loader's widget keys stable whatever else this part gains.
# Four digits, like the originals, so the loader can derive keys by CRC32 XOR.
IDS = {1356: 1790, 1357: 1791, 1672: 1792}
# Battle Ability row is about 600 layout units wide (EFFECT's xN count sits at 548-562);
# the copy starts in the right half, as in the user's mock-up.
X_SHIFT = 295.0


def _live(layout, records):
    return [r for r in records if cl._u32(layout, r + cl.KIND) != 0]


def _named(layout, records, name):
    return [r for r in _live(layout, records) if cl._name(layout, r) == name]


def patch_layout(layout):
    records = cl._records(layout)
    copy_name = PREFIX + SOURCE
    existing = _named(layout, records, copy_name)
    if existing:
        root = existing[0]
        inner = [r for r in _live(layout, records) if root <= r < cl._end(layout, root)]
        if sorted(cl._u32(layout, r + cl.IDENT) for r in inner) != sorted(IDS.values()):
            raise ValueError('Conflicting second-skill spot in the item card')
        return layout
    sources = _named(layout, records, SOURCE)
    rows = _named(layout, records, ROW)
    if len(sources) != 1 or len(rows) != 1:
        raise ValueError('Unsupported item card: Battle Ability spot not found')
    source, row = sources[0], rows[0]
    end = cl._end(layout, source)
    if cl._parent(layout, records, source) != row:
        raise ValueError('Unsupported item card: Battle Ability spot moved')
    used = {cl._u32(layout, r + cl.IDENT) for r in _live(layout, records)}
    if used & set(IDS.values()):
        raise ValueError('Item card already uses the second-skill piece ids')
    inner = [r for r in records if source <= r < end]
    if sorted(cl._u32(layout, r + cl.IDENT) for r in inner if cl._u32(layout, r + cl.KIND)) != sorted(IDS):
        raise ValueError('Unsupported item card: Battle Ability spot changed')

    branch = bytearray(layout[source:end])
    size = len(branch)
    for record in inner:
        at = record - source
        struct.pack_into('<I', branch, at + cl.SELF, end + at)
        if cl._u32(layout, record + cl.KIND) != 0:
            new = PREFIX + cl._name(layout, record)
            if len(new) >= cl.NAME_ROOM - 1:
                raise ValueError('Copied item card piece name is too long')
            branch[at + cl.NAME:at + cl.NAME + cl.NAME_ROOM] = new.ljust(cl.NAME_ROOM, b'\0')[:cl.NAME_ROOM]
            struct.pack_into('<I', branch, at + cl.IDENT, IDS[cl._u32(layout, record + cl.IDENT)])
    x = struct.unpack_from('<f', branch, cl.X)[0]
    struct.pack_into('<f', branch, cl.X, x + X_SHIFT)

    out = bytearray(layout[:end]) + branch + layout[end:]
    for record in records:
        if record >= end:
            struct.pack_into('<I', out, record + size + cl.SELF, record + size)
        elif record < source < cl._end(layout, record):  # the row, its parents and the part root
            struct.pack_into('<I', out, record + cl.SIZE, cl._u32(layout, record + cl.SIZE) + size)
    struct.pack_into('<I', out, row + cl.KIDS, cl._u32(layout, row + cl.KIDS) + 1)
    struct.pack_into('<I', out, 8, len(out))
    return bytes(out)


def check(layout):
    records = cl._records(layout)
    copies = _named(layout, records, PREFIX + SOURCE)
    if len(copies) != 1:
        return False
    root = copies[0]
    inner = [r for r in _live(layout, records) if root <= r < cl._end(layout, root)]
    return sorted(cl._u32(layout, r + cl.IDENT) for r in inner) == sorted(IDS.values())


def build(data):
    dat = DatArchive.read(data)
    pack = Pakd(dat.pack)
    arc = pack.entry(ENTRY)
    start, end = loadout_layout._resources(arc)[PART]
    layout = arc[start:end]
    patched = patch_layout(layout)
    if patched == layout:
        return data
    updated = cl._replace_resource(arc, PART, patched)
    out = dat.rebuild(rebuild_pakd(pack, {ENTRY: updated}))
    arc2 = Pakd(DatArchive.read(out).pack).entry(ENTRY)
    s2, e2 = loadout_layout._resources(arc2)[PART]
    if not check(arc2[s2:e2]):
        raise ValueError('Second-skill spot did not survive repacking')
    return out


def used(battle):
    """True when any equipment row uses the second granted skill (armament bytes 0x47-0x48,
    a 16-bit skill number once the loader widens the slot)."""
    from .tor_formats import Xlce
    arm = Xlce(bytes(Pakd(DatArchive.read(battle).pack).entry(11)))
    return any(bytes(arm.row(i))[0x47:0x49] != b'\0\0' for i in range(arm.count))


def project(read):
    return {PARTS: build(read(PARTS))}
