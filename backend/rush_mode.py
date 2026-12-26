"""Rush Mode: a roguelite run inside the game. The loader does the work; this puts its data file beside the game.

rush-mode.dat holds numbers of our own (starting places, formations, who can join, prizes) and says where in the
player's own game files each name, text and picture is. It holds nothing out of the game itself.
"""
from pathlib import Path
import struct, zlib

KEY = 'rushMode'
SIDECAR = 'rush-mode.dat'
LABEL = 'Rush Mode'
SOURCE = Path(__file__).resolve().parents[1] / 'tools/menu_mods' / SIDECAR
MARK = b'RUSHDAT1'


def ours(data):
    """No other program writes this file, so one that an earlier test left behind can be replaced."""
    return data is not None and data[:8] == MARK


def data():
    """The bundled file, checked the way the loader checks it."""
    try: raw = SOURCE.read_bytes()
    except OSError: raw = b''
    if not ours(raw) or len(raw) < 16 or zlib.crc32(raw[16:]) != struct.unpack_from('<I', raw, 12)[0]:
        raise ValueError('The bundled Rush Mode data is missing or damaged. Reinstall the editor update.')
    return raw


def ini(value): return '\r\n[RushMode]\r\nEnabled=1\r\n' if value[KEY] else ''


def validate(value, supported):
    if not value[KEY]: return
    if not supported: raise ValueError('Rush Mode requires Steam 1.0.8.0')
    if value['versusEnabled']: raise ValueError('Turn off AI Versus Mode to play Rush Mode')
