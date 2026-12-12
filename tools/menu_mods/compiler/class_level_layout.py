"""Add a class-level row (LV caption, value and EXP bar) to the Unit Details header.

The Unit Details layout (menu_layout.dat pakd entry 49, ARC resource
mn_organize_unit_detail) is a pre-order tree of node records:

    record + 0x7C   kind (1 image, 2 text, 4 group, 5 list, 6/7 frame or gauge, ...)
    record + 0x80   x, y (floats; relative to the parent)
    record + 0xD4   child count
    record + 0xD8   unique node id
    record + 0xE0   node name (ASCII)
    record + 0x204  the record's own offset in the layout
    record + 0x208  byte size of the record and all its descendants

A copied branch is inserted right after its original. Every later record's
own-offset moves by the branch size, the ancestors grow, and the parent
gains one child. The game finds stock pieces by lookup IDs that are not
stored in the file, and equal the CRC32 of the ASCII decimal node id.
"""

import struct

from backend.ai_choices_data import rebuild_pakd
from . import loadout_layout
from .tor_formats import DatArchive, Pakd


KEY = 'classLevels'
PATH = loadout_layout.PATH
PREFIX = b'cl_'
NAME, KIND, X, Y, KIDS, IDENT, SELF, SIZE = 0xE0, 0x7C, 0x80, 0x84, 0xD4, 0xD8, 0x204, 0x208
NAME_ROOM = 0x80
# Five header rows (layout units, parent various_info; EQUIPMENT heading ~365):
#   NO. / LV + name / character EXP / copied LV + class / copied EXP (class EXP).
# NO. moves up to make room; the name joins the LV row (the user's mock-up).
# Tuned from an in-game screenshot (2026-12-11): on screen, px = k + 0.734 * y with
# k = 19 (grp_no), 18 (grp_lv), -4.5 (name texts), 31 (EXP caption).
# User mock-up 2 (2026-12-11): the left block moves up 41 (about 30 px) so the class EXP
# bar lines up with the HP/MP bars, and NO. moves to the right side under RT.
MOVES = {'unit_name': (169, 156), 'grp_lv': (206, 131),
         'grp_exp': (248, 151), 'class_name': (230, 254)}
NO_MOVE = ('grp_no', (222, 142), (1594, 188))  # x, y before -> after
BRANCHES = (('grp_lv', 230.0), ('grp_exp', 250.0))
BODY_ALIGN = 0x1000


def _u32(data, at):
    return struct.unpack_from('<I', data, at)[0]


def _records(layout):
    """Every record start, found by its own-offset field."""
    return [at - SELF for at in range(SELF, len(layout) - 4, 4) if _u32(layout, at) == at - SELF]


def _name(layout, record):
    return layout[record + NAME:record + NAME + NAME_ROOM].split(b'\0', 1)[0]


def _find(layout, records, name):
    found = [r for r in records if _name(layout, r) == name.encode('ascii') and _u32(layout, r + KIND) != 0]
    if len(found) != 1:
        raise ValueError(f'Expected one Unit Details piece named {name}')
    return found[0]


def _end(layout, record):
    return record + _u32(layout, record + SIZE)


def _parent(layout, records, record):
    holders = [r for r in records if r < record < _end(layout, r) and _u32(layout, r + KIND) != 0]
    if not holders:
        raise ValueError('Unit Details piece has no parent group')
    return max(holders)


def _insert_copy(layout, name, y):
    records = _records(layout)
    source = _find(layout, records, name)
    end = _end(layout, source)
    branch = bytearray(layout[source:end])
    size = len(branch)
    parent = _parent(layout, records, source)
    next_id = max(_u32(layout, r + IDENT) for r in records if _u32(layout, r + KIND) != 0) + 1
    inner = [r for r in records if source <= r < end]
    for record in inner:
        at = record - source
        struct.pack_into('<I', branch, at + SELF, end + at)
        if _u32(layout, record + KIND) != 0:
            old = _name(layout, record)
            new = PREFIX + old
            if len(new) >= NAME_ROOM - 1:
                raise ValueError('Copied Unit Details piece name is too long')
            branch[at + NAME:at + NAME + NAME_ROOM] = new.ljust(NAME_ROOM, b'\0')[:NAME_ROOM]
            struct.pack_into('<I', branch, at + IDENT, next_id)
            next_id += 1
    struct.pack_into('<f', branch, Y, y)

    out = bytearray(layout[:end]) + branch + layout[end:]
    for record in records:
        if record >= end:
            struct.pack_into('<I', out, record + size + SELF, record + size)
        elif record < source < _end(layout, record):  # ancestors, the screen root included
            struct.pack_into('<I', out, record + SIZE, _u32(layout, record + SIZE) + size)
    struct.pack_into('<I', out, parent + KIDS, _u32(layout, parent + KIDS) + 1)
    struct.pack_into('<I', out, 8, len(out))
    return bytes(out)


