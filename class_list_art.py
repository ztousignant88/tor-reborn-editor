"""Generate a private class-list picture and face from a saved project sprite."""

import json
import re
import struct

from class_art import ARCHIVE, ROOT, read_pose, standing_picture
from integrated_content import rebuild_textures, textures
from local_game_art import battle_palettes, decode_texture, indexed_object, rebuild_texture, texture_bank
from tools.menu_mods.compiler.spell_icons import TextureArc, replace_single_pak
from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd, Xlce, u16

BATTLE = 'battle/battle_data_release.dat'
FIRST_ICON, NONE = 197, 255
ICON_COLUMNS = slice(0x98, 0xa8)
ICON_NAME = re.compile(r'com_class00_(?:unit|face)(\d{4})_\d+')


def icon_ids(names):
    return {int(match[1]) for name in names if (match := ICON_NAME.fullmatch(name))}


def icon_names(ident):
    return (f'com_class00_unit{ident:04}_00', f'com_class00_face{ident:04}_00')


def build(battle, saved_art, visible_art, body, character, class_id):
    archive = DatArchive.read(battle)
    pack = Pakd(archive.pack)
    classes, templates = (Xlce(pack.entry(i)) for i in (14, 23))
    if (classes.row_size, templates.row_size) != (208, 84):
        raise ValueError('The class or character table uses an unsupported layout.')
    sheet_id = character['template']
    if not 0 < class_id < classes.count or not 0 < sheet_id < templates.count:
        raise ValueError('The selected class or character sheet is outside the current project.')
    sheet, klass = templates.row(sheet_id), classes.row(class_id)
    if u16(sheet, 0x3a) != character['actor']:
        raise ValueError('The selected sheet points to a different sprite. Save its character settings first.')
    race, sex = sheet[0x39], sheet[3]
    if not 1 <= race <= 12 or (race == 1 and sex not in (0, 1)):
        raise ValueError('The selected character has no supported class-list icon column.')
    variant = sex if race == 1 else race
    column = ICON_COLUMNS.start + (0 if klass[0x58] else variant)

    family = sheet[0x3c]
    palettes = battle_palettes(pack)
    palette = sheet[0x3d]
    if palette == 255:
        palette = klass[0x94]
    if palette >= len(palettes):
        palette = 0
    pose, pivot = read_pose(indexed_object(body), Pakd(pack.entry(0)).entry(family), 0, palettes[palette])
    bounds = pose.bounds()
    if bounds is None:
        raise ValueError('The selected character’s standing sprite is empty.')
    left, top, right, bottom = bounds

    art_archive = DatArchive.read(saved_art)
    art_pack = Pakd(art_archive.pack)
    arc = TextureArc(art_pack.entry(0))
    base = texture_bank(saved_art)
    occupied = icon_ids(base)
    if visible_art != saved_art:
        occupied.update(icon_ids(texture_bank(visible_art)))
    reserved = icon_ids(r['name'] for r in json.loads((ROOT/'art-sources.json').read_bytes()))
    references = [value for i in range(classes.count) for value in classes.row(i)[ICON_COLUMNS]]
    current = klass[column]
    reuse = (FIRST_ICON <= current < NONE and current not in reserved and
             references.count(current) == 1 and all(name in base for name in icon_names(current)))
    if reuse:
        icon = donor = current
    else:
        icon = next((i for i in range(FIRST_ICON, NONE) if i not in occupied | reserved and i not in references), None)
        if icon is None:
            raise ValueError('All 58 class-list artwork slots are in use.')
        donor = 6 if family else 35 if sex == 1 else 17

    unit, face = (base[name] for name in icon_names(donor))
    w, h = struct.unpack_from('<HH', unit, 8)
    foot = decode_texture(unit).bounds()[3]
    scale = min(1, (w / 2 - 2) / max(1, pivot - left, right - pivot), (foot - 2) / (bottom - top))
    standing = standing_picture(pose, pivot, w, h, scale, foot)
    head = pose.crop((0, top, pose.width, min(bottom, top + 36))).bounds()
    face_center = (head[0] + head[2]) / 2
    face_art = pose.sample(64, 64, face_center - 32, top - 4, 1)
    new_unit, new_face = icon_names(icon)
    output = {new_unit: rebuild_texture(unit, new_unit, standing),
              new_face: rebuild_texture(face, new_face, face_art)}
    if reuse:
        replacements = textures(arc)
        for name, btx in output.items():
            existing = replacements[name]
            replacements[name] = existing[:32] + btx + existing[32 + len(btx):]
        art = rebuild_textures(arc, replacements)
    else:
        art = arc.append(output)
    new_art = art_archive.rebuild(replace_single_pak(art_pack, art))
    updated = bytearray(klass)
    updated[column] = icon
    new_battle = archive.rebuild(pack.replace({14: classes.replace({class_id: bytes(updated)})}))
    return new_battle, new_art, icon
