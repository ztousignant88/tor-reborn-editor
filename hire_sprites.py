"""Standing sprites for the shop-hiring status picture (Steam loader).

The game shows a class picture in the Hire screen's status panel, chosen by class
and race, so special sprites and unique-class mismatches (a hawkman Vartan shows
Canopus) never appear. The loader instead draws the offer's own standing sprite.
Battle sprites are encrypted, zipped sheets that only the battle renderer
decodes, so this module exports what the loader needs at Apply time:

    'HSPR' u32 version, u16 palette count, u16 pose count
    palettes: count x 256 RGBA colours (1024 bytes each)
    poses: count x (u16 actor, u8 family, u8 0, u32 offset)
    each pose at its offset: u16 width, u16 height, u16 pivot, u16 0,
                             width x height colour indexes (0 = transparent)

The loader looks up the offer's sheet (actor and family), colours the pose with
the sheet's palette (or the class palette) and hands it to the game as a picture.
"""

import struct

import art_registry
from class_art import read_pose
from local_game_art import battle_palettes, indexed_object
from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd, Xlce, u16

SIDECAR = 'hire-sprites.bin'
BATTLE = 'battle/battle_data_release.dat'
TABLE = 'FileTable.bin'
SPRITE_DIRECTORY = 20
MAGIC, VERSION = b'HSPR', 1


def _indexes(body, bank):
    """The standing pose (frame 0) as colour indexes, with its horizontal pivot."""
    marker = bytes(i for i in range(256) for _ in range(4))  # colour i is (i, i, i, i)
    pose, pivot = read_pose(body, bank, 0, marker)
    out = bytearray(pose.width * pose.height)
    for y in range(pose.height):
        for x in range(pose.width):
            out[y * pose.width + x] = pose[x, y][0]
    return pose.width, pose.height, pivot, bytes(out)


def build(read, characters=()):
    """`read(rel)` returns a Data file as the project sees it; `characters` adds
    project sprite registrations as (actor, 'object/<stem>.dat') pairs."""
    pack = Pakd(DatArchive.read(read(BATTLE)).pack)
    templates = Xlce(pack.entry(23))
    banks = Pakd(pack.entry(0))
    palettes = battle_palettes(pack)
    if not palettes or len(palettes) > 0xffff or any(len(p) != 1024 for p in palettes):
        raise ValueError('The battle palettes use an unsupported layout.')
    table = art_registry.parse(read(TABLE))
    paths = {e.id: e.path for d in table.directories if d.id == SPRITE_DIRECTORY for e in d.entries}
    paths.update({actor: path for actor, path in characters})

    rows = [templates.row(i) for i in range(templates.count)]
    pairs = {(u16(row, 0x3a), row[0x3c]) for row in rows if u16(row, 0x3a) in paths and row[0x3c] < len(banks)}
    # Sheets without a sprite of their own (actor 0) wear their class's sprite:
    # class row +0x90 male, +0x92 female. The loader draws these for classes
    # that have no class picture (the Templar classes, for example).
    classes = Xlce(pack.entry(14))
    class_actors = {u16(classes.row(k), at) for k in range(classes.count) for at in (0x90, 0x92)
                    if len(classes.row(k)) >= 0x94}
    families = {row[0x3c] for row in rows if u16(row, 0x3a) == 0 and row[0x3c] < len(banks)}
    pairs |= {(actor, family) for actor in class_actors if actor in paths for family in families}
    pairs = sorted(pairs)
    bodies, poses = {}, []
    for actor, family in pairs:
        try:
            if actor not in bodies:
                bodies[actor] = indexed_object(read(paths[actor]))
            w, h, pivot, pixels = _indexes(bodies[actor], banks.entry(family))
        except (OSError, ValueError, KeyError, struct.error):
            continue  # The loader keeps the class picture for sprites it can't find.
        if 0 < w <= 512 and 0 < h <= 512:
            poses.append((actor, family, w, h, pivot, pixels))

    header = MAGIC + struct.pack('<IHH', VERSION, len(palettes), len(poses))
    index_at = len(header) + 1024 * len(palettes)
    data_at = index_at + 8 * len(poses)
    index, blobs = bytearray(), bytearray()
    for actor, family, w, h, pivot, pixels in poses:
        index += struct.pack('<HBBI', actor, family, 0, data_at + len(blobs))
        blobs += struct.pack('<4H', w, h, pivot, 0) + pixels
    return header + b''.join(palettes) + bytes(index) + bytes(blobs)
