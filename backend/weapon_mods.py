"""Build reversible Proficiency II and Throw Reborn project data overlays."""

from base64 import b64decode
import hashlib
import json
from pathlib import Path
import struct
import zlib

from .ai_choices_data import rebuild_pakd
from .class_change import BATTLE, MENU
from .modprep_groups import GROUP_START
from tools.menu_mods.compiler.class_text import Txte
from tools.menu_mods.compiler.spell_icons import TextureArc, make_btx
from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd, Xlce
from .save_editor import mod_removal_saves
from .local_game_art import rename_texture, texture_bank

ROOT = Path(__file__).resolve().parents[1] / "tools/weapon_mods"
ENGLISH = "localize/LocalizeText_en-us.dat"
SKILL_ART = "menu/texture_x4/skill_icon.dat"
KEYS = ("proficiencyII", "throwReborn", "rougesReborn")
ROGUE_FILES = ("RougesReborn/steal-config.ini", "RougesReborn/enable-awards.flag",
               "RougesReborn/enable-equipment-theft.flag")
ROGUE_CLASS = 12
ROGUE_MARK = 1427
ROGUE_BALANCE = "rogueBalance"
THROW_FINISHER_BALANCE = "throwFinisherBalance"
THROW_FINISHER_FIELDS = {
    "explodingAmmo": ("Exploding Throw · Weapons per cast", 1, 1, 99),
    "thunderAmmo": ("Thunder Bolt · Weapons per cast", 1, 1, 99),
    "tripleAmmo": ("Triple Throw · Weapons per throw", 1, 1, 99),
    "tripleLimit": ("Triple Throw · Maximum throws", 3, 1, 3),
    "rainAmmo": ("Raining Throws · Weapons per target", 1, 1, 99),
    "rainLimit": ("Raining Throws · Maximum targets", 30, 1, 30),
}
ROGUE_BALANCE_GROUPS = {
    "Steal base success chance (%)": {
        "steal": ("Steal", 43, 0, 100),
        "weapon": ("Steal Weapon", 30, 0, 100),
        "armor": ("Steal Armor", 35, 0, 100),
        "shield": ("Steal Shield", 37, 0, 100),
        "helmet": ("Steal Helmet", 39, 0, 100),
        "gauntlet": ("Steal Gauntlet", 41, 0, 100),
        "boots": ("Steal Boots", 42, 0, 100),
        "accessory": ("Steal Accessory", 33, 0, 100),
        "loot": ("Steal Loot", 44, 0, 100),
        "gold": ("Steal Gold", 45, 0, 100),
    },
    "Steal modifiers and rewards": {
        "dexPerPoint": ("DEX difference per percentage point", 8, 1, 1000),
        "dexLimit": ("Maximum DEX adjustment (percentage points)", 15, 0, 100),
        "gothPerLevel": ("Goth stolen per target level", 100, 0, 99999),
    },
    "Booby Trap, Detect and Disarm": {
        "trapLevelDamage": ("Trap damage per caster level", 4, 0, 999),
        "trapDexPercent": ("Caster DEX added to trap damage (%)", 150, 0, 1000),
        "trapDamageCap": ("Maximum trap damage", 9999, 1, 9999),
        "trapHeight": ("Maximum placement or disarm height difference", 3, 0, 31),
        "detectRadius": ("Detect radius (tiles)", 128, 0, 128),
    },
}


def rogue_balance(raw=None):
    fields = {key: field for group in ROGUE_BALANCE_GROUPS.values() for key, field in group.items()}
    return balance_settings(raw, fields, "Rouges Reborn")


def balance_settings(raw, fields, title):
    if raw is None:
        raw = {}
    if not isinstance(raw, dict) or raw.keys() - fields.keys():
        raise ValueError(f"Invalid {title} balance settings")
    settings = {}
    for key, (label, default, low, high) in fields.items():
        value = raw.get(key, default)
        if type(value) is not int or not low <= value <= high:
            raise ValueError(f"{label} must be a whole number between {low} and {high}")
        settings[key] = value
    return settings