CLASS_GAUGE_TINT = (.38, .96, 1.0)


# Reuse both rows' native blue number, plus sign and gauge layers.
# With the two-row header the old EXP delta sits on the name. Keep the
# amount just beyond the end of each gauge and reserve a short skill label
# beside the class gain. The charm code shows it only while relevant.
def _charm_layout(layout):
    records = _records(layout)
    if not any(_name(layout, r) == b'cl_charm_skills' for r in records):
        out = bytearray(_insert_copy(layout, 'unit_name', 294))
        records = _records(out)
        label = _find(out, records, 'cl_unit_name')
        out[label+NAME:label+NAME+NAME_ROOM] = b'cl_charm_skills'.ljust(NAME_ROOM, b'\0')
        struct.pack_into('<5f', out, label+X, 728, 294, .65, .65, 248)
        struct.pack_into('<3f', out, label+0xa8, .12, .36, .72)
        struct.pack_into('<I', out, label+0xc8, _u32(out, label+0xc8) & ~8)
    else:
        out = bytearray(layout)
    # +18h selects an entry in menu_data table 36. Leave the character
    # captions alone. The optional charm summary is not a second unit name.
    for name, source, target in (('cl_unit_lv_caption', 155, 334),
                                 ('cl_exp_caption_2', 316, 335),
                                 ('cl_charm_skills', 116, 0)):
        r = _find(out, records, name)
        if _u32(out, r+0x18) not in (source, target):
            raise ValueError('Unexpected Help assignment for ' + name)
        struct.pack_into('<I', out, r+0x18, target)
        if not target:
            out[r+0x1c:r+0x7c] = bytes(0x60)
    # Use the same two tints as the confirmed post-battle class gauge.
    # Preserve each texture's opacity, the preview overlay, and character gold.
    for name in ('cl_exp_gauge_back', 'cl_exp_gauge_front'):
        struct.pack_into('<3f', out, _find(out, records, name)+0xa8, *CLASS_GAUGE_TINT)
    for name in ('grp_exp_diff', 'cl_grp_exp_diff'):
        r = _find(out, records, name)
        struct.pack_into('<2f', out, r+X, 213, -20)
    for name in ('unit_name', 'class_name'):
        struct.pack_into('<f', out, _find(out, records, name)+X, 424)
    for name, ident in (('cl_unit_lv_value_up', 1393), ('cl_unit_lv_value_diff_up', 1399),
                        ('cl_exp_diff_value', 1419), ('cl_exp_value_up', 1421), ('cl_charm_skills', 1432)):
        if _u32(out, _find(out, records, name)+IDENT) != ident:
            raise ValueError(f'Unexpected class charm header widget {name}')
    check(out)
    return bytes(out)


def patch_layout(layout):
    """Return the Unit Details layout with the class-level row added (idempotent)."""
    if struct.unpack_from('<I', layout, 8)[0] != len(layout):
        raise ValueError('Unsupported Unit Details layout header')
    records = _records(layout)
    if any(_name(layout, r) == PREFIX + b'grp_lv' for r in records):
        return _charm_layout(layout)
    layout = bytearray(layout)
    for name, (old, new) in MOVES.items():
        record = _find(layout, records, name)
        if struct.unpack_from('<f', layout, record + Y) != (old,):
            raise ValueError(f'Unexpected Unit Details position for {name}')
        struct.pack_into('<f', layout, record + Y, new)
    name, before, after = NO_MOVE
    record = _find(layout, records, name)
    if struct.unpack_from('<2f', layout, record + X) != before:
        raise ValueError(f'Unexpected Unit Details position for {name}')
    struct.pack_into('<2f', layout, record + X, *after)
    layout = bytes(layout)
    for name, y in BRANCHES:
        layout = _insert_copy(layout, name, y)
    return _charm_layout(layout)


