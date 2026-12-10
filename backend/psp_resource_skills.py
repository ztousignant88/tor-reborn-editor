"""Project overlay for the PSP skills adapted to Reborn's resources."""

from pathlib import Path
import struct

from . import weapon_mods
from tools.menu_mods.compiler.class_text import patch_archive
from tools.menu_mods.compiler.tor_formats import Xlce


KEY = "pspResourceSkills"
DESCRIPTIONS = {
    90: ("Brimstone", "Resets MP in an area and may inflict Envenomed."),
    163: ("Drain Power", "Steals temporary beneficial statuses from one enemy."),
    568: ("HP Infusion", "Spend all current MP to restore 3 HP per MP spent, up to max HP."),
    569: ("MP Infusion", "Spend 25% of max HP to restore 25% of max MP. Requires enough HP to survive."),
}
INFUSIONS = {288: 568, 289: 569}
BOOKS = {240: (90, 241), 313: (163, 312)}
RUNTIME_TAG = 0x5350
SPELL_RECIPE = Path(__file__).resolve().parents[1] / "web/data/mods/psp-spells.json"


def effect_rows(effects, operations, read=None):
    effect_edits = {}
    # Use the stock area gas and dark missile targeting and animation sequences.
    # Infusions use the native self-targeted action layout.
    for ident, donor, process in operations:
        if any(effects.row(ident)):
            raise ValueError(f"Experimental PSP resource skills need unused ability slot {ident}"
                             + (weapon_mods.slot_in_use(read, "effect", ident) if read else "."))
        row = bytearray(effects.row(donor))
        poison = row[42:68] if ident == 90 else b""
        row[42:120] = bytes(78)
        row[42] = process
        row[47:49] = bytes((2, 100))
        if poison:
            row[2] = 5  # Fire
            struct.pack_into("<H", row, 8, 30)
            row[68:94] = poison
            row[70] = 16  # Envenomed
        else:
            struct.pack_into("<H", row, 44, RUNTIME_TAG)
        if ident in INFUSIONS.values():
            struct.pack_into("<HB", row, 0xaa, ident - 280, 2)
        row[36] = 1  # Keep experimental operations out of automatic spell scoring.
        for offset in (22, 136, 148):
            struct.pack_into("<H", row, offset, ident)
        effect_edits[ident] = bytes(row)
    return effect_edits


def spell_text(text, restore_resource_spells):
    shadow_guard = ("Shadow Guard", "Grants Dark Attuned to multiple targets, reducing incoming Dark damage.")
    spell_descriptions = {165: shadow_guard}
    book_descriptions = {315: shadow_guard}
    if restore_resource_spells:
        spell_descriptions.update({effect: DESCRIPTIONS[effect] for effect, _ in BOOKS.values()})
        book_descriptions.update({book: DESCRIPTIONS[effect] for book, (effect, _) in BOOKS.items()})
    return _patch_text(text, (
        ("EFFECTTEXT_LC_EFFECT_", spell_descriptions),
        ("COMMODITYTEXT_LC_COMMODITY_", book_descriptions),
    ))


def _patch_text(text, categories):
    for category, records in categories:
        text = patch_archive(text, {
            f"{category}{ident:03d}_{suffix}": value.encode("ascii")
            for ident, values in records.items()
            for suffix, value in zip(("NAME", "HELP"), values)
        }, category)
    return text


def project(read, hp_per_mp=3, hp_cost=25, mp_gain=25):
    archive, pack = weapon_mods.unpack(read(weapon_mods.BATTLE))
    effects, skills = (Xlce(pack.entry(index)) for index in (16, 25))
    if effects.row_size != 180 or skills.row_size not in (102, 166):
        raise ValueError("Experimental PSP resource skills require the stock or expanded skill table")

    effect_edits = effect_rows(effects, ((568, 543, 10), (569, 543, 11)), read)
    skill_edits = {}
    for ident, effect in INFUSIONS.items():
        original = skills.row(ident)
        if any(original[:102]) or any(value not in (0, 255) for value in original[102:]):
            raise ValueError(f"Experimental PSP resource skills need unused skill slot {ident}"
                             + weapon_mods.slot_in_use(read, "skill", ident))
        row = bytearray(skills.row(262))
        row[0:16] = b"\0\0\x02" + bytes(13)
        row[16:80] = b"\xff" * 64
        row[102:] = b"\xff" * (skills.row_size - 102)
        for offset, value in ((4, effect), (8, 240 if ident == 288 else 550),
                              (82, ident), (90, ident), (92, ident)):
            struct.pack_into("<H", row, offset, value)
        skill_edits[ident] = bytes(row)

    battle = archive.rebuild(weapon_mods.rebuild_pakd(pack, {
        16: effects.replace(effect_edits), 25: skills.replace(skill_edits),
    }))
    art, bank = weapon_mods.unpack(read(weapon_mods.SKILL_ART))
    textures = weapon_mods.texture_bank(art.original)
    additions = {}
    for ident, donor in ((288, 262), (289, 783)):
        name = f"icon_skill_{ident:04d}"
        if name not in textures:
            additions[name] = weapon_mods.rename_texture(textures[f"icon_skill_{donor:04d}"], name)
    icons = art.rebuild(weapon_mods.rebuild_pakd(bank, {
        0: weapon_mods.TextureArc(bank.entry(0)).append(additions),
    })) if additions else art.original
    text = read(weapon_mods.ENGLISH)
    descriptions = {}
    descriptions[568] = ("HP Infusion", f"Spend all current MP to restore {hp_per_mp} HP per MP spent, up to max HP.")
    mp_help = (f"Spend {hp_cost}% of max HP to restore {mp_gain}% of max MP. Requires enough HP to survive."
               if hp_cost else f"Restore {mp_gain}% of max MP at no HP cost.")
    descriptions[569] = ("MP Infusion", mp_help)
    text = _patch_text(text, (
        ("EFFECTTEXT_LC_EFFECT_", descriptions),
        ("SKILLTEXT_LC_SKILL_", {skill: descriptions[effect] for skill, effect in INFUSIONS.items()}),
    ))
    return {weapon_mods.BATTLE: battle, weapon_mods.SKILL_ART: icons, weapon_mods.ENGLISH: text}
