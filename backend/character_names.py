"""Dialogue speaker names for project characters and custom unit names.

A dialogue line's name comes from its message row's speaker number. The game
reads event/event_data.dat entry 1 (24-byte rows: u64 id, -> name key,
-> victory-condition name key) by row position: the Steam 1.0.8 readers at
0x30D41A, 0x3456B8 and 0x35908B compute head + size * speaker with no bound or
id search, and stock lines already use speakers 256-261 by position. Stock has
262 rows, so Apply appends rows:

- 262-329: editor-made unit names 155-222 (speaker = unit name + 107). Their
  stock character-name numbers belong to unrelated people ("Drunken Man").
- the character sheet number of each project character (512 and up), which is
  what the cutscene cast and its message rows already hold.

Rows in between point at the blank stock name. The texts go into entry 3 of
all eight LocalizeText files. Nothing is stored in the project: Apply rebuilds
the rows from the project's characters and unit names every time.
"""
import re
import struct

from . import art_registry
from .ai_choices_data import cstr, rebuild_pakd
from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd, Xlce

EVENT = 'event/event_data.dat'
LANGUAGES = ('en-us', 'ja-jp', 'fr-fr', 'de-de', 'es-es', 'ko-kr', 'zh-cn', 'zh-tw')
TEXTS = tuple(f'localize/LocalizeText_{lang}.dat' for lang in LANGUAGES)
NAMES_ENTRY = 1          # event_data speaker names
TEXT_ENTRY = 3           # LocalizeText CHARACTER_NAME keys
STOCK_ROWS = 262
UNIT_FIRST, UNIT_LAST, UNIT_OFFSET = 155, 222, 107
CHARACTER_FIRST = UNIT_LAST + UNIT_OFFSET + 1   # 330: project sheets start at 512
LIMIT = 8192
BLANK = b'CHARACTER_NAME_LC_CHRNAME_000_NAME'
_OURS = re.compile(rb'CHARACTER_NAME_LC_CHRNAME_\d{3,5}_NAME\Z')
_UNIT = re.compile(rb'UNITNAME0_LC_UNITNAME_(\d{4})_TEXT\Z')


def name_key(speaker):
    return b'CHARACTER_NAME_LC_CHRNAME_%03d_NAME' % speaker


def unit_speaker(name_id):
    return name_id + UNIT_OFFSET if UNIT_FIRST <= name_id <= UNIT_LAST else None


def clean(text):
    text = re.sub(r'[\x00-\x1f\x7f{}\uf8ff]', '', str(text)).strip()
    return text[:80]


def _texts(data):
    """{key: value} for every txte entry of a LocalizeText file, plus the parsed pack."""
    archive = DatArchive.read(data)
    pack = Pakd(archive.pack)
    return archive, pack


def _txte_values(entry, wanted=None):
    magic, n, head, step = struct.unpack_from('<4I', entry)
    if magic != int.from_bytes(b'txte', 'little') or step != 32:
        return {}
    out = {}
    for i in range(n):
        k, v = struct.unpack_from('<QQ', entry, head + i * step)
        key = cstr(entry, k)
        if wanted is None or wanted(key):
            out[key] = cstr(entry, v)
    return out


def set_txte(data, values):
    """Add or replace (key, value) pairs in a txte entry. Other rows keep their bytes."""
    magic, n, head, step = struct.unpack_from('<4I', data)
    if magic != int.from_bytes(b'txte', 'little') or step != 32:
        raise ValueError('Unsupported character name text layout')
    rows = {}
    for i in range(n):
        rows[cstr(data, struct.unpack_from('<Q', data, head + i * step)[0])] = i
    replace = [(k, v) for k, v in values if k in rows and
               cstr(data, struct.unpack_from('<Q', data, head + rows[k] * step + 8)[0]) != v]
    add = [(k, v) for k, v in values if k not in rows]
    end = head + n * step
    extra = len(add) * step
    out = bytearray(data[:end] + b'\0' * extra + data[end:])
    struct.pack_into('<I', out, 4, n + len(add))
    for i in range(n):
        for f in (0, 8, 16, 24):
            at = head + i * step + f
            old = struct.unpack_from('<Q', data, at)[0]
            if not end <= old < len(data):
                raise ValueError('Unexpected text pointer')
            struct.pack_into('<Q', out, at, old + extra)
    def string(value):
        at = len(out)
        out.extend(value + b'\0')
        return at
    for k, v in replace:
        struct.pack_into('<Q', out, head + rows[k] * step + 8, string(v))
    for i, (k, v) in enumerate(add):
        at = end + i * step
        for f, b in ((0, k), (8, v), (16, b''), (24, b'')):
            struct.pack_into('<Q', out, at + f, string(b))
    while len(out) % 16:
        out.append(0)
    check = _txte_values(bytes(out))
    for k, v in values:
        assert check.get(k) == v
    return bytes(out)


