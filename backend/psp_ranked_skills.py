"""Project-owned restoration of the PSP's ranked Support skills, Steam 1.0.8."""
from pathlib import Path
import struct

from . import weapon_mods
from .art_pixels import read_overlay
from .local_game_art import rebuild_texture
from tools.menu_mods.compiler.class_text import patch_archive
from tools.menu_mods.compiler.tor_formats import Xlce

LORE = "pspLoremasterSkills"
AUGMENT = "pspAugmentSkills"
KEYS = (LORE, AUGMENT)
ART = Path(__file__).resolve().parents[1] / "web/data/mods/art/psp-ranked-skills"
FAMILIES = ("humans", "beasts", "reptiles", "dragons", "divine units", "umbra",
            "faeries", "phantoms", "golems")
ELEMENTS = ("Air", "Earth", "Lightning", "Water", "Fire", "Ice", "Light", "Dark")

# Each field supplies its two family defaults and its supported range. The same
# definitions drive browser inputs, saved settings validation and INI names.
_FIELDS = (
    ("Attack", "Attack per rank", 5, 4, 0, 100, "Added to the HP damage formula before damage modifiers."),
    ("Defense", "Defense per rank", 4, 3, 0, 100, "Subtracted from the HP damage formula before damage modifiers."),
    ("Healing", "Healing per rank", 5, 4, 0, 100, "Contribution per matching rank to the standard healing formula."),
    ("MpDamage", "MP damage per rank", 2, 2, 0, 100, "Contribution per matching rank to the standard MP damage formula."),
    ("Recruitment", "Recruitment per rank", 5, None, 0, 100, "Points subtracted from the target's effective loyalty when recruiting its family."),
    ("Cap", "Trained rank cap", 40, 40, 1, 40, "Highest rank earned with XP. Lowering this also limits combat bonuses from earlier saves."),
    ("GearExtra", "Extra ranks above cap from equipment", 4, 4, 0, 50, "Equipment can raise effective rank this many ranks above the trained cap."),
    # Enemy ranks: the enemy skill fill gives these skills rank 1. 1 = battle
    # level minus 0..spread instead (at least 1, at most the trained cap).
    ("EnemyLevel", "Enemy ranks follow enemy level", 0, 0, 0, 1, "Enemies' ranks in these skills match their level, a little lower for some (see the spread below), instead of rank 1. Ranks set above 1 in a battle's unit file are kept. Recruited units keep their rank."),
    ("EnemySpread", "Enemy rank spread below level", 2, 2, 0, 10, "Each enemy's rank is its level minus a random 0 to this many. With 2, a level 10 enemy has rank 8, 9 or 10."),
)
CONTROLS = []
VALUE_FIELDS = {}
for index, (key, prefix, title, description) in enumerate((
    (LORE, "lore", "Loremaster skills", "Nine skills match the opposing creature family for attack, defense and recruitment."),
    (AUGMENT, "augment", "Elemental Augment skills", "Eight skills match the element of the action for attack and defense."),
)):
    fields = []
    for suffix, label, lore, augment, low, high, help_text in _FIELDS:
        default = (lore, augment)[index]
        if default is None:
            continue
        setting = prefix + suffix
        fields.append((setting, label, default, low, high, help_text))
        VALUE_FIELDS[setting] = (prefix.title() + suffix, title + " / " + label, default, low, high)
    CONTROLS.append(dict(key=key, title=title, description=description, fields=fields))


def skill_row(skill, width):
    # PSP table 17: one shared level strip, level 3 on the ordinary selectors.
    # Reborn supports extended class sets in a tail appended to the skill row.
    row = bytearray(width)
    row[2], row[7] = 1, skill
    struct.pack_into("<H", row, 8, 120)
    row[12] = 24 if skill < 31 else 48
    if skill in (37, 38):
        row[13] = 32
    row[16:80] = bytes([3]) * 64
    for group, level in ((0,1), (25,255), (44,0), (62,255), (63,255)):
        row[16+group] = level
    row[102:] = bytes([255]) * (width-102)
    struct.pack_into("<H", row, 0x52, skill+14)
    row[0x54] = 3
    struct.pack_into("<HH", row, 0x5a, skill, skill)
    # Per matching action. Keep the unconditional victory XP field (+56) zero.
    struct.pack_into("<H", row, 0x62, 125)
    return bytes(row)


def enabled(settings):
    return settings[LORE] or settings[AUGMENT]


def project(read, settings):
    active = set()
    if settings[LORE]:
        active.update(range(22, 31))
    if settings[AUGMENT]:
        active.update(range(31, 39))
    if not active:
        return {}
    values = settings["pspActionValues"]
    archive, pack = weapon_mods.unpack(read(weapon_mods.BATTLE))
    skills = Xlce(pack.entry(25))
    if skills.row_size < 102 or skills.count <= 38:
        raise ValueError("Unsupported ranked skill table layout")
    edits = {}
    for skill in sorted(active):
        row = skills.row(skill)
        if not any(row[:102]):
            edits[skill] = skill_row(skill, skills.row_size)
        elif row[2] != 1 or row[7] != skill:
            raise ValueError(f"Skill {skill} already has a different use in this project")
    entries = {25: skills.replace(edits)}
    for index, suffix in ((20, "Healing"), (21, "MpDamage")):
        table = Xlce(pack.entry(index))
        if struct.unpack_from("<17h", table.row(0), 0x30) != tuple(
                n*100 for n in (*range(31,39), *range(22,31))):
            raise ValueError(f"Restored rank columns have different bindings in formula table {index}")
        row = bytearray(table.row(1))
        for i, skill in enumerate((*range(31,39), *range(22,31))):
            if skill in active:
                family = "lore" if skill < 31 else "augment"
                struct.pack_into("<h", row, 0x30+i*2, 100 * values[family + suffix])
        entries[index] = table.replace({1:row})
    result = {weapon_mods.BATTLE: archive.rebuild(weapon_mods.rebuild_pakd(pack, entries))}
    art, bank = weapon_mods.unpack(read(weapon_mods.SKILL_ART))
    textures = weapon_mods.texture_bank(art.original)
    donor = textures["icon_skill_0001"]
    additions = {}
    for skill in sorted(active):
        name = f"icon_skill_{skill:04}"
        if name not in textures:
            pixels = read_overlay((ART / (name+".png")).read_bytes(), (64,64))
            additions[name] = rebuild_texture(donor, name, pixels)
    if additions:
        arc = weapon_mods.TextureArc(bank.entry(0))
        result[weapon_mods.SKILL_ART] = art.rebuild(weapon_mods.rebuild_pakd(bank, {0:arc.append(additions)}))
    descriptions = {}
    for i, family in enumerate(FAMILIES,22):
        descriptions[i] = (f"Deal more damage to {family}, take less damage from them, "
                           "and improve recruitment of that family as rank rises.")
    for i, element in enumerate(ELEMENTS,31):
        descriptions[i] = f"Strengthens {element} attacks and reduces incoming {element} damage as rank rises."
    result[weapon_mods.ENGLISH] = patch_archive(read(weapon_mods.ENGLISH), {
        f"SKILLTEXT_LC_SKILL_{i:03}_HELP": text.encode("ascii") for i,text in descriptions.items() if i in active
    }, "SKILLTEXT_LC_SKILL_")
    return result
