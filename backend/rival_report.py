"""Build the Warren Report from the selected game's portraits and sprite sheets."""
from functools import lru_cache
from pathlib import Path
import hashlib
import re
import struct
import zlib
from threading import Lock

from . import art_registry
from .ai_choices_data import append_txte, append_xlce_strings, cstr, rebuild_pakd
from .class_art import read_pose
from .local_game_art import battle_palettes, encode_pixels, indexed_object, rename_texture
from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd, Xlce

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'tools/menu_mods/art'
SIDECAR = 'rival-report.bin'
# The figure in each large unit's pose bank is independent of its faction.
BANK = {24:7, 26:8, 36:2, 37:1, 38:3, 39:1, 40:1, 41:1, 42:4, 43:5,
        52:8, 53:8, 54:8, 55:8, 57:7, 63:9, 92:6}


def _portrait(blob, key):
    packed = Pakd(DatArchive.read(blob).pack).entry(1)
    size = struct.unpack_from('<I', packed, 8)[0]
    bits = packed[13] & 31
    if packed[:4] != b'ashg' or size not in (262208, 262224) or not 0 < bits < 16:
        raise ValueError(f'Unsupported portrait {key} for the Warren Report')
    src = memoryview(packed)
    dst = bytearray()
    pos = 16
    mask = (1 << bits) - 1
    while len(dst) < size:
        op = src[pos]
        pos += 1
        if op < 128:
            if not op:
                raise ValueError('Empty portrait run')
            dst.extend(src[pos:pos+op])
            pos += op
        else:
            word = ((op & 127) << 8) | src[pos]
            pos += 1
            back, count = (word & mask)+1, (word >> bits)+3
            if back > len(dst):
                raise ValueError('Invalid portrait reference')
            start = len(dst)-back
            if count <= back:
                dst.extend(dst[start:start+count])
            else:
                dst.extend((dst[start:]*((count+back-1)//back))[:count])
    header = size-512*512
    if (len(dst) != size or dst[:4] != b'btx\0' or dst[16] != 13
            or struct.unpack_from('<HH', dst, 8) != (512,512)
            or struct.unpack_from('<I', dst, 24)[0] != header):
        raise ValueError('Invalid Warren Report portrait')
    return rename_texture(bytes(dst), f'rvb{key}' if header == 64 else f'rv_bust_{key}')


@lru_cache(maxsize=2)
def _shadow(width):
    raw = zlib.decompress((ART/f'rival-shadow-{width}.z').read_bytes())
    return list(struct.iter_unpack('4B', raw))


def _pose(out, body, bank, palette, width, phase):
    frame = ((1,0,2,14) if width == 136 else (2,0,1,14))[phase]
    pose, pivot = read_pose(body, bank, frame, palette)
    pixels = _shadow(width).copy()
    for i, rgba in enumerate(pose.pixels):
        if not rgba[3]:
            continue
        y, x = divmod(i, pose.width)
        x, y = width//2+pivot-x-1, y+8
        if 0 <= x < width and 0 <= y < 144:
            ix = y*width+x
            if rgba[3] == 255:
                pixels[ix] = rgba
            else:
                old = pixels[ix]
                a, b = rgba[3]*255, old[3]*(255-rgba[3])
                pixels[ix] = tuple((rgba[k]*a+old[k]*b+(a+b)//2)//(a+b) for k in range(3))+((a+b+127)//255,)
    for row in range(0, width*144, 4*width):
        for i in range(row, row+width, 4):
            out.extend(encode_pixels(tuple(pixels[i:i+4]+pixels[i+width:i+width+4]+
                       pixels[i+2*width:i+2*width+4]+pixels[i+3*width:i+3*width+4])))


# A preview and its subsequent Apply use the same content. Keep just the
# most recent build and reuse an owned installed bank across editor restarts.
_lock = Lock()
_recent = None


def artwork(read, current=None, ini=None):
    with _lock:
        return _artwork(read, current, ini or b'')


def _artwork(read, current, ini):
    global _recent
    # The C index is also the packing order. No full game art in the editor ZIP.
    layout = (ROOT/'loader-source/steam/modules/rival_folio.inc').read_text('ascii')
    size = int(re.search(r'RH_ART_SIZE (\d+)u', layout)[1])
    rows = [tuple(map(int, row.split(','))) for row in re.findall(r'\{(\d+(?:,\d+){5})\}', layout)]
    paths = {(d.id, e.id):e.path for d in art_registry.parse(read('FileTable.bin')).directories
             if d.id in (20,30) for e in d.entries}
    battle = Pakd(DatArchive.read(read('battle/battle_data_release.dat')).pack)
    banks = Pakd(battle.entry(0))
    palettes = battle_palettes(battle)
    out = bytearray((ART/'rival-lettering.bin').read_bytes())

    digest = hashlib.sha256(layout.encode('ascii')+out)
    for bank in sorted({0,*BANK.values()}):
        digest.update(banks.entry(bank))
    for index in sorted({c for a,c,*_ in rows if a}):
        digest.update(palettes[index])
    files = {}
    for actor, index, phase, *_ in rows:
        if not actor and phase < 2:
            continue
        key = (20,actor) if actor else (30,index)
        if key not in files:
            files[key] = read(paths[key])
            digest.update(hashlib.sha256(files[key]).digest())
    prefix = b'\r\n[RivalReport]\r\nSource='+digest.hexdigest().encode('ascii')+b'\r\nChecksum='
    if current and len(current) == size and prefix in ini:
        value = ini.split(prefix,1)[1].split(b'\r\n',1)[0]
        if value.isdigit() and int(value) <= 0xffffffff:
            return prefix+value+b'\r\n',current
    if _recent and _recent[0].startswith(prefix):
        return _recent

    @lru_cache(maxsize=8)
    def sheet(actor):
        return indexed_object(files[20,actor])

    for actor, index, phase, w, h, offset in rows:
        if not actor and phase < 2:
            continue
        if len(out) != offset:
            raise ValueError('Warren Report artwork and loader have different layouts')
        if actor:
            _pose(out, sheet(actor), banks.entry(BANK.get(actor,0)), palettes[index], w, phase)
        else:
            out.extend(_portrait(files[30,index], index))
    if len(out) != size:
        raise ValueError('Incomplete Warren Report artwork')
    if hashlib.sha256(out).hexdigest() == '326e853a8ddad8e45493645f2d9dc1ef5a1c0ee989f0ee127fa14fceecdb19c3':
        checksum = int(re.search(r'RH_ART_SUM 0x([0-9a-f]+)u', layout)[1], 16)
    else:
        # A project may supply a different palette or sprite.
        checksum = 2166136261
        for b in out:
            checksum = ((checksum ^ b)*16777619)&0xffffffff
    _recent = prefix+str(checksum).encode('ascii')+b'\r\n',bytes(out)
    return _recent


MENU = 'menu/menu_data.dat'
LANGUAGES = ('en-us','ja-jp','fr-fr','de-de','es-es','ko-kr','zh-cn','zh-tw')
TEXTS = tuple(f'localize/LocalizeText_{lang}.dat' for lang in LANGUAGES)
PATHS = (MENU, *TEXTS)
LABEL = b'COMMAND_LC_COMMAND_NAME_WR_RIVALS_NAME'
HELP = b'COMMAND_LC_COMMAND_NAME_WR_RIVALS_TEXT'
HINT = b'Read accounts of foes who have crossed your path more than once.'


def _menu(blob):
    archive = DatArchive.read(blob)
    menu = Pakd(archive.pack)
    labels, commands, icons = (Xlce(menu.entry(i)) for i in (7,20,89))
    if (labels.row_size,commands.row_size,icons.row_size) != (16,24,4) or icons.row(158) != struct.pack('<I',116):
        raise ValueError('Unsupported Warren Report menu format')
    row = struct.pack('<I',9086)
    for i in range(icons.count):
        if icons.row(i) != row:
            continue
        for n in (614,616):
            if commands.count <= n:
                continue
            text, icon = struct.unpack_from('<HH',commands.row(n))
            if icon == i and text == 7599+n-614 and text-7000 < labels.count:
                keys = tuple(cstr(labels.data,p) for p in struct.unpack('<QQ', labels.row(text-7000)))
                if keys == (LABEL,HELP):
                    return blob
        raise ValueError('Another mod already uses Warren Report icon 9086')
    if (labels.count,commands.count) not in ((599,614),(601,616)):
        raise ValueError('Another mod changed the Warren Report command table')
    end = icons.header+icons.count*4
    expanded = bytearray(icons.data[:end]+row+icons.data[end:])
    struct.pack_into('<I',expanded,4,icons.count+1)
    return archive.rebuild(rebuild_pakd(menu,{
        7:append_xlce_strings(labels.data,[{0:LABEL,8:HELP}],[0,8]),
        20:append_xlce_strings(commands.data,[{0:7000+labels.count,2:icons.count,8:b'',16:b''}],[8,16]),
        89:bytes(expanded)
    }))


def project(read):
    # Keep the common texture bank intact, including Options. The loader
    # binds the crossed blades only while drawing the report command.
    output = {MENU:_menu(read(MENU))}
    for rel in TEXTS:
        blob = read(rel)
        archive = DatArchive.read(blob)
        pack = Pakd(archive.pack)
        text = pack.entry(40)
        magic,n,off,step = struct.unpack_from('<4sIII', text)
        if magic != b'txte' or step != 32:
            raise ValueError('Unsupported command text in '+rel)
        existing = {cstr(text,k):cstr(text,v) for k,v in
                    (struct.unpack_from('<QQ',text,off+i*step) for i in range(n))}
        values = [(LABEL,b'Rivals'),(HELP,HINT)]
        if any(k in existing and existing[k] != v for k,v in values):
            raise ValueError('Warren Report command text conflict in '+rel)
        missing = [(k,v) for k,v in values if k not in existing]
        output[rel] = archive.rebuild(rebuild_pakd(pack,{40:append_txte(text,missing)})) if missing else blob
    return output