def throw_finisher_balance(raw=None):
    return balance_settings(raw, THROW_FINISHER_FIELDS, "Throw Reborn")


def throw_finisher_ini(settings):
    return "\r\n[ThrowFinisherBalance]\r\n" + "".join(
        f"{key}={value}\r\n" for key, value in settings.items()
    )


def active(value):
    return any(value[key] for key in KEYS)


def checked_file(name):
    manifest = json.loads((ROOT / "manifest.json").read_bytes())
    data = (ROOT / name).read_bytes()
    if hashlib.sha256(data).hexdigest() != manifest["files"][name]:
        raise ValueError("The bundled weapon mod does not match this editor")
    return data


def loader_hashes():
    manifest = json.loads((ROOT / "manifest.json").read_bytes())
    return tuple(manifest["files"][n] for n in ("standard.dll","throw.dll")) + tuple(manifest.get("replaces", []))


def unpack(data):
    archive = DatArchive.read(data)
    return archive, Pakd(archive.pack)


def rogue_files(value):
    if not value["rougesReborn"]:
        return {}
    config = ("[Steal]\r\nEquipmentMode=4\r\n\r\n[Testing]\r\nDenamAllStealSkills=0\r\n\r\n"
              "[Trap]\r\nEnabled=1\r\n")
    if ROGUE_BALANCE in value:
        config += "\r\n[Balance]\r\n" + "".join(
            f"{key}={amount}\r\n" for key, amount in rogue_balance(value[ROGUE_BALANCE]).items()
        )
    return {ROGUE_FILES[0]: config.encode("ascii"), **dict.fromkeys(ROGUE_FILES[1:], b"Enabled\r\n")}


def separate_trap_learning(pack, edits, trap_skills):
    """Keep traps exclusive to Rogue even when other classes share its skill set."""
    classes = Xlce(edits[14])
    skills = Xlce(edits[25])
    original_skills = Xlce(pack.entry(25))
    class_rows = {i: classes.row(i) for i in range(classes.count) if any(classes.row(i))}
    rogue_group = class_rows[ROGUE_CLASS][0x53]
    if rogue_group >= 64:
        raise ValueError("Rouges Reborn needs a native Rogue skill set before project expansions")
    shared = {i: bytearray(row) for i, row in class_rows.items()
              if i != ROGUE_CLASS and row[0x53] == rogue_group}
    spare = None
    if shared:
        occupied = {row[0x53] for row in class_rows.values()}
        # These two stock columns contain only disabled levels and the shared
        # elemental Augment skills. Preserve any project-authored learning set.
        spare = next((n for n in (63, 62) if n not in occupied and all(
            original_skills.row(i)[0x10 + n] in (0, 255) or
            (791 <= i <= 799 and original_skills.row(i)[0x10 + n] == 1)
            for i in range(original_skills.count))), None)
        if spare is None:
            def use(n):
                users = [str(i) for i, row in class_rows.items() if row[0x53] == n]
                return f"set {n} is used by class{'es' if len(users) > 1 else ''} {', '.join(users)}" if users else \
                       f"set {n} has learning levels set in the project"
            raise ValueError("Rouges Reborn needs unused skill set 62 or 63 to separate Rogue trap learning, because other classes "
                             f"share the Rogue's skill set. Now {use(63)}, and {use(62)}. Give one of them its own set again, "
                             "or turn off Rouges Reborn in Integrated Mods.")
        for row in shared.values():
            row[0x53] = spare
        edits[14] = classes.replace(shared)
    rows = {}
    for i in range(skills.count):
        row = bytearray(skills.row(i))
        if not any(row):
            continue
        if spare is not None:
            row[0x10 + spare] = 255 if i in trap_skills else row[0x10 + rogue_group]
        if i in trap_skills:
            row[0x10:0x50] = b"\xff" * 64
            row[0x10 + rogue_group] = 1
        rows[i] = row
    edits[25] = skills.replace(rows)


