"""Finish a class import inside the art project's existing staging transaction."""

from . import class_list_art
from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd, Xlce, u16


def add_picture(config, spec, changes, characters, content, read):
    if not isinstance(spec, dict) or any(type(spec.get(k)) is not int for k in ('classId', 'template')):
        raise ValueError('Choose a class and project appearance for the class picture.')
    character = next((c for c in [*characters, *config.custom_characters()] if c['template'] == spec['template']), None)
    if character is None:
        raise ValueError('The selected project appearance is unavailable.')
    staged = {rel: data for rel, _, data in changes}
    battle_path, art_path = class_list_art.BATTLE, class_list_art.ARCHIVE
    if battle_path not in staged or art_path in staged:
        raise ValueError('Expected one new class table and a separately generated class picture.')
    klass = spec['classId']
    original = content.get(battle_path)
    if original is None:
        original = config.read_editable(config.resolve(battle_path))
    def class_row(battle):
        return Xlce(Pakd(DatArchive.read(battle).pack).entry(14)).row(klass)
    old = class_row(original)
    blank = bytearray(208)
    blank[0x51] = 63
    blank[0x98:0xa9] = bytes([255]) * 17
    blank[0xb2:0xb6] = klass.to_bytes(2, 'little') * 2
    row = class_row(staged[battle_path])
    if old != blank or any(u16(row, at) != character['actor'] for at in (0x90, 0x92)):
        raise ValueError('The selected class slot or appearance changed. Rebuild the preview.')
    body_path = 'object/' + character['stem'] + '.dat'
    body = staged.get(body_path)
    if body is None:
        body = config.read_editable(config.resolve(body_path))
    raw = read(art_path) if art_path in content else config.read_editable(config.resolve(art_path))
    battle, art, icon = class_list_art.build(staged[battle_path], raw, content.get(art_path, raw), body, character, klass)
    archive = DatArchive.read(battle)
    pack = Pakd(archive.pack)
    table = Xlce(pack.entry(14))
    linked = bytearray(table.row(klass))
    # One supplied appearance serves both sexes and each populated race column.
    for at in range(0x98, 0xa5):
        if at < 0x9a or linked[at] != 255:
            linked[at] = icon
    battle = archive.rebuild(pack.replace({14: table.replace({klass: bytes(linked)})}))
    return [(rel, path, battle if rel == battle_path else data) for rel, path, data in changes] + [
        (art_path, config.resolve(art_path), art)
    ]
