"""Add the native Warren Report command and localized labels."""
import struct

from .ai_choices_data import append_txte, append_xlce_strings, cstr, rebuild_pakd
from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd, Xlce

# Legacy Apply receipts still own this file. Remove it only on a verified upgrade.
SIDECAR = 'rival-report.bin'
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
