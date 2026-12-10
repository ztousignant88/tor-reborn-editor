"""Project-owned PSP weapon and armor rank bonuses."""
from collections import Counter
from functools import lru_cache
from pathlib import Path
import json
import struct

from . import item_text, psp_ranked_skills, weapon_mods
from tools.menu_mods.compiler.class_text import patch_archive, read_archive
from tools.menu_mods.compiler.tor_formats import Xlce

LORE = "pspLoreEquipment"
AUGMENT = "pspAugmentEquipment"
PARENTS = {LORE: psp_ranked_skills.LORE, AUGMENT: psp_ranked_skills.AUGMENT}
LABELS = {LORE: "Loremaster equipment bonuses", AUGMENT: "Elemental Augment equipment bonuses"}
RECIPE = Path(__file__).resolve().parents[1] / "web/data/mods/psp-equipment-ranks.json"
RANK = struct.Struct("<HB")
WORD = struct.Struct("<H")


@lru_cache(maxsize=1)
def items():
    return json.loads(RECIPE.read_bytes())


def help_key(index):
    return f"ARMSTEXT_LC_ARMS_{index:03}_HELP"


def bonus_text(text, item):
    def label(skill):
        return text[f"SKILLTEXT_LC_SKILL_{skill:03}_NAME"]
    prefix = label(item["skill"]) + f" +{item['rank']}. ".encode("ascii")
    if "proficiency" in item:
        prefix += label(item["proficiency"]) + b" +30. "
    return prefix


def remove_test_bonus(rows, text, item):
    # The early Ignis project baked the bonus and English help into its source.
    # Recognize its edits before generating either family from the project settings.
    row = rows[item["item"]]
    old_key = help_key(item["testHelp"])
    if WORD.unpack_from(row, 0x62)[0] != item["testHelp"]:
        return
    prefix = bonus_text(text, item)
    if not text.get(old_key, b"").startswith(prefix):
        return
    if "proficiency" not in item and RANK.unpack_from(row, 0x4c) == (item["skill"], item["rank"]):
        RANK.pack_into(row, 0x4c, 0, 0)
    body = text[old_key][len(prefix):]
    if item["testHelp"] == item["help"] or body != text.get(help_key(item["help"]), b""):
        # A modder may have edited the separate copy of the description.
        text[old_key] = body
    else:
        # All redirected destinations were empty before the test. The original
        # description still exists at the item's source help reference.
        WORD.pack_into(row, 0x62, item["help"])
        text[old_key] = b""


def project(read, settings, languages, legacy_test=False):
    archive, pack = weapon_mods.unpack(read(weapon_mods.BATTLE))
    arms, keys = Xlce(pack.entry(11)), Xlce(pack.entry(35))
    original_en = read(weapon_mods.ENGLISH)
    original_text = read_archive(original_en)
    text = dict(original_text)
    if arms.row_size < 0x92 or arms.count <= max(i["item"] for i in items()):
        raise ValueError("Unsupported PSP equipment table layout")
    rows = [bytearray(arms.row(i)) for i in range(arms.count)]
    candidates = [i for i in items() if rows[i["item"]][2]
                  and WORD.unpack_from(rows[i["item"]], 0x86)[0] == i["item"]]
    if legacy_test:
        # Strip prefixes from the original descriptions before comparing redirected copies.
        for item in sorted(candidates, key=lambda entry: entry["help"] != entry["testHelp"]):
            remove_test_bonus(rows, text, item)

    base_text = dict(text)
    translations = {}
    for path in languages:
        if path != weapon_mods.ENGLISH:
            data = read(path)
            translations[path] = (data, read_archive(data), {})
    def blank_help(index):
        key = help_key(index)
        return not text.get(key) and all(not loc.get(key) for _,loc,_ in translations.values())
    uses = Counter(WORD.unpack_from(row, 0x62)[0] for row in rows if row[2])
    reserved = set()
    # A few stock equipment variants share help. Keep the alternate reference
    # stable across family switches and leave custom items and translations intact.
    preferred = {i["testHelp"] for i in items()}
    def free_slot(index):
        return (index < min(len(rows), keys.count) and not rows[index][2]
                and not uses[index] and index not in reserved and blank_help(index)
                and item_text._row_keys(keys, index)[1] == help_key(index).encode("ascii"))
    spare = (i for i in range(687, min(len(rows), keys.count)) if i not in preferred)
    for item in candidates:
        skill = item["skill"]
        if not settings[LORE if skill < 31 else AUGMENT]:
            continue
        ident = item["item"]
        row = rows[ident]
        old = RANK.unpack_from(row, 0x4c)
        if "proficiency" in item and old == (item["proficiency"], 30):
            label_item = item
        elif old in ((0, 0), (skill, item["rank"])):
            RANK.pack_into(row, 0x4c, skill, item["rank"])
            label_item = {"skill": skill, "rank": item["rank"]}
        else:
            continue
        src = WORD.unpack_from(row, 0x62)[0]
        if src and uses[src] == 1:
            dest = src
        elif not uses[ident] and ident not in reserved and blank_help(ident):
            dest = ident
        elif free_slot(item["testHelp"]):
            dest = item["testHelp"]
        else:
            dest = next((i for i in spare if free_slot(i)), None)
            if dest is None:
                raise ValueError(f"No unused equipment help entry for PSP item {ident}")
        reserved.add(dest)
        key = help_key(dest)
        description = base_text.get(help_key(src), b"")
        for _, loc, changed in translations.values():
            localized_bonus = bonus_text(loc, label_item)
            original = loc.get(help_key(src), b"")
            changed[key] = original if original.startswith(localized_bonus) else localized_bonus + original
        prefix = bonus_text(text, label_item)
        text[key] = description if description.startswith(prefix) else prefix + description
        WORD.pack_into(row, 0x62, dest)

    edits = {i: bytes(row) for i,row in enumerate(rows) if row != arms.row(i)}
    changed_text = {key: value for key,value in text.items() if value != original_text.get(key, b"")}
    result = {}
    if edits:
        result[weapon_mods.BATTLE] = archive.rebuild(weapon_mods.rebuild_pakd(pack, {11: arms.replace(edits)}))
    if changed_text:
        result[weapon_mods.ENGLISH] = patch_archive(original_en, changed_text, "ARMSTEXT_LC_ARMS_")
    for path, (data, _, changed) in translations.items():
        if changed:
            result[path] = patch_archive(data, changed, "ARMSTEXT_LC_ARMS_")
    return result