TABLE_NAMES = {14: "class table", 16: "effect table", 25: "skill table"}


class RowConflict(ValueError):
    """A battle-table row the mod must change no longer holds what the mod expects."""
    def __init__(self, mod, index, slot, byte=None):
        self.mod, self.index, self.slot, self.byte = mod, index, slot, byte
        where = f"{TABLE_NAMES.get(index, f'battle table {index}')} row {slot}" + (f", byte {byte}" if byte is not None else "")
        self.where = where
        super().__init__(f"{mod} conflicts with {where}")


def merge_battle(data, standard, throwing, rogues, variant, skill_name=lambda slot: None):
    archive, pack = unpack(data)
    edits = {}
    for recipe, mod in ((standard, "Proficiency II"), (throwing, "Throw Reborn"), (rogues, "Rouges Reborn")):
        for table_id, edits_by_row in recipe.get("battleRows", {}).items():
            index = int(table_id)
            table = Xlce(edits.get(index, pack.entry(index)))
            rows = {}
            for slot, edit in edits_by_row.items():
                slot = int(slot)
                if slot >= table.count:
                    raise RowConflict(mod, index, slot)
                row = table.row(slot)
                before, after = (bytes.fromhex(edit[k]) for k in ("before","after"))
                if recipe is rogues and index in (14,23):
                    # Preserve project edits to character appearance and class
                    # stats while verifying every byte this recipe owns.
                    merged = bytearray(row)
                    for at,(old,new) in enumerate(zip(before,after)):
                        if old!=new:
                            if row[at]!=old:
                                raise RowConflict(mod, index, slot, at)
                            merged[at]=new
                    rows[slot]=bytes(merged)
                else:
                    if row!=before:
                        raise RowConflict(mod, index, slot)
                    if recipe is standard and index == 25:
                        # The mod adds the skills. Class learning is set by the project.
                        after = after[:0x10] + b"\xff" * 64 + after[0x50:]
                    rows[slot]=after
            edits[index] = table.replace(rows)
    if variant:
        table = Xlce(edits[25])
        row = bytearray(table.row(variant["original"]))
        slot = variant["variant"]
        if slot >= table.count or any(table.row(slot)):
            raise ValueError(f"Thrown II needs unused skill row {slot}, but it holds {skill_name(slot) or 'another skill'}. "
                             "Move or clear that skill, or turn off Proficiency II or Throw Reborn in Integrated Mods.")
        if row[7] != variant["weaponCategory"] or struct.unpack_from("<H", row, 0x52)[0] != variant["rankBank"]:
            raise ValueError("Thrown proficiency has an unexpected rank bank")
        row[0x10:0x50] = b"\xff" * 64
        for offset in (0x5a, 0x5c):
            struct.pack_into("<H", row, offset, slot)
        edits[25] = table.replace({slot: bytes(row)})
    if trap_skills := rogues.get("rogueOnlyTrapSkills"):
        separate_trap_learning(pack, edits, trap_skills)
    index_edits = throwing.get("battleTextIndex", {})
    if index_edits:
        table = Xlce(pack.entry(35))
        raw = bytearray(table.data)
        for slot, row in index_edits.items():
            slot = int(slot)
            if table.row_size != 24 or slot >= table.count or table.row(slot) != bytes.fromhex(row["before"]):
                raise ValueError(f"Throw Reborn conflicts with battle text index {slot}: that row was changed by this project or another mod. "
                                 "Undo that change or turn off Throw Reborn in Integrated Mods.")
            offsets = []
            for name in ("nameKey", "helpKey"):
                offsets.append(len(raw))
                raw.extend(row[name].encode("utf-8") + b"\0")
            struct.pack_into("<3Q", raw, table.header+slot*table.row_size, row["flags"], *offsets)
        raw.extend(bytes((len(table.data)-len(raw)) % 16))
        edits[35] = bytes(raw)
    return archive.rebuild(rebuild_pakd(pack, edits))


