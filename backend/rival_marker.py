"""Unit Details uses the localized word texture bank for TARGET and GUEST."""
from pathlib import Path

from .ai_choices_data import rebuild_pakd
from .art_pixels import read_overlay
from .local_game_art import rebuild_texture, texture_bank
from tools.menu_mods.compiler.spell_icons import TextureArc
from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd

ART = Path(__file__).resolve().parents[1] / "tools/menu_mods/art/RIVAL-v4-compact.png"
FULL_WIDTH = ART.with_name("RIVAL-v4.png")
NAME = "word_9000_00"
PATHS = tuple(f"menu/texture_x4/{lang}/menu_localize.dat" for lang in
              ("de-de", "en-us", "es-es", "fr-fr", "ja-jp", "ko-kr", "zh-cn", "zh-tw"))


def build(data, art=ART):
    bank = texture_bank(data)
    if "word_0000_00" not in bank:
        raise ValueError("Rival indicator requires the Unit Details TARGET texture")
    marker = rebuild_texture(bank["word_0000_00"], NAME, read_overlay(art.read_bytes(), (128, 44)))
    if NAME in bank:
        if bank[NAME] != marker:
            raise ValueError("Rival indicator texture name is already used by another mod")
        return data
    archive = DatArchive.read(data)
    pack = Pakd(archive.pack)
    resource = TextureArc(pack.entry(0)).append({NAME: marker})
    return archive.rebuild(rebuild_pakd(pack, {0: resource}))


def project(read):
    return {path: build(read(path)) for path in PATHS}