def check(layout):
    """Every group's size covers exactly its listed children; copies exist once."""
    records = _records(layout)
    for record in records:
        if _u32(layout, record + SELF) != record or _end(layout, record) > len(layout):
            raise ValueError('Broken Unit Details record offsets')
    for name, _ in BRANCHES:
        _find(layout, records, (PREFIX + name.encode('ascii')).decode('ascii'))
        _find(layout, records, name)
    names = [_name(layout, r) for r in records if _u32(layout, r + KIND) != 0]
    ids = [_u32(layout, r + IDENT) for r in records if _u32(layout, r + KIND) != 0]
    if len(set(ids)) != len(ids):
        raise ValueError('Duplicate Unit Details node ids')
    return names


def _replace_resource(arc, name, payload):
    """Swap one ARC body for a payload of a different size; later bodies move together."""
    if arc[:6] != b'ARC\0\0\x01':
        raise ValueError('Unsupported Unit Details resource archive')
    count, slots = struct.unpack_from('<HH', arc, 6)
    table = [_u32(arc, 48 + 4 * i) for i in range(slots)]
    start, end = loadout_layout._resources(arc)[name]
    record = max(t for t in table if t < start + 1)
    if record + struct.unpack_from('<H', arc, record + 4)[0] != start or _u32(arc, record) != end - start:
        raise ValueError('Unexpected Unit Details record header')
    nxt = min((t for t in table if t > record), default=len(arc))
    new_end = start + len(payload)
    gap = nxt - end
    moved = (new_end + gap - nxt + BODY_ALIGN - 1) // BODY_ALIGN * BODY_ALIGN if new_end > end else 0
    out = bytearray(arc[:start]) + payload + bytes(nxt + moved - new_end) + arc[nxt:]
    struct.pack_into('<I', out, record, len(payload))
    for i, t in enumerate(table):
        if t > record:
            struct.pack_into('<I', out, 48 + 4 * i, t + moved)
    result = loadout_layout._resources(bytes(out))
    before = loadout_layout._resources(arc)
    for key, (s, e) in before.items():
        if key != name and out[result[key][0]:result[key][1]] != arc[s:e]:
            raise ValueError(f'Unit Details resource {key} moved incorrectly')
    a, b = result[name]
    if out[a:b] != payload:
        raise ValueError('Unit Details layout did not survive repacking')
    return bytes(out)


RESULTS = 'mn_bt_result_exp'
RESULTS_INDEX = 26
# Lookup IDs are CRC32 of the decimal node id, not the piece's name.
# These are stable within this screen and match the loader's CL_RESULT_*.
RESULT_NODES = {'cl_exp_gauge_back': (145, 7), 'cl_exp_gauge': (146, 7),
                'cl_class': (149, 2), 'cl_amount': (150, 2), 'cl_learned': (151, 2)}


def check_results(layout):
    records = _records(layout)
    if _u32(layout, 8) != len(layout) or len({_u32(layout, r+IDENT) for r in records}) != len(records):
        raise ValueError('Invalid Class EXP result layout')
    for name, (identifier, kind) in RESULT_NODES.items():
        record = _find(layout, records, name)
        if (_u32(layout, record+IDENT), _u32(layout, record+KIND)) != (identifier, kind):
            raise ValueError(f'Unexpected result widget for {name}')
    for r in records:
        children = [c for c in records if r < c < _end(layout, r)
                    and not any(r < other < c < _end(layout, other) for other in records)]
        if len(children) != _u32(layout, r+KIDS) or _end(layout, r) > len(layout):
            raise ValueError('Broken Class EXP result group')