def english_name(read, kind, slot):
    """The English name of a skill or effect (ability) row, for messages. None if it cannot be read."""
    table, key = {"skill": (13, f"SKILLTEXT_LC_SKILL_{slot:03d}_NAME"),
                  "effect": (5, f"EFFECTTEXT_LC_EFFECT_{slot:03d}_NAME")}[kind]
    try:
        name = Txte(unpack(read(ENGLISH))[1].entry(table)).mapping().get(key)
        return name.decode("utf-8", "replace").strip() or None if name else None
    except Exception:
        return None


def english_skill_name(read, slot):
    return english_name(read, "skill", slot)


def slot_in_use(read, kind, slot):
    """Message tail saying what holds a slot a mod needs."""
    name = english_name(read, kind, slot)
    return (f", but it now holds \"{name}\"" if name else ", but it is already in use") + \
        " (added by this project or another mod). Move or clear that row, or turn the mod off in Integrated Mods."


def merge_text(data, standard, throwing, rogues, variant):
    archive, pack = unpack(data)
    edits = {}
    for recipe in (standard, throwing, rogues):
        for table, rows in recipe.get("localization", {}).items():
            changes = edits.setdefault(int(table), {})
            if changes.keys() & rows.keys():
                raise ValueError("Weapon mod text allocations overlap")
            changes.update(rows)
    if variant:
        prefix = f"SKILLTEXT_LC_SKILL_{variant['variant']:03d}_"
        edits.setdefault(13, {}).update({
            prefix+"NAME": {"before":"Attenuate Water", "after":"Thrown II"},
            prefix+"HELP": {
                "before":"REDUCES water DAMAGE. Amount reduced increases with AUGMENT WATER rank.",
                "after":"Shares Thrown weapon level, experience and finishers. Allows thrown weapons in any class. Replaces Thrown when equipped.",
            },
        })
    output = {}
    for index, rows in edits.items():
        table = Txte(pack.entry(index))
        mapping = table.mapping()
        updated = {}
        for key, edit in rows.items():
            prior = edit["before"]
            if mapping.get(key) != (prior.encode("utf-8") if prior is not None else None):
                raise ValueError(f"A weapon mod (Proficiency II, Throw Reborn or Rouges Reborn) conflicts with text {key}: "
                                 f"it now reads \"{(mapping.get(key) or b'').decode('utf-8', 'replace')[:60]}\". "
                                 "Undo that text change or turn off the weapon mod in Integrated Mods.")
            updated[key] = edit["after"].encode("utf-8")
        output[index] = table.rebuild(updated)
    return archive.rebuild(rebuild_pakd(pack, output))


def merge_shop(data, rows, edits):
    archive, pack = unpack(data)
    shop = Xlce(pack.entry(26))
    ids = {struct.unpack_from("<H",shop.row(i))[0]:i for i in range(shop.count)}
    additions = []
    for row in rows:
        raw = bytes.fromhex(row["row"])
        item = row["itemId"]
        if item in ids or shop.row_size != len(raw):
            raise ValueError(f"Throw Reborn conflicts with shop item {item}: the shop already sells it (added by this project or another mod). "
                             "Remove it from the shop or turn off Throw Reborn in Integrated Mods.")
        ids[item] = None
        additions.append(raw)
    end = shop.header + shop.count*shop.row_size
    updated = bytearray(shop.data[:end]+b"".join(additions)+shop.data[end:])
    for row in edits:
        item = row["itemId"]
        slot = ids.get(item)
        if slot is None or shop.row(slot)!=bytes.fromhex(row["before"]):
            raise ValueError(f"Rouges Reborn conflicts with shop item {item}: its shop entry was changed by this project or another mod. "
                             "Undo that change or turn off Rouges Reborn in Integrated Mods.")
        start = shop.header+slot*shop.row_size
        updated[start:start+shop.row_size] = bytes.fromhex(row["after"])
    struct.pack_into("<I", updated, 4, shop.count+len(additions))
    return archive.rebuild(rebuild_pakd(pack, {26:bytes(updated)}))


