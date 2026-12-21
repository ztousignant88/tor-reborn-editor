"""Build local multiplayer textures from the selected install and custom PNGs."""
from functools import lru_cache
from pathlib import Path
from struct import pack
from math import hypot

from .art_pixels import Picture, over, read_overlay
from .local_game_art import decode_texture, texture_bank, encode_pixels

KEY = 'multiplayer'
SIDECAR = 'multiplayer-ui.bin'
COMMON = 'menu/texture_x4/layout_common.dat'
ART = Path(__file__).resolve().parents[1] / 'tools/menu_mods/art/multiplayer'
COLORS = ((21,135,249),(238,45,52),(21,191,84),(255,170,8))


def build(read):
    try:
        return _build(read(COMMON))
    except (ValueError, KeyError, OSError, IndexError) as exc:
        raise ValueError(f'Could not prepare local multiplayer artwork from {COMMON}. '
                         f'Check the selected game installation and editor files. {exc}') from exc


def _png(name, size=(64,64)):
    return read_overlay((ART / (name+'.png')).read_bytes(), size)


def _rgba(image):
    return bytes(channel for pixel in image.pixels for channel in pixel)


def _button():
    # Bevel for the new Assign Controllers row.
    image = Picture(460,56)
    for y in range(56):
        shade = round(80 * (y/55)**1.6)
        for x in range(460):
            d = hypot(max(0, abs(x-229.5)-215), max(0, abs(y-27.5)-13))
            if d < 14.5:
                image[x,y] = ((41,32,26,255) if d >= 13 else
                              (154,135,116,255) if d >= 12 else
                              (shade,round(shade*.85),round(shade*.75),255))
    return image


def _tile(color, held):
    def pixel(x, y):
        d = abs((x-91.5)/88)+abs((y-47.5)/44)
        if d >= 1: return (0,0,0,0)
        rim = max(0.0, 1-abs(d-.935)*22)
        if held:
            rim = max(rim, .65*max(0,1-abs(d-.82)*28))
        tint = .12*(1-d)
        alpha = (83 if held else 54) + (128 if held else 118)*rim
        return (*[round(v+(255-v)*tint) for v in color], round(min(1,(1-d)*38)*alpha))
    return Picture(184,96,(pixel(x,y) for y in range(96) for x in range(184)))


@lru_cache(maxsize=4096)
def command_block(pixels):
    # The small gold rim has transparent, opaque black and opaque gold
    # in the same block. BC7 mode 5 gives opacity its own index stream.
    # Keep the regular mode 6 encoder for the rest of the icon.
    alpha = [p[3] for p in pixels]
    if max(alpha) - min(alpha) < 64:
        return encode_pixels(pixels)
    def distance(p, q):
        return sum((v-w)**2 for v,w in zip(p,q))

    def endpoints(pairs, samples):
        a,b = pairs
        palette = [tuple(((64-t)*v+t*w+32)//64 for v,w in zip(a,b)) for t in (0,21,43,64)]
        indices = [min(range(4),key=lambda i: distance(p,palette[i])) for p in samples]
        if indices[0]>=2:
            a,b = b,a
            indices = [3-i for i in indices]
        return zip(a,b), indices[0] | sum(v << (2*i-1) for i,v in enumerate(indices) if i)

    rgb = [p[:3] for p in pixels if p[3]>16]
    a = max(rgb,key=lambda v: distance(v,rgb[0]))
    b = max(rgb,key=lambda v: distance(v,a))
    colors,ci = endpoints((a,b),[p[:3] for p in pixels])
    opacity,ai = endpoints(((min(alpha),),(max(alpha),)),[(v,) for v in alpha])
    bits = 1<<5
    for i,(u,v) in enumerate(colors):
        bits |= ((u>>1) | ((v>>1)<<7)) << (8+14*i)
    u,v = next(opacity)
    bits |= (u<<50) | (v<<58) | (ci<<66) | (ai<<97)
    return bits.to_bytes(16, "little")


def _blocks(image, command=False):
    encode = command_block if command else encode_pixels
    return b''.join(encode(tuple(image[x+dx,y+dy] for dy in range(4) for dx in range(4)))
                    for y in range(0,image.height,4) for x in range(0,image.width,4))


@lru_cache(maxsize=1)
def _build(common):
    bank = texture_bank(common)
    def native(name, size):
        image = decode_texture(bank[name])
        if image.size != size:
            raise ValueError(f'Unexpected dimensions for {name}')
        return image

    players = range(1,5)
    discs = [_png(k) for k in ('players','assign-by-tile','controller-assignment')]
    menu = [*discs, native('close',(64,64)), *(_png(f'pad{i}',(80,80)) for i in players),
            native('next05',(36,36)), native('next06',(36,36)),
            native('com_parts00_com_parts00_cursol_0_3',(128,80)), _button(),
            _png('swap'), _png('settings'), _png('versus')]
    heads, textures = [], []
    for i, color in enumerate(COLORS,1):
        arrow, label = _png(f'p{i}-arrow',(44,36)), _png(f'p{i}-label',(128,40))
        heads.extend((label,arrow))
        textures.extend((arrow,label,_png(f'p{i}-tag',(128,44)),_tile(color,False),_tile(color,True)))
    textures.extend((_png('multiplayer'), discs[1], discs[2], menu[13], menu[14]))
    rim = native('com_icn_select_01',(64,64))
    commands = [_png(f'command{i}') for i in range(5)]
    commands.extend(over(_png(f'selected{i}'),rim) for i in players)
    # Fixed-size pixel buffers only. The loader supplies every texture header.
    payload = (b''.join(map(_rgba, menu+heads)) + b''.join(map(_blocks, textures))
               + b''.join(_blocks(image, True) for image in commands))
    return b'TORMP01\0' + pack('<I',len(payload)) + payload