def patch_results(layout):
    """Keep the stock grid and animation. Add a static final class summary to each cell."""
    records = _records(layout)
    if any(_name(layout, r) == b'cl_class' for r in records):
        check_results(layout)
        return layout
    if (_u32(layout, 8) != len(layout) or _u32(layout, _find(layout, records, 'unit_name') + IDENT) != 55
            or max(_u32(layout, r + IDENT) for r in records) != 143):
        raise ValueError('Unsupported battle EXP result layout')
    out = bytearray(layout)
    # Name and LV share the first line. The stock EXP numbers/bar move up
    # together. Keep the original list height, separator and popup anchors.
    def place(record, x, y, scale, width=None):
        struct.pack_into('<4f', out, record+X, x, y, scale, scale)
        if width is not None:
            struct.pack_into('<f', out, record+0x90, width)

    for name, values in {
        'unit_name': (183, 34, .90, 301), 'text_unit_lv': (457, 34, .90, 64),
        'text_num_lv': (510, 34, .90, 82), 'img_lv_cap': (437, -10, .59),
        'gauge_grp': (184, 68, 1), 'hp_window_frame_00': (184, 69, 1),
        'text_num_exp': (431, 65, .82), 'text_EXP': (185, 65, 1),
        'exp_plus': (440, 59, 1.15), 'text_num_exp_plus': (460, 78, .82)
    }.items():
        place(_find(layout, records, name), *values)
    out = _insert_copy(bytes(out), 'gauge_grp', 118)
    out = bytearray(_insert_copy(out, 'hp_window_frame_00', 119))
    for name in ('cl_exp_gauge_back', 'cl_exp_gauge'):
        record = _find(out, _records(out), name)
        struct.pack_into('<3f', out, record+0xa8, *CLASS_GAUGE_TINT)
    for name, x, y, scale, width, tint in (
            ('cl_class', 183, 111, .75, 344, (.58, 1., .93)),
            ('cl_amount', 444, 111, .71, 201, (.58, 1., .93)),
            ('cl_learned', 444, 135, .61, 236, (1., .85, .45))):
        out = bytearray(_insert_copy(bytes(out), 'unit_name', y))
        record = _find(out, _records(out), 'cl_unit_name')
        out[record+NAME:record+NAME+NAME_ROOM] = name.encode('ascii').ljust(NAME_ROOM, b'\0')
        place(record, x, y, scale, width)
        struct.pack_into('<3f', out, record+0xa8, *tint)
    check_results(out)
    return bytes(out)


def _lift_help(layout):
    """Move the common banner with its icon, text masks and Help hit target."""
    out = bytearray(layout)
    records = _records(layout)
    for name, before in (('line_help', 44), ('parts_help_button', 52)):
        r = _find(layout, records, name)
        if struct.unpack_from('<f', layout, r+Y)[0] not in (before, before-14):
            raise ValueError('Unexpected position for ' + name)
        struct.pack_into('<f', out, r+Y, before-14)
    return bytes(out)



def build(data):
    """Add Unit Details and Battle Results in the same pass, after Expanded Loadout."""
    dat = DatArchive.read(data)
    pack = Pakd(dat.pack)
    replacements = {}
    for index, name, patch in ((0, 'mn_common', _lift_help),
                               (loadout_layout.ARCHIVE_INDEX, loadout_layout.SCREEN, patch_layout),
                               (RESULTS_INDEX, RESULTS, patch_results)):
        arc = pack.entry(index)
        start, end = loadout_layout._resources(arc)[name]
        layout = patch(arc[start:end])
        if layout != arc[start:end]:
            replacements[index] = _replace_resource(arc, name, layout)
    return dat.rebuild(rebuild_pakd(pack, replacements)) if replacements else data


PARTS = 'menu/menu_parts.dat'

def build_skill_card(data):
    dat = DatArchive.read(data)
    pack = Pakd(dat.pack)
    arc = pack.entry(24)
    name = 'pt_item_info'
    start, end = loadout_layout._resources(arc)[name]
    layout = arc[start:end]
    records = _records(layout)
    source = _find(layout, records, 'txt_info_06_category')
    caption = 'cl_txt_info_06_category'
    if any(_name(layout, r) == caption.encode() for r in records):
        r = _find(layout, records, caption)
        if _u32(layout, r+IDENT) != 1737 or _u32(layout, r+0x18) != 336:
            raise ValueError('Conflicting skill learn-level caption')
        if not layout[r+0x476]:
            return data
        out = bytearray(layout)
    else:
        if _u32(layout, source+IDENT) != 1295 or max(_u32(layout, r+IDENT) for r in records) != 1736:
            raise ValueError('Unsupported skill information card')
        out = bytearray(_insert_copy(layout, 'txt_info_06_category', 47))
        r = _find(out, _records(out), caption)
        struct.pack_into('<f', out, r+X, 396)
        struct.pack_into('<f', out, r+0x90, 244)
        struct.pack_into('<I', out, r+0x18, 336)
        struct.pack_into('<I', out, r+0xc8, _u32(out, r+0xc8) & ~8)
    # Remove the template's weapon name until the selected skill is bound.
    key = b'COMMAND_LC_COMMAND_NAME_WPNCAT03_NAME'
    if out[r+0x476:r+0x476+len(key)+1] != key + b'\0':
        raise ValueError('Unexpected skill card text template')
    out[r+0x476:r+0x476+len(key)] = bytes(len(key))
    updated = _replace_resource(arc, name, out)
    return dat.rebuild(rebuild_pakd(pack, {24: updated}))

def project(read):
    return {PATH: build(read(PATH)), PARTS: build_skill_card(read(PARTS))}