def speaker_table(entry, names):
    """Entry 1 with stock rows 0-261 kept and `names` ({row: key}) appended."""
    x = Xlce(entry)
    if x.row_size != 24 or x.count < STOCK_ROWS:
        raise ValueError('Unsupported speaker name table in ' + EVENT)
    rows = []
    for i in range(x.count):
        ident, a, b = struct.unpack('<QQQ', x.row(i))
        keys = (cstr(entry, a), cstr(entry, b))
        if i >= STOCK_ROWS:
            if not all(k == BLANK or _OURS.match(k) for k in keys):
                raise ValueError('Another mod added speaker names to ' + EVENT + '. Remove it before adding character names.')
            continue
        rows.append((ident, *keys))
    last = max(names, default=STOCK_ROWS - 1)
    if last >= LIMIT:
        raise ValueError(f'Character sheet {last} is past the speaker name limit ({LIMIT - 1})')
    for i in range(STOCK_ROWS, last + 1):
        key = names.get(i, BLANK)
        rows.append((i, key, key))
    strings, pool = {}, bytearray()
    for _, a, b in rows:
        for s in (a, b):
            if s not in strings:
                strings[s] = len(pool)
                pool.extend(s + b'\0')
    base = 16 + 24 * len(rows)
    out = bytearray(b'xlce' + struct.pack('<III', len(rows), 16, 24))
    for ident, a, b in rows:
        out += struct.pack('<QQQ', ident, base + strings[a], base + strings[b])
    out += pool
    while len(out) % 16:
        out.append(0)
    check = Xlce(bytes(out))
    for i, (ident, a, b) in enumerate(rows):
        got = struct.unpack('<QQQ', check.row(i))
        assert got[0] == ident and cstr(out, got[1]) == a and cstr(out, got[2]) == b
    return bytes(out)


def plan(characters, unit_names):
    """{speaker: {language: name bytes}} from project characters and {unit name id: {language: text}}."""
    rows = {}
    for name_id, texts in unit_names.items():
        speaker = unit_speaker(name_id)
        if speaker is not None and texts:
            rows[speaker] = texts
    for character in art_registry.characters(characters):
        template = character['template']
        name = clean(character['name']).encode('utf-8')
        if template >= CHARACTER_FIRST and name:
            rows[template] = {lang: name for lang in LANGUAGES}
    return rows


def project(read, characters):
    """Generated event_data and LocalizeText files, or {} when there is nothing to name."""
    text_files = {}
    unit_names = {}
    for lang, rel in zip(LANGUAGES, TEXTS):
        try:
            blob = read(rel)
        except FileNotFoundError:
            continue
        archive, pack = _texts(blob)
        text_files[lang] = (rel, blob, archive, pack)
        for i in range(len(pack)):
            for key, value in _txte_values(pack.entry(i), lambda k: k.startswith(b'UNITNAME0_')).items():
                m = _UNIT.match(key)
                if m and UNIT_FIRST <= int(m.group(1)) <= UNIT_LAST and value.strip():
                    unit_names.setdefault(int(m.group(1)), {})[lang] = clean(value.decode('utf-8', 'replace')).encode('utf-8')
    rows = plan(characters, unit_names)
    if not rows:
        return {}
    if 'en-us' not in text_files:
        raise ValueError('The English text file is missing')
    out = {}
    event = read(EVENT)
    archive = DatArchive.read(event)
    pack = Pakd(archive.pack)
    table = speaker_table(pack.entry(NAMES_ENTRY), {s: name_key(s) for s in rows})
    if table != pack.entry(NAMES_ENTRY):
        out[EVENT] = archive.rebuild(rebuild_pakd(pack, {NAMES_ENTRY: table}))
    for lang, (rel, blob, archive, pack) in text_files.items():
        values = []
        for speaker, texts in sorted(rows.items()):
            text = texts.get(lang) or texts.get('en-us') or next(iter(texts.values()))
            values.append((name_key(speaker), text))
        entry = pack.entry(TEXT_ENTRY)
        if not any(k.startswith(b'CHARACTER_NAME_LC_CHRNAME_') for k in _txte_values(entry)):
            raise ValueError('Unsupported character name entry in ' + rel)
        updated = set_txte(entry, values)
        if updated != entry:
            out[rel] = archive.rebuild(rebuild_pakd(pack, {TEXT_ENTRY: updated}))
    return out