def build(value, read):
    recipes = json.loads(checked_file("recipes.json"))
    standard = recipes["proficiencies"] if value["proficiencyII"] else {}
    throwing = recipes["throw"] if value["throwReborn"] else {}
    rogues = json.loads(checked_file("rogues.json")) if value["rougesReborn"] else {}
    if throwing:
        balance = throw_finisher_balance(value.get(THROW_FINISHER_BALANCE))
        help_rows = throwing["localization"]["5"]
        for ident, key, unit in (
            (416, "explodingAmmo", "per cast"), (417, "thunderAmmo", "per cast"),
            (418, "tripleAmmo", "per throw"), (419, "rainAmmo", "per target"),
        ):
            row = help_rows[f"EFFECTTEXT_LC_EFFECT_{ident:03d}_HELP"]
            limit_key = {418: "tripleLimit", 419: "rainLimit"}.get(ident)
            limited = limit_key and balance[limit_key] != THROW_FINISHER_FIELDS[limit_key][1]
            if balance[key] == 1 and not limited:
                continue
            cost = f"Uses {balance[key]} throwing weapon{'s' if balance[key] != 1 else ''} {unit}."
            if ident in (416, 417):
                lead = row["after"].split(" Uses ", 1)[0]
            elif ident == 418:
                lead = f"Throw up to {balance['tripleLimit']} times at one enemy, limited by available ammunition."
            else:
                lead = f"Throw at up to {balance['rainLimit']} enemies in the area, limited by available ammunition."
            row["after"] = f"{lead} {cost}"
    variant = recipes["thrownII"] if standard and throwing else None
    files = {
        BATTLE: merge_battle(read(BATTLE), standard, throwing, rogues, variant, lambda slot: english_skill_name(read, slot)),
        ENGLISH: merge_text(read(ENGLISH), standard, throwing, rogues, variant),
    }
    shop_rows = throwing.get("appendShopRows", [])
    shop_edits = rogues.get("shopEdits", [])
    if shop_rows or shop_edits:
        files[MENU] = merge_shop(read(MENU), shop_rows, shop_edits)
    icons = {}
    for path, aliases in standard.get("textureAliases", {}).items():
        bank = texture_bank(read(path))
        icons[path] = {name: rename_texture(bank[donor], name) for name, donor in aliases.items()}
    for recipe in (standard, throwing, rogues):
        for path, textures in recipe.get("textures", {}).items():
            additions = icons.setdefault(path, {})
            if additions.keys() & textures.keys():
                raise ValueError("Weapon mod texture allocations overlap")
            additions.update({name:b64decode(texture) for name,texture in textures.items()})
    if variant:
        original = icons[SKILL_ART][f"icon_skill_{variant['original']:04d}"]
        name = f"icon_skill_{variant['variant']:04d}"
        icons[SKILL_ART][name] = make_btx(original, name, original[80:])
    for path, additions in icons.items():
        archive, pack = unpack(read(path))
        arc = TextureArc(pack.entry(0)).append(additions)
        files[path] = archive.rebuild(rebuild_pakd(pack, {0:arc}))
    return files


