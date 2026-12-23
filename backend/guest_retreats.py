"""Build action-end retreats for story guests added by a project."""
import struct
from collections import defaultdict
from itertools import chain

from . import battle_encounters as be
from tools.menu_mods.compiler import class_text
from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd, Xlce

LINK = struct.Struct('<3HBB')
CONDITION = struct.Struct('<HBHHBBHHBBHBBHH')
STYLE_LINE = 'D_DIALOGUE_D_06_ESCAPE_C1_DIALOGUE'
DEFAULT_TEXT = {
    'en-us': 'I cannot die here!',
    'de-de': 'Ich darf hier nicht sterben!',
    'fr-fr': 'Je ne peux pas mourir ici !',
    'es-es': '¡No puedo morir aquí!',
    'ja-jp': 'ここで死ぬわけにはいかない！',
    'ko-kr': '여기서 죽을 수는 없다!',
    'zh-cn': '我不能死在这里！',
    'zh-tw': '我不能死在這裡！',
}


def append_line_keys(table, additions):
    """Insert pointer rows before the existing string pool and relocate its pointers."""
    end = table.header + 8 * table.count
    shift = 8 * len(additions)
    out = bytearray(table.data[:end] + bytes(shift) + table.data[end:])
    struct.pack_into('<I', out, 4, table.count + len(additions))
    for i in range(table.count):
        pointer, = struct.unpack('<Q', table.row(i))
        if not end <= pointer < len(table.data) or table.data.find(b'\0', pointer) == -1:
            raise ValueError('Invalid guest dialogue text pointer')
        struct.pack_into('<Q', out, table.header + 8*i, pointer + shift)
    for i, key in enumerate(additions):
        struct.pack_into('<Q', out, end + 8*i, len(out))
        out.extend(key + b'\0')
    return be.aligned(bytes(out))


def localized_defaults(read, keys):
    files = {}
    for language, text in DEFAULT_TEXT.items():
        rel = f'localize/LocalizeText_{language}.dat'
        try:
            raw = read(rel)
        except FileNotFoundError:
            continue
        archive, pack = be.archive(raw)
        for i in range(len(pack)):
            data = pack.entry(i)
            if not data.startswith(b'txte') or STYLE_LINE.encode() + b'\0' not in data:
                continue
            table = class_text.Txte(data)
            existing = table.mapping()
            if STYLE_LINE not in existing:
                continue
            line = class_text.encode(text, existing[STYLE_LINE])
            additions = {key: line for key in keys if key not in existing}
            if additions:
                files[rel] = be.replace(archive, pack, {i: table.rebuild(additions)})
            break
        else:
            raise ValueError(f'Missing the battle dialogue text table in {rel}')
    return files


def guest_steps(data):
    bank = be.archive(data)[1].entry(0)
    if bank[:4] != b'PGRS' or len(bank) < 8:
        raise ValueError('Invalid chapter progression table')
    end = 8 + 44 * be.u16(bank, 6)
    if end > len(bank):
        raise ValueError('Truncated chapter progression table')
    return {(be.u16(bank, at), be.u16(bank, at + 4), *struct.unpack_from('<HH', bank, at + 32))
            for at in range(8, end, 44) if bank[at + 31] in (1, 13)}


