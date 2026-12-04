"""Bug fix: generic units in classes made only for special characters.

A unit's battle sprite and portrait come from its character sheet when the sheet
has its own, and otherwise from its class: sprite at class row +0x90 (male) and
+0x92 (female), and a portrait per clan at +0x68 to +0x83 (seven clans, male then
female). Classes built for named characters (Death Knight, Dark Bishop, the Knight
Commanders, Blackmoor and others) leave these empty because their story units
always bring their own. A generic sheet put in one of them (through hiring, class
change or battle data) has nothing to show, and the game crashes building it (for
hiring, as the shop opens).

Each such class borrows the body of the character it was made for: the sprite and,
when the class has no portraits, the portrait of the character sheet the stock
battles use in that class (most often; ties go to the sprite more sheets share, so
Death Knight wears the Noble Knight look of Leonar). Only empty fields are filled:
named characters, units with their own sprite and classes that already have a body
are unchanged, and each class keeps its palette. Classes no battle uses are left
alone, so the editor keeps refusing generic choices in them.
"""
from .class_change import BATTLE, DatArchive, Pakd, Xlce
from tools.menu_mods.compiler.tor_formats import u16

KEY = 'genericClassBodies'
SPRITES = slice(0x90, 0x94)
PORTRAITS = slice(0x68, 0x84)
SHEET_SPRITE, SHEET_PORTRAIT = 0x3a, 0x40

# class -> the character sheet the stock battles (battle/entry/*.dat) use in it.
# Dark Lord 2 (77) is left out: its sheet wears the XL Dorgalua sprite, which
# crashes the game on recruited units (see the XL Dorgalua fix).
DONORS = {
    56: 4, 57: 5, 58: 6, 59: 8, 61: 13, 62: 28, 63: 34,               # playable special classes
    64: 57, 65: 52, 66: 53, 67: 54, 68: 55, 69: 56, 70: 30, 71: 58,   # Knight Commanders
    165: 57, 166: 52, 167: 53, 168: 54, 169: 55, 170: 56, 172: 58,
    72: 51, 173: 51,                                                  # Death Templar (Lanselot Tartaros)
    73: 60, 74: 70, 75: 46, 76: 59, 78: 66,                           # Dark Bishop, Assassin, Death Knight, Dark Lord 1, Revenant
    98: 241, 99: 244, 100: 246, 101: 241, 102: 254, 103: 152,         # villagers, Hanged Man, Spectre
    247: 110,                                                         # Blackmoor
}


def changes(classes, templates):
    """The class rows this fix fills, as {class: new row}."""
    if classes.row_size < 0x94 or templates.row_size < SHEET_PORTRAIT + 2:
        raise ValueError('The class or character table uses an unsupported layout.')
    result = {}
    for klass, ident in DONORS.items():
        if klass >= classes.count or ident >= templates.count:
            continue
        row, sheet = classes.row(klass), templates.row(ident)
        sprite, portrait = u16(sheet, SHEET_SPRITE), u16(sheet, SHEET_PORTRAIT)
        if not any(row) or any(row[SPRITES]) or not sprite:
            continue
        new = bytearray(row)
        new[SPRITES] = sprite.to_bytes(2, 'little') * 2
        if not any(row[PORTRAITS]) and portrait:
            new[PORTRAITS] = portrait.to_bytes(2, 'little') * 14
        result[klass] = bytes(new)
    return result


def build(battle_data):
    archive = DatArchive.read(battle_data)
    pack = Pakd(archive.pack)
    classes, templates = Xlce(pack.entry(14)), Xlce(pack.entry(23))
    filled = changes(classes, templates)
    if not filled:
        return battle_data
    return archive.rebuild(pack.replace({14: classes.replace(filled)}))
