"""PSP spell restoration: cut PSP passive skills whose game code is still there.

Reborn keeps these skills' names and help text, but their skill rows (battle
data entry 25) are empty and they have no icons, so no class can learn them.

- Resist Bind, Resist Shackle, Resist Venom (49, 50, 54). The loader hook in
  psp_status.c adds Bound, Shackled and Envenomed to the game's status ->
  resist-skill switch (0x38BE20). Their hit-rate columns are already in place.
- Channeling I-IV (161-164). Native 0x449DC0 still cuts a spell's MP cost by
  game rules 124-127 (5, 10, 15, 20%).
- Foolproof and Venomproof (170, 177). The loader hook in psp_status.c adds
  them to the game's immunity check (0x393800) for Spendthrift, Paranoia and
  Envenomed. Built from Poisonproof's row (171).
- Knockback I-IV (91-94). The loader hook in psp_status.c adds game rules
  132-135 (25, 50, 75, 100%) to a weapon attack's knockback chance.
- Absorb MP I-II (218, 219). Native code at 0x44DFE1 still gives the target MP
  from a damaging spell's cost by game rules 50 and 49 (20, 40%).

Each row is built from Resist Poison's row (46), a plain learnable passive, with
its own cost, tier link, learning levels, sort number and skill number. The
tiered skills use their PSP learn levels, plus four additional Absorb MP classes.
Icons come from the
PSP support skill art (web/data/mods/art/psp-support-skills); a skill without
custom art borrows another skill's icon. Rows a project has already
filled are left alone, so they can be edited.

Turned on by the PSP Restoration page's "PSP support skills" switch
(menu mods key pspSupportSkills), which needs PSP spell restoration.
"""

from pathlib import Path
import struct

from . import class_change, weapon_mods
from .art_pixels import read_overlay
from .integrated_content import rebuild_textures
from .local_game_art import rebuild_texture
from tools.menu_mods.compiler.tor_formats import Xlce

KEY = "pspSupportSkills"
RESIST_KEY = "pspResistSkills"
RESISTS = range(42, 56)
CUT_RESISTS = (49, 50, 54)
ART = Path(__file__).resolve().parent.parent / "web" / "data" / "mods" / "art" / "psp-support-skills"
SKILL_TABLE = 25
TEMPLATE = 46  # Resist Poison
PROOF_TEMPLATE = 171  # Poisonproof
PROOFS = (170, 177)

# skill: (name, cost, previous tier, tier group, sort number, icon donor)
SKILLS = {
    49: ("Resist Bind", None, 0, 0, 63, 51),        # Resist Stop's icon
    50: ("Resist Shackle", None, 0, 0, 64, 47),     # Resist Silence's icon
    54: ("Resist Venom", None, 0, 0, 68, 46),       # Resist Poison's icon
    91: ("Knockback I", 120, 0, 91, 76, 194),         # Siege's icon
    92: ("Knockback II", 330, 91, 91, 77, 194),
    93: ("Knockback III", 500, 92, 91, 78, 194),
    94: ("Knockback IV", 650, 93, 91, 79, 194),
    161: ("Channeling I", 150, 0, 161, 70, 188),       # Sanctuary I's icon
    162: ("Channeling II", 300, 161, 161, 71, 188),
    163: ("Channeling III", 450, 162, 161, 72, 188),
    164: ("Channeling IV", 600, 163, 161, 73, 188),
    170: ("Foolproof", None, 0, 0, 29, 169),    # no prerequisite; Charmproof's icon
    177: ("Venomproof", None, 54, 0, 36, 171),  # needs Resist Venom; Poisonproof's icon
    218: ("Absorb MP I", 200, 0, 218, 74, 189),       # Sanctuary II's icon
    219: ("Absorb MP II", 400, 218, 218, 75, 189),
}
# The keys below are native skill set selectors (class row +0x53).
# PSP battle table 17 supplies the learn levels, listed in tier order.
PROGRESSION = {
    91: {  # Knockback
        (8, 20, 43, 51): (2, 11, 20, 29),   # Berserker, Juggernaut, Cyclops, Vartan
        (1, 10): (3, 12, 21, 30),           # Warrior, Dragoon
        (27, 28, 29, 30, 31, 32): (3, 12, 21, 32),
        (33, 34): (3, 12, 23, 32),          # Arc and Dark Dragon
        (14, 35, 57): (4, 13, 22, 31),      # Beast Tamer, Hydra, Knight Commander
        (9,): (5, 14, 23, 32),              # Swordmaster
        (42,): (3, 12, 21),                 # Octopus
        (6, 7, 19, 49, 52): (4, 13, 23),
        (5, 12, 36, 37, 38, 39, 45): (5, 14, 23),
        (2, 11, 18, 56): (5, 14),
        (22, 40, 41): (6, 15),
        (48,): (6,),                       # Princess
    },
    161: {  # Channeling
        (17,): (6, 17, 28, 39),
        (48, 54): (6, 18, 30, 42),
        (3, 46, 50): (7, 18, 29, 40),
        (22,): (7, 19, 31, 42),
        (4, 15, 47, 53): (8, 19, 30, 41),
        (16,): (9, 20, 31, 42),
        (21,): (10, 21, 32, 43),
        (43,): (11, 23, 35, 47),
        (5,): (10, 21, 35),
        (6, 7, 18, 49, 51, 52, 57): (11, 23),
    },
    218: {  # Absorb MP
        (17,): (15, 31),
        (15, 21): (17, 34),
        (16, 22): (18, 35),
        (3, 57): (19, 36),
        (47, 48, 50, 54): (20, 38),          # Dark Priest, Princess, Astromancer, Wicce
    },
}
LEVELS = slice(0x10, 0x50)
BASE_ROW_SIZE = 102
CANNOT_LEARN = 255
COST, PREVIOUS, SORT, RESIST_FLAG, GROUP, NAME_ID, SELF, IS_RESIST = 0x08, 0x0A, 0x52, 0x55, 0x58, 0x5A, 0x5C, 0x5E


