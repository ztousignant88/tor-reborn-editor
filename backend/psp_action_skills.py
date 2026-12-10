"""Project overlay for the experimental PSP action skills."""

from base64 import b64decode
import json
from functools import lru_cache
from pathlib import Path
import struct

from . import weapon_mods, psp_ranked_skills
from tools.menu_mods.compiler.class_text import patch_archive
from tools.menu_mods.compiler.tor_formats import Xlce, u32


KEY = "pspActionSkills"
VALUES = "pspActionValues"
VALUE_FIELDS = {
    **psp_ranked_skills.VALUE_FIELDS,
    "hpPerMp": ("HpPerMp", "HP restored per MP spent", 3, 1, 100),
    "mpInfusionHpCost": ("MpInfusionHpCost", "MP Infusion HP cost", 25, 0, 99),
    "mpInfusionMpGain": ("MpInfusionMpGain", "MP Infusion MP restored", 25, 1, 100),
    "gluttonyMp": ("GluttonyMp", "Gluttony MP restored", 30, 1, 9999),
    "sneakAttackBonus": ("SneakAttackBonus", "Sneak Attack damage bonus", 50, 0, 500),
}
SIDECAR = "psp-action-obstacles.bin"
RECIPE = Path(__file__).resolve().parents[1] / "tools/psp_action_skills/recipe.json"
ATLAS_TEMPLATE = "bg/bg003_01_c0_t00.dat"


@lru_cache(maxsize=1)
def recipe():
    return json.loads(RECIPE.read_bytes())


def values(settings):
    incoming = settings.get(VALUES, {})
    if not isinstance(incoming, dict) or incoming.keys() - VALUE_FIELDS.keys():
        raise ValueError("Invalid PSP action skill values")
    result = {}
    for key, (_, label, default, minimum, maximum) in VALUE_FIELDS.items():
        value = incoming.get(key, default)
        if type(value) is not int or not minimum <= value <= maximum:
            raise ValueError(f"{label} must be a whole number from {minimum} to {maximum}")
        result[key] = value
    return result


def value_ini(value):
    return "\r\n[PSPActionValues]\r\n" + "".join(
        f"{name}={value[key]}\r\n" for key, (name, *_) in VALUE_FIELDS.items()
    )