def rebase_rogue_permissions(data, payload, overrides=None):
    """Match the extended class groups to the final, Rogue-enabled tables."""
    _,pack = unpack(data)
    classes,templates = (Xlce(pack.entry(i)) for i in (14,23))
    section,sidecars = payload
    name = "modprep-classgroups.bin"
    permission = bytearray(sidecars[name])
    groups, class_count, template_count, stride, matrix, assignments = struct.unpack_from("<6I",permission,16)
    if (class_count,template_count)!=(classes.count,templates.count):
        raise ValueError("Rouges Reborn class groups do not match the project's tables")
    for i in range(class_count):
        start = matrix+i*stride
        permission[start:start+8] = classes.row(i)[0x88:0x90]

    mask = int.from_bytes(classes.row(ROGUE_CLASS)[0x88:0x90],"little")
    extended = {}
    for i in range(template_count):
        at = assignments+4*i
        group = struct.unpack_from("<I",permission,at)[0]
        if group>=GROUP_START:
            continue  # Community groups explicitly select whether Rogue is allowed.
        if str(ROGUE_CLASS) in (overrides or {}).get(str(group), {}):
            continue  # The project chose this built-in group's Rogue permission.
        native = templates.row(i)[0x38]
        if native>=64 or native>=groups:
            raise ValueError(f"Unsupported Rogue class group for template {i}")
        if group<64:
            struct.pack_into("<I",permission,at,native)
        else:
            # A group can hold sheets from different native sets (Characters →
            # Class Set). Rogue is allowed if any of them allows it, as the Races tab shows.
            extended[group] = extended.get(group,False) or bool(mask & (1<<native))
    for group,allowed in extended.items():
        at = matrix+ROGUE_CLASS*stride+group//8
        bit = 1<<(group%8)
        permission[at] = permission[at]|bit if allowed else permission[at]&~bit
    struct.pack_into("<I",permission,44,zlib.crc32(permission[112:]))
    return section,{**sidecars,name:bytes(permission)}


def rogue_recruitment(data):
    _,pack = unpack(data)
    templates = Xlce(pack.entry(23))
    return {(ROGUE_CLASS,i) for i in range(templates.count) if templates.row(i)[0x14]==1}


def removal_notes(previous, value, skipped_saves):
    """List PC saves that still hold content from weapon mods being removed."""
    remove_ii = previous.get("proficiencyII") and not value["proficiencyII"]
    remove_throw = previous.get("throwReborn") and not value["throwReborn"]
    remove_rogues = previous.get("rougesReborn") and not value["rougesReborn"]
    if not (remove_ii or remove_throw or remove_rogues):
        return []
    recipes = json.loads(checked_file("recipes.json"))
    skills = set(map(int, recipes["proficiencies"]["battleRows"]["25"])) if remove_ii else set()
    if (remove_ii and previous.get("throwReborn")) or (remove_throw and previous.get("proficiencyII")):
        skills.add(recipes["thrownII"]["variant"])
    if remove_throw:
        skills.add(recipes["thrownII"]["original"])
    if remove_rogues:
        rogues = json.loads(checked_file("rogues.json"))
        skills.update(map(int,rogues["battleRows"]["25"]))
    inventory = 0xc6+0x7b5*105+5*128+0x5f2
    notes = []
    for path, main in mod_removal_saves(skipped_saves):
        if remove_throw and (
            any(struct.unpack_from("<16H",main,inventory+2*591))
            or any(struct.unpack_from("<2H",main,inventory+2*(0x300+579)))
        ):
            notes.append(f"{path.parent.name}/{path.name}: holds Throw Reborn equipment or items")
        if remove_rogues and struct.unpack_from("<H",main,inventory+2*(0x300+ROGUE_MARK-1000))[0]:
            notes.append(f"{path.parent.name}/{path.name}: holds a Bandit's Mark")
        for i in range(105):
            unit = 0xc6+i*0x7b5
            if not main[unit]:
                continue
            if remove_rogues and main[unit+0x88]==ROGUE_CLASS:
                notes.append(f"{path.parent.name}/{path.name}: unit {i} is in the Rogue class")
            slots = 8 if main[unit+0x128:unit+0x12c] == b"TO8\x01" else 4
            if any(struct.unpack_from("<H",main,unit+0xf0+6*j)[0] in skills for j in range(slots)):
                notes.append(f"{path.parent.name}/{path.name}: unit {i} has a skill from a mod being removed equipped")
            if remove_throw and any(591<=item<=606 for item in struct.unpack_from("<7H",main,unit+0x93)):
                notes.append(f"{path.parent.name}/{path.name}: unit {i} has a throwing weapon equipped")
    return notes