def skill_row(template, skill):
    _, cost, previous, group, sort, _ = SKILLS[skill]
    row = bytearray(template)
    if group:
        rank = skill - group
        levels = bytearray([CANNOT_LEARN]) * (LEVELS.stop - LEVELS.start)
        for selectors, unlocks in PROGRESSION[group].items():
            if rank < len(unlocks):
                for selector in selectors:
                    levels[selector] = unlocks[rank]
        row[LEVELS] = levels
        if len(row) > BASE_ROW_SIZE:
            # Community sets receive their assigned levels later in Apply.
            row[BASE_ROW_SIZE:] = bytes([CANNOT_LEARN]) * (len(row) - BASE_ROW_SIZE)
        struct.pack_into("<H", row, COST, cost)
        struct.pack_into("<H", row, PREVIOUS, previous)
        struct.pack_into("<H", row, GROUP, group)
        row[0x62] = 0
    if group or skill in CUT_RESISTS:
        row[RESIST_FLAG] = row[IS_RESIST] = 0
    if skill in PROOFS:
        struct.pack_into("<H", row, PREVIOUS, previous)
    struct.pack_into("<H", row, SORT, sort)
    struct.pack_into("<H", row, NAME_ID, skill)
    struct.pack_into("<H", row, SELF, skill)
    return bytes(row)


def project(read, *, support=False, resists=False):
    """Return the generated battle data and skill icon files."""
    archive, pack = weapon_mods.unpack(read(class_change.BATTLE))
    skills = Xlce(pack.entry(SKILL_TABLE))
    if skills.row_size < 0x64:
        raise ValueError("PSP skills need the stock or expanded skill table")
    template = skills.row(TEMPLATE)
    if template[NAME_ID] != TEMPLATE:
        raise ValueError("PSP skills need the stock Resist Poison row (skill 46)")
    proof = skills.row(PROOF_TEMPLATE)
    if support and proof[NAME_ID] != PROOF_TEMPLATE:
        raise ValueError("PSP skills need the stock Poisonproof row (skill 171)")
    selected = {skill: spec for skill, spec in SKILLS.items()
                if (resists if skill in CUT_RESISTS else support)}
    edits = {skill: skill_row(proof if skill in PROOFS else template, skill)
             for skill in selected if not any(skills.row(skill))}
    if resists:
        for skill in RESISTS:
            row = skills.row(skill)
            if (row[RESIST_FLAG] or row[IS_RESIST]) and struct.unpack_from("<H", row, NAME_ID)[0] == skill:
                learned = bytearray(row)
                # Match the two stock resists that appear in the equip list.
                learned[RESIST_FLAG] = learned[IS_RESIST] = 0
                edits[skill] = bytes(learned)
    result = {}
    if edits:
        result[class_change.BATTLE] = archive.rebuild(weapon_mods.rebuild_pakd(pack, {SKILL_TABLE: skills.replace(edits)}))

    art, bank = weapon_mods.unpack(read(weapon_mods.SKILL_ART))
    arc = weapon_mods.TextureArc(bank.entry(0))
    textures = weapon_mods.texture_bank(art.original)
    replaced, additions = {}, {}
    for skill, spec in selected.items():
        name = f"icon_skill_{skill:04d}"
        donor = textures[f"icon_skill_{spec[-1]:04d}"]
        png = ART / f"{name}.png"
        if png.exists():
            texture = rebuild_texture(donor, name, read_overlay(png.read_bytes(), (64, 64)))
        elif name in textures:
            continue
        else:
            texture = weapon_mods.rename_texture(donor, name)
        if name in textures:
            if textures[name] != texture:
                replaced[name] = texture
        else:
            additions[name] = texture
    if replaced:
        bodies = {r.name: r.body for r in arc.resources}
        for name, texture in replaced.items():
            old = bodies[name]
            size = struct.unpack_from("<I", old)[0]
            bodies[name] = old[:32] + texture + old[32 + size:] if len(texture) == size else None
            if bodies[name] is None:
                raise ValueError(f"{name} has an unexpected texture size")
        arc = weapon_mods.TextureArc(rebuild_textures(arc, bodies))
    if additions:
        arc = weapon_mods.TextureArc(arc.append(additions))
    if replaced or additions:
        result[weapon_mods.SKILL_ART] = art.rebuild(weapon_mods.rebuild_pakd(bank, {0: arc.data}))
    return result