def added_guests(files, read, baseline):
    """Resolve the actual donor in the scene the story loads, including copied variants."""
    guests = defaultdict(set)
    for chapter, suffix in enumerate(be.CHAPTERS, 1):
        rel = f'event/chapter/chapter_{suffix}.dat'
        if rel not in files:
            continue
        steps = guest_steps(read(rel))
        if not steps:
            continue
        original = baseline(rel)
        if original is not None:
            steps -= guest_steps(original)
        scenes = defaultdict(list)
        for stage, _, unit_file, template in sorted(steps):
            scenes[stage].append((unit_file, template))
        for stage, joins in scenes.items():
            prefix = be.SCENE_DIRECTORY_PREFIXES[900 + chapter]
            path = f'event/scene/{prefix}_ST_{stage:03d}.dat'
            scene = Pakd(DatArchive.read(read(path), None).pack)
            header = 12 + len(scene) * 4
            count = min(len(scene), (scene.offsets[0] - header - 4) // 4) if len(scene) else 0
            ids = {be.u32(scene.data, header + 4 * i): i for i in range(count)}
            for unit_file, template in joins:
                index = ids.get(0xd000 + unit_file)
                if index is None:
                    continue  # The game cannot recruit a missing donor either.
                table = Xlce(scene.entry(index))
                if table.row_size != 196:
                    raise ValueError(f'Invalid guest unit table in {path}')
                for i in range(table.count):
                    row = table.row(i)
                    if be.u16(row, 2) == template:
                        actor = be.u16(row, 0)
                        if actor and template:
                            guests[template, actor].add(chapter)
                        break
    return guests


def condition(party, template, hp=10):
    return CONDITION.pack(0x60, 3, 0x30, 470 + party, 0, 1, 0x31, 30 + party, 0, 1,
                          0x38, hp, 0, template, 0xffff)


def append_rules(bank, groups, additions):
    start, end = (be.u32(bank, 8 + i * 4) for i in (2, 3))
    group = groups[2]
    new = be.aligned(struct.pack('<H', be.u16(group, 0) + len(additions)) + group[2:]
                     + b''.join(struct.pack('<H', key) + rule for key, rule in additions.items()), 4)
    result = bytearray(bank[:start] + new + bank[end:])
    for i in range(3, len(groups)):
        pos = 8 + i * 4
        struct.pack_into('<I', result, pos, be.u32(bank, pos) + len(new) - (end - start))
    return be.aligned(bytes(result))


def build(read, guests):
    if not guests:
        return {}
    bd, bp = be.archive(read(be.BATTLE))
    sheets = Xlce(bp.entry(23))
    if sheets.row_size != 84:
        raise ValueError('Unsupported guest character sheet layout')
    # Global flags 471..520 belong to the 50 story-party slots.
    guests = {pair: chapters for pair, chapters in guests.items()
              if pair[0] < sheets.count and 1 <= sheets.row(pair[0])[0x2f] <= 50}
    if not guests:
        return {}
    ed, ep = be.archive(read(be.EVENT_DATA))
    links, lines = Xlce(ep.entry(5)), Xlce(ep.entry(6))
    if links.row_size != LINK.size or lines.row_size != 8:
        raise ValueError('Unsupported guest dialogue layout')
    keys = []
    for i in range(lines.count):
        offset, = struct.unpack('<Q', lines.row(i))
        keys.append(lines.data[offset:].split(b'\0', 1)[0])
    actions = {}
    bank = ep.entry(7)
    groups, used, _ = be.split_invocations(bank, action_end=actions)
    rows = [LINK.unpack(links.row(i)) for i in range(links.count)]
    used.update(row[1] for row in rows)
    free = (i for i in chain(range(254, 0, -1), range(256, 65535)) if i not in used)
    extra_rules, extra_rows, changed_sheets = {}, {}, {}
    added_keys, default_keys = [], set()
    for (template, actor), chapters in sorted(guests.items()):
        sheet = bytearray(changed_sheets.get(template, sheets.row(template)))
        party, start = sheet[0x2f], be.u16(sheet, 0x36)
        if start and (start >= len(rows) or rows[start][0] != start):
            raise ValueError(f'Invalid dialogue block for character sheet {template}')
        block = []
        if start:
            block.append(rows[start])
            end = start + 1
            while end < len(rows) and rows[end][0] == 0:
                block.append(rows[end])
                end += 1
        # A native retreat may trigger at another threshold (e.g. 20%).
        # The game compares the character sheet number, not the unit name number.
        rule = condition(party, template)
        matches = {k for k, data in actions.items() if len(data) == len(rule)
                   and 0 < data[17] <= 100 and data == condition(party, template, data[17])}
        retreats = [r for r in block if r[1] in matches and r[3] == 0 and 0 < r[2] < len(keys)]
        text_key = f'D_DIALOGUE_EDITOR_GUEST_{template}_{actor}_ESCAPE_DIALOGUE'
        if any(keys[r[2]] == text_key.encode() for r in retreats):
            default_keys.add(text_key)
        covered = {r[4] for r in retreats}
        missing = sorted(chapters - covered)
        if 0 in covered or not missing:
            continue
        if retreats:
            _, key, line, _, _ = retreats[0]
        else:
            default_keys.add(text_key)
            encoded = text_key.encode()
            if encoded not in keys:
                if len(keys) >= 65536:
                    raise ValueError('Guest dialogue exceeds the 16-bit text row index')
                keys.append(encoded)
                added_keys.append(encoded)
            line = keys.index(encoded)
            key = next((k for k, data in actions.items() if data == rule), None)
            if key is None:
                key = next(free, None)
                if key is None:
                    raise ValueError('No free invocation ID for the guest retreat')
                actions[key] = extra_rules[key] = rule
            missing = [0]  # A new retreat follows the guest until permanent recruitment or removal.
        new_start = len(rows)
        new_block = [*block, *((0, key, line, 0, ch) for ch in missing)]
        if new_start + len(new_block) > 65536:
            raise ValueError('Guest dialogue exceeds the 16-bit block index')
        for j, (_, event, text, kind, chapter) in enumerate(new_block):
            row = (new_start if j == 0 else 0, event, text, kind, chapter)
            extra_rows[len(rows)] = LINK.pack(*row)
            rows.append(row)
        struct.pack_into('<H', sheet, 0x36, new_start)
        changed_sheets[template] = sheet
    output = localized_defaults(read, default_keys) if default_keys else {}
    if not changed_sheets:
        return output
    event_edits = {5: be.extend_rows(links, extra_rows)}
    if added_keys:
        event_edits[6] = append_line_keys(lines, added_keys)
    if extra_rules:
        event_edits[7] = append_rules(bank, groups, extra_rules)
    output[be.EVENT_DATA] = be.replace(ed, ep, event_edits)
    output[be.BATTLE] = be.replace(bd, bp, {23: sheets.replace(changed_sheets)})
    return output