def project(read, gluttony_mp=30, sneak_attack_bonus=50):
    archive, pack = weapon_mods.unpack(read(weapon_mods.BATTLE))
    effects, skills = (Xlce(pack.entry(i)) for i in (16, 25))
    if effects.row_size != 180 or skills.row_size not in (102, 166):
        raise ValueError("Experimental PSP skills require the stock or expanded skill table")
    skill_edits, effect_edits = {}, {}
    for record in recipe():
        skill, effect = record["skill"], record["effect"]
        original = skills.row(skill)
        if original[:102] != bytes.fromhex(record["original"]):
            raise ValueError(f"Experimental PSP skills need the unused skill slot {skill} for {record['name']}"
                             + weapon_mods.slot_in_use(read, "skill", skill))
        if skills.row_size == 166 and any(value not in (0, 255) for value in original[102:]):
            raise ValueError(f"Experimental PSP skills need the unused extended class permissions of skill slot {skill} for {record['name']}, "
                             "but this project set permissions there. Clear them, or turn the mod off in Integrated Mods.")
        skill_edits[skill] = bytes.fromhex(record["skillRow"]) + b"\xff" * (skills.row_size - 102)
        if record["effectRow"]:
            if any(effects.row(effect)):
                raise ValueError(f"Experimental PSP skills need the unused ability slot {effect} for {record['name']}"
                                 + weapon_mods.slot_in_use(read, "effect", effect))
            effect_edits[effect] = bytes.fromhex(record["effectRow"])
        elif effects.row(effect)[42] != 43:
            raise ValueError("Eyes of Heaven needs its original effect in ability slot 543.")
    battle = archive.rebuild(weapon_mods.rebuild_pakd(pack, {
        16: effects.replace(effect_edits), 25: skills.replace(skill_edits),
    }))
    art, bank = weapon_mods.unpack(read(weapon_mods.SKILL_ART))
    bank_textures = weapon_mods.texture_bank(art.original)
    icon_arc = weapon_mods.TextureArc(bank.entry(0))
    resources = {resource.name: resource for resource in icon_arc.resources}
    additions, upgrades = {}, {}
    for record in recipe():
        name = f"icon_skill_{record['skill']:04d}"
        current = bank_textures.get(name)
        if current is not None and not record.get("iconPixels"):
            continue
        donor = bank_textures[f"icon_skill_{record['icon']:04d}"]
        fallback = weapon_mods.rename_texture(donor, name)
        pixels = record.get("iconPixels")
        replacement = weapon_mods.make_btx(donor, name, b64decode(pixels, validate=True)) if pixels else fallback
        if current is None:
            additions[name] = replacement
        elif current == fallback and replacement != current:
            index = resources[name].index
            offset = u32(icon_arc.data, 48 + 4 * index) + 32
            upgrades[offset] = replacement
    textures = bytearray(icon_arc.data)
    for offset, replacement in upgrades.items():
        textures[offset:offset + len(replacement)] = replacement
    icons = art.rebuild(weapon_mods.rebuild_pakd(bank, {
        0: weapon_mods.TextureArc(bytes(textures)).append(additions),
    })) if additions or upgrades else art.original
    text = read(weapon_mods.ENGLISH)
    gluttony_help = f"Consume a Jack-o'-Lantern to restore up to {gluttony_mp} MP.".encode("ascii")
    sneak_help = f"Deal {sneak_attack_bonus}% more damage with a melee attack from behind.".encode("ascii")
    for category, descriptions in (
        ("EFFECTTEXT_LC_EFFECT_", {510: sneak_help, 543: b"Show the battle EXP recorded from enemy defeats.",
                                   563: gluttony_help}),
        ("SKILLTEXT_LC_SKILL_", {230: sneak_help, 263: b"Show the battle EXP recorded from enemy defeats.",
                                 283: gluttony_help}),
    ):
        text = patch_archive(text, {f"{category}{i:03d}_HELP": v for i, v in descriptions.items()}, category)
    return {weapon_mods.BATTLE: battle, weapon_mods.SKILL_ART: icons, weapon_mods.ENGLISH: text}


def atlases(read):
    """Make the two game-native BTX textures from the user's game archives."""
    _, battle = weapon_mods.unpack(read(weapon_mods.BATTLE))
    _, map_pack = weapon_mods.unpack(read(ATLAS_TEMPLATE))
    bank = battle.entry(2)
    template = next((map_pack.entry(i) for i in range(1, len(map_pack))
                     if len(map_pack.entry(i)) == 16480 and map_pack.entry(i).startswith(b"btx\0")), None)
    if template is None or u32(template, 0x18) != 80 or u32(template, 0x24) != 52:
        raise ValueError("Experimental PSP skills could not locate the stock map texture template.")
    result = []
    template_name = template[52:80].split(b"\0", 1)[0]
    stem, separator, suffix = template_name.partition(b"_Mapobj")
    if not separator or len(suffix) < 2:
        raise ValueError("Experimental PSP skills could not identify the stock map texture format.")
    for ident, name in ((37, b"barricade"), (38, b"pumpkin")):
        offset = bank.find(name + b"\0") - 52
        if (offset < 0 or bank[offset:offset + 4] != b"btx\0" or
                struct.unpack_from("<HH", bank, offset + 8) != (128, 128) or bank[offset + 16] != 13 or
                u32(bank, offset + 0x24) != 52):
            raise ValueError(f"Experimental PSP skills could not find the stock {name.decode()} texture.")
        pixels = offset + u32(bank, offset + 0x18)
        texture = bytearray(template)
        texture_name = stem + separator + str(ident).encode("ascii") + suffix[2:]
        texture[52:80] = texture_name.ljust(28, b"\0")
        texture[80:16464] = bank[pixels:pixels + 16384]
        if len(texture) != 16480:
            raise ValueError("Experimental PSP obstacle texture is truncated.")
        result.append(texture)
    return b"".join(result)
