"""Pictures the editor draws from the game's own pictures: written down as recipes, so that the player's game draws them again.

A recipe is a file of the package that is never written to disk (package.HELPER). Its steps are varints, what
to do and its numbers. There is one picture on the table all the time; results are added to the end of the file:

    1 TEXTURE  source, place, width, height           a picture of the game (BC7)
    2 POSE     source, place, width, height, bits,    a figure, put together from its sprite sheet, the list of its parts
               source, place, source, place           and its colours
    3 PICK     width, height                          smaller, larger, cut out: for every column and row where it comes
                                                      from (own bytes, 2 each, 65535: nothing)
    4 COLOURS  source, place, source, place, count    these colours become those (own bytes: which numbers count)
    5 WARM                                            warm shades become turquoise (class experience charms)
    6 OVER                                            the author's picture (own bytes, RGBA) goes on top
    7 UNDER                                           ... goes below
    8 PAINT    count, then for each: skip, length     dots of the author (own bytes, RGBA) instead of the picture's
    9 DOTS                                            add it to the result, RGBA
   10 BLOCKS   kind                                   add it as BC7. 0 plain, 1 unchanged blocks stay as they are in
                                                      the TEXTURE, 2 with opacity of its own (multiplayer buttons)
Sources count as in the other files: even = file of the game, odd = earlier file of the package.
"""
import json
import struct
from contextlib import contextmanager
from functools import lru_cache
from pathlib import Path

from . import containers
from . import delta

TEXTURE, POSE, PICK, COLOURS, WARM, OVER, UNDER, PAINT, DOTS, BLOCKS = range(1, 11)
NUMBERS = {TEXTURE: 4, POSE: 9, PICK: 2, COLOURS: 5, WARM: 0, OVER: 0, UNDER: 0, PAINT: 1, DOTS: 0, BLOCKS: 1}
SOURCES = {TEXTURE: (0,), POSE: (0, 5, 7), COLOURS: (0, 2)}
MOST = 1024                     # dots across or down
NOTHING = 65535
CLASS_ART = 'menu/texture_x4/com_class.dat'
BATTLE = 'battle/battle_data_release.dat'
COMMON = 'menu/texture_x4/layout_common.dat'
WEIGHTS = (0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64)
CLEAR = (0, 0, 0, 0)


class Recipe:
    """steps: [(what, numbers)] with idents where the package has source numbers; own: the author's bytes."""

    def __init__(self, name):
        self.name, self.steps, self.own = name, [], bytearray()

    def add(self, what, *numbers, own=b''):
        self.steps.append((what, numbers))
        self.own += own
        return self

    def encode(self, source_number):
        out = bytearray()
        for what, numbers in self.steps:
            where = SOURCES.get(what, ())
            out += delta.varint(what)
            for i, n in enumerate(numbers):
                out += delta.varint(source_number(n) if i in where else n)
        return bytes(out), bytes(self.own)


# ---- drawing: exactly what the loader does --------------------------------------------------------
def endpoint(v):
    best = None
    for bit in (0, 1):
        q = tuple(2 * max(0, min(127, round((c - bit) / 2))) + bit for c in v)
        error = 0.0
        if v[3] < 0.5 and bit or v[3] > 254.5 and not bit:
            error = 1e6
        for a, b in zip(q, v):
            error += (a - b) * (a - b)
        if best is None or (error, q) < best:
            best = error, q
    return best[1]


@lru_cache(maxsize=1 << 18)
def encode(block):
    """One 4 x 4 block as BC7 mode 6: spell_icons.encode_block, with every sum in a fixed order (Python's own sum() is
    more exact from version 3.12 on, and the loader has to come to the same result)."""
    if len(set(block)) == 1 and block[0] == CLEAR:
        return b'\x40' + bytes(15)
    first = block[0]
    a = max(block, key=lambda p: (p[0] - first[0]) ** 2 + (p[1] - first[1]) ** 2 + (p[2] - first[2]) ** 2 + (p[3] - first[3]) ** 2)
    b = max(block, key=lambda p: (p[0] - a[0]) ** 2 + (p[1] - a[1]) ** 2 + (p[2] - a[2]) ** 2 + (p[3] - a[3]) ** 2)
    best = None
    for _ in range(4):
        qa, qb = endpoint(a), endpoint(b)
        steps = [tuple([((64 - w) * x + w * y + 32) // 64 for x, y in zip(qa, qb)]) for w in WEIGHTS]
        known, indices, error = {}, [], 0
        for p in block:
            hit = known.get(p)
            if hit is None:
                r, g, u, o = p
                distances = [(r - c[0]) ** 2 + (g - c[1]) ** 2 + (u - c[2]) ** 2 + (o - c[3]) ** 2 for c in steps]
                least = min(distances)
                hit = known[p] = distances.index(least), least
            indices.append(hit[0])
            error += hit[1]
        if best is None or error < best[0]:
            best = error, qa, qb, indices
        if not error:
            break
        aa = bb = ab = 0.0
        xa, xb = [0.0] * 4, [0.0] * 4
        for i, p in zip(indices, block):
            t = WEIGHTS[i] / 64
            s = 1 - t
            aa += s * s
            bb += t * t
            ab += s * t
            for c in range(4):
                xa[c] += s * p[c]
                xb[c] += t * p[c]
        det = aa * bb - ab * ab
        if det < 1e-8:
            break
        a = tuple([max(0.0, min(255.0, (bb * x - ab * y) / det)) for x, y in zip(xa, xb)])
        b = tuple([max(0.0, min(255.0, (aa * y - ab * x) / det)) for x, y in zip(xa, xb)])
    _, a, b, indices = best
    if indices[0] >= 8:
        a, b, indices = b, a, [15 - i for i in indices]
    bits, shift = 64, 7
    for c in range(4):
        bits |= a[c] >> 1 << shift | b[c] >> 1 << shift + 7
        shift += 14
    bits |= (a[0] & 1) << 63 | (b[0] & 1) << 64
    shift = 65
    for i, index in enumerate(indices):
        bits |= index << shift
        shift += 4 if i else 3
    return bits.to_bytes(16, 'little')


def encode_clear(block):
    """multiplayer.command_block: opacity with steps of its own. Whole numbers only."""
    from backend import multiplayer
    alpha = [p[3] for p in block]
    return encode(block) if max(alpha) - min(alpha) < 64 else multiplayer.command_block(block)


def rgba(pixels):
    return bytes([c for p in pixels for c in p])


def dots(raw):
    return list(struct.iter_unpack('4B', raw))


def need(fine):
    if not fine:
        raise delta.Damaged('recipe of a picture')


class Table:
    """The picture on the table."""

    def __init__(self, content):
        self.content = content          # ident -> bytes
        self.width = self.height = 0
        self.pixels, self.stock, self.out = [], None, bytearray()

    def texture(self, ident, place, width, height):
        from backend.bc7 import decode_bc7
        blocks = self.content(ident)[place:place + width * height]
        need(len(blocks) == width * height)
        self.width, self.height = width, height
        self.pixels = dots(bytes(decode_bc7(blocks, width, height)))
        self.stock = blocks, list(self.pixels), width, height

    def pose(self, sheet, at, across, down, bits, parts, first, colours, palette):
        data, bank = self.content(sheet), self.content(parts)
        colours = dots(self.content(colours)[palette:palette + 1024])
        cells = [struct.unpack_from('<hhHHHH', bank, first + 6 + 12 * i) for i in range(bank[first + 1])]
        cells = [c for c in cells if c[2] and c[3]]
        need(bits in (4, 8) and 0 < across < 65536 and 0 < down < 65536 and len(data) - at >= (across * down * bits + 7) // 8 and cells
             and len(colours) == 256 and all(c[4] + c[2] <= across and c[5] + c[3] <= down for c in cells))
        x0, y0 = min(c[0] for c in cells), min(c[1] for c in cells)
        self.width = max(c[0] + c[2] for c in cells) - x0
        self.height = max(c[1] + c[3] for c in cells) - y0
        need(self.width <= MOST and self.height <= MOST)
        picture = containers.dots(data, (at, across, down, bits))
        out = [CLEAR] * (self.width * self.height)
        for x, y, w, h, u, v in cells:
            for row in range(h):
                line = (y - y0 + row) * self.width + x - x0
                for i, index in enumerate(picture[(v + row) * across + u:(v + row) * across + u + w]):
                    if index:
                        out[line + i] = colours[index]
        self.pixels = out

    def pick(self, columns, rows):
        old, width, height = self.pixels, self.width, self.height
        out = []
        for y in rows:
            out += [old[y * width + x] if x < width else CLEAR for x in columns] if y < height else [CLEAR] * len(columns)
        self.pixels, self.width, self.height = out, len(columns), len(rows)

    def colours(self, a, at_a, b, at_b, indices):
        source, target = self.content(a)[at_a:at_a + 1024], self.content(b)[at_b:at_b + 1024]
        need(len(source) == len(target) == 1024 and 0 < len(indices) <= 256)
        rows, known, out = [(source[4 * i:4 * i + 3], target[4 * i:4 * i + 3]) for i in indices], {}, []
        for p in self.pixels:
            if not p[3]:
                out.append(p)
                continue
            new = known.get(p)
            if new is None:
                r, g, u, o = p
                old, to = min(rows, key=lambda q: (q[0][0] - r) ** 2 + (q[0][1] - g) ** 2 + (q[0][2] - u) ** 2)
                new = known[p] = (*(max(0, min(255, c + t - s)) for c, s, t in zip(p, old, to)), o)
            out.append(new)
        self.pixels = out

    def warm(self):
        out = []
        for p in self.pixels:
            r, g, b, a = p
            w = r - b
            out.append((max(0, b - w // 2), min(255, r + w // 3), min(255, g + w // 2), a) if a and w >= 8 else p)
        self.pixels = out

    def over(self, back, front):
        out = []
        for b, f in zip(back, front):
            if not f[3]:
                out.append(b)
                continue
            under, above = b[3] * (255 - f[3]), f[3] * 255
            total = under + above
            out.append((*((x * under + y * above + total // 2) // total for x, y in zip(b[:3], f[:3])), (total + 127) // 255))
        self.pixels = out

    def blocks(self, kind):
        w, h, px = self.width, self.height, self.pixels
        need(w and h and not (w | h) & 3 and kind < 3 and (kind != 1 or self.stock and self.stock[2:] == (w, h)))
        old = self.stock[1] if kind == 1 else None
        for y in range(0, h, 4):
            for x in range(0, w, 4):
                at = [(y + j) * w + x for j in range(4)]
                block = tuple(px[at[0]:at[0] + 4] + px[at[1]:at[1] + 4] + px[at[2]:at[2] + 4] + px[at[3]:at[3] + 4])
                if kind != 2:
                    block = tuple([p if p[3] else CLEAR for p in block])
                if kind == 1:
                    before = old[at[0]:at[0] + 4] + old[at[1]:at[1] + 4] + old[at[2]:at[2] + 4] + old[at[3]:at[3] + 4]
                    if all(o == p or not (o[3] or p[3]) for o, p in zip(before, block)):
                        place = (y // 4 * (w // 4) + x // 4) * 16
                        self.out += self.stock[0][place:place + 16]
                        continue
                self.out += encode_clear(block) if kind == 2 else encode(block)


def draw(steps, own, content):
    """steps: [(what, numbers)] with whatever `content` understands as sources."""
    def known(ident):
        data = content(ident)
        need(data is not None)
        return data
    table, taken = Table(known), 0

    def mine(size):
        nonlocal taken
        piece = own[taken:taken + size]
        need(len(piece) == size)
        taken += size
        return piece
    for what, n in steps:
        size = table.width * table.height
        if what == TEXTURE:
            need(0 < n[2] <= MOST and 0 < n[3] <= MOST and not (n[2] | n[3]) & 3)
            table.texture(*n)
        elif what == POSE:
            table.pose(*n)
        elif what == PICK:
            need(0 < n[0] <= MOST and 0 < n[1] <= MOST and size)
            table.pick(struct.unpack(f'<{n[0]}H', mine(2 * n[0])), struct.unpack(f'<{n[1]}H', mine(2 * n[1])))
        elif what == COLOURS:
            table.colours(*n[:4], mine(n[4]))
        elif what == WARM:
            table.warm()
        elif what == OVER:
            table.over(table.pixels, dots(mine(4 * size)))
        elif what == UNDER:
            table.over(dots(mine(4 * size)), table.pixels)
        elif what == PAINT:
            at = 0
            for skip, length in zip(n[1::2], n[2::2]):
                at += skip
                need(at + length <= size)
                table.pixels[at:at + length] = dots(mine(4 * length))
                at += length
        elif what == DOTS:
            table.out += rgba(table.pixels)
        elif what == BLOCKS:
            table.blocks(n[0])
    need(taken == len(own))
    return bytes(table.out)


def read_steps(raw):
    """[(what, numbers)] from their varints."""
    values, value, shift = [], 0, 0
    for byte in raw:
        value |= (byte & 127) << shift
        shift += 7
        if byte < 128:
            values.append(value)
            value = shift = 0
    out, at = [], 0
    while at < len(values):
        what = values[at]
        need(what in NUMBERS)
        count = NUMBERS[what] + (2 * values[at + 1] if what == PAINT else 0)
        out.append((what, tuple(values[at + 1:at + 1 + count])))
        at += 1 + count
    need(at == len(values) and not shift)
    return out


# ---- which pictures did the editor draw? ----------------------------------------------------------
class Places:
    """Finds things in the finished files: the stock file if it is the same there, otherwise the project's."""

    def __init__(self, result, library, outputs, final):
        self.result, self.library, self.outputs, self.final, self.cache = result, library, outputs, final, {}

    def files(self, rel):
        """[(ident, content)] of this file: the game's first, then the project's."""
        out, known = [], self.library.knows(rel)
        if known:
            out.append((('game', known), self.library.content(('game', known), self.outputs)))
        number = self.final.get(rel.lower())
        if number is not None and number < len(self.outputs):
            out.append((('out', number), self.outputs[number]))
        return out

    def textures(self, rel):
        """{name: (ident, place of the blocks, width, height)}, the game's own before the project's."""
        if rel not in self.cache:
            self.cache[rel] = {}
            for ident, data in self.files(rel):
                for at, _end, name in delta.textures(data):
                    if data[at + 16] == 13:
                        w, h = struct.unpack_from('<HH', data, at + 8)
                        self.cache[rel].setdefault(name.decode('latin1'), (ident, at + struct.unpack_from('<I', data, at + 24)[0], w, h))
        return self.cache[rel]

    def sheet(self, rel):
        for ident, data in reversed(self.files(rel)):
            place = containers.sheet(data)
            if place:
                return ident, *place
        return None

    def anywhere(self, rel, piece):
        """(ident, place) of these bytes in the file."""
        for ident, data in self.files(rel):
            at = data.find(piece)
            if at >= 0:
                return ident, at
        return None


def spread(values):
    return struct.pack(f'<{len(values)}H', *(NOTHING if v is None else v for v in values))


def picked(marked):
    """Which column and row of the figure ended up where: the dots of `marked` say where they stood in the figure."""
    columns, rows = [None] * marked.width, [None] * marked.height
    for i, (low, high, both, alpha) in enumerate(marked.pixels):
        if alpha:
            y, x = divmod(i, marked.width)
            columns[x], rows[y] = low | (both & 15) << 8, high | (both >> 4) << 8
    return columns, rows


@contextmanager
def watching(module, **others):
    """Let the editor's own code draw, but with these functions instead of its own."""
    old = {name: getattr(module, name) for name in others}
    try:
        for name, function in others.items():
            setattr(module, name, function)
        yield old
    finally:
        for name, function in old.items():
            setattr(module, name, function)


class Figures:
    """The figures behind the pictures: read_pose with (column, row) as colours, and the recipe for the real one."""

    def __init__(self, places, result):
        from backend.local_game_art import battle_palettes
        from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd
        self.places, self.result = places, result
        self.pack = Pakd(DatArchive.read(result.read(BATTLE)).pack)
        self.palettes, self.last, self.known = battle_palettes(self.pack), None, {}
        self.colours = lru_cache(maxsize=None)(lambda palette: places.anywhere(BATTLE, palette))
        self.parts = lru_cache(maxsize=None)(lambda parts: places.anywhere(BATTLE, parts))

    def read_pose(self, real, sheet):
        """In place of class_art.read_pose. sheet(body) -> place of the sprite sheet."""
        from backend.art_pixels import Picture

        def pose(body, bank, frame, palette):
            at = struct.unpack_from('<I', bank, struct.unpack_from('<I', bank, 8)[0] + 4 + 4 * frame)[0]
            clear = b''.join(bytes((0, 0, 0, palette[4 * i + 3])) for i in range(256))
            drawn, pivot = real(body, bank, frame, clear)
            marked = Picture(*drawn.size, ((x & 255, y & 255, x >> 8 | y >> 8 << 4, 255) if drawn[x, y][3] else CLEAR
                                           for y in range(drawn.height) for x in range(drawn.width)))
            self.known[id(marked)] = marked, (sheet(body), self.parts(bytes(bank[at:at + 6 + 12 * bank[at + 1]])),
                                              self.colours(bytes(palette[:1024])))
            self.last = self.known[id(marked)][1]
            return marked, pivot
        return pose

    def recipe(self, name, donor, marked, source, kind=1):
        if not all(source):
            return None
        columns, rows = picked(marked)
        return (Recipe(name).add(TEXTURE, *donor).add(POSE, *(n for part in source for n in part))
                .add(PICK, marked.width, marked.height, own=spread(columns) + spread(rows)).add(BLOCKS, kind))


def class_pictures(places, result, names, figures):
    """class_art.build_textures: the pictures of the special classes. {name: recipe}"""
    from backend import class_art
    from tools.menu_mods.compiler.tor_formats import DatArchive
    stock, out, bodies = places.textures(CLASS_ART), {}, {}
    rows = {r['name']: r for r in json.loads((class_art.ROOT / 'art-sources.json').read_bytes())}
    if not any(name in rows for name in names):
        return out

    def body(stored):
        found = class_art_object(stored)
        bodies[id(found)] = found, places.sheet(reading[0])
        return found
    reading, class_art_object = [None], class_art.indexed_object

    def read(rel):
        reading[0] = rel
        return result.read(rel)

    def recolour(image, indices, source, target):
        return bytes(indices), bytes(source[:1024]), bytes(target[:1024])

    def rebuild(template, name, rgba, original=None):
        donor = stock.get(rows[name]['donor'])
        if not donor:
            return name
        if isinstance(rgba, tuple):
            a, b = figures.colours(rgba[1]), figures.colours(rgba[2])
            if a and b:
                out[name] = Recipe(name).add(TEXTURE, *donor).add(COLOURS, *a, *b, len(rgba[0]), own=rgba[0]).add(BLOCKS, 1)
        elif rows[name]['mode'] != 'empty':
            out[name] = figures.recipe(name, donor, rgba, posed[0])
        return name
    posed = [None]
    place = figures.read_pose(class_art.read_pose, lambda found: bodies[id(found)][1])

    def standing(pose, *numbers):
        posed[0] = figures.known.get(id(pose), (0, posed[0]))[1]
        return watched['standing_picture'](pose, *numbers)

    def read_pose(*numbers):
        marked, pivot = place(*numbers)
        sample = marked.sample

        def note(*where):
            posed[0] = figures.known[id(marked)][1]
            return sample(*where)
        marked.sample = note
        return marked, pivot
    with watching(class_art, read_pose=read_pose, standing_picture=standing, recolour=recolour, rebuild_texture=rebuild,
                  rename_texture=lambda texture, name: out.get(texture) and out.__setitem__(name, out[texture]) or name,
                  indexed_object=body) as watched:
        class_art.build_textures(read, DatArchive.read(result.read(BATTLE)), result.game.read(CLASS_ART))
    return {name: recipe for name, recipe in out.items() if recipe and name in names}


def list_pictures(places, result, names, figures):
    """class_list_art.build: pictures of classes made from a character of the project. [recipes], several for a name."""
    from backend import class_list_art as art
    from backend import art_registry
    from tools.menu_mods.compiler.tor_formats import Xlce, u16
    wanted = {ident for ident in art.icon_ids(names) if ident >= art.FIRST_ICON}
    if not wanted:
        return []
    stock, out = places.textures(CLASS_ART), []
    classes, templates = (Xlce(figures.pack.entry(i)) for i in (14, 23))
    paths = {e.id: e.path for d in art_registry.parse(result.table).directories if d.id == 20 for e in d.entries}
    users = [(i, classes.row(i)) for i in range(1, classes.count) if wanted & set(classes.row(i)[art.ICON_COLUMNS])]
    battle, tried = result.read(BATTLE), set()

    class Enough(Exception):
        pass
    for number in range(1, templates.count):
        row = templates.row(number)
        race, sex, actor = row[0x39], row[3], u16(row, 0x3a)
        rel = paths.get(actor, '')
        if not 1 <= race <= 12 or rel.lower() not in places.final or race == 1 and sex > 1:
            continue
        for class_id, klass in users:
            column = art.ICON_COLUMNS.start + (0 if klass[0x58] else sex if race == 1 else race)
            look = klass[column], actor, row[0x3c], row[0x3d] if row[0x3d] != 255 else klass[0x94]
            if klass[column] not in wanted or look in tried or len(tried) >= 64:
                continue
            tried.add(look)
            made = []

            def rebuild(template, name, rgba, original=None):
                donor = template[struct.unpack_from('<I', template, 36)[0]:].split(b'\0')[0].decode('latin1')
                made.append(figures.recipe(art.icon_names(klass[column])[len(made)], stock[donor], rgba, figures.last, 0))
                if len(made) == 2:
                    raise Enough
                return template
            sheet = places.sheet(rel)
            with watching(art, read_pose=figures.read_pose(art.read_pose, lambda found: sheet), rebuild_texture=rebuild):
                try:
                    art.build(battle, result.game.read(CLASS_ART), result.game.read(CLASS_ART), result.read(rel),
                              {'template': number, 'actor': actor}, class_id)
                except Enough:
                    out += [recipe for recipe in made if recipe]
                except (ValueError, IndexError, struct.error):
                    pass
    return out


def charm_pictures(places, rel, names):
    """class_xp_charms.icon_bank: the experience charms in another colour."""
    stock = places.textures(rel)
    return [Recipe(name).add(TEXTURE, *stock[name[:-1] + '0']).add(WARM).add(BLOCKS, 1) for name in names
            if name.startswith('item_icon_') and name.endswith('_01') and name[:-1] + '0' in stock]


def button_pictures(places, result, names):
    """ai_choices_data.button_textures: the game's own AI button with other signs on it."""
    from backend import ai_choices_data as ai
    from backend.local_game_art import texture_bank
    rel, key = 'menu/texture_x4/en-us/com_icon.dat', 'com_icon_0018_00_sqr'
    donor = places.textures(rel).get(key)
    if not donor or not any(name.startswith('com_icon_900') for name in names):
        return []
    layers, out = [], []

    def over(back, front):
        layers.append((back, front))
        return back
    with watching(ai, over=over, rebuild_texture=lambda *_: b''):
        made = ai.button_textures.__wrapped__(texture_bank(result.game.read(rel))[key], Path(ai.__file__).parents[1] / 'tools/menu_mods/art')
    table = Table(lambda ident: places.library.content(ident, places.outputs))
    table.texture(*donor)
    for name, (back, front) in zip(made, layers):
        runs, own, done = [], bytearray(), 0
        for start, end in changed(table.pixels, back.pixels):
            runs += [start - done, end - start]
            own += rgba(back.pixels[start:end])
            done = end
        out.append(Recipe(name).add(TEXTURE, *donor).add(PAINT, len(runs) // 2, *runs, own=own)
                   .add(OVER, own=rgba(front.pixels)).add(BLOCKS, 1))
    return out


def changed(old, new):
    """[(start, end)] of the dots that are different."""
    out, start = [], None
    for i, (a, b) in enumerate(zip(old, new)):
        if a == b:
            if start is not None:
                out.append((start, i))
                start = None
        elif start is None:
            start = i
    return out + ([(start, len(new))] if start is not None else [])


def multiplayer_pictures(places, content):
    """multiplayer.build: the author's buttons, with five small pieces of the game's. [(place, recipe)] in the finished file."""
    from backend import multiplayer
    stock, out, at = places.textures(COMMON), [], 12
    sizes = [('', 64, 64)] * 3 + [('close', 64, 64)] + [('', 80, 80)] * 4 + [('next05', 36, 36), ('next06', 36, 36),
             ('com_parts00_com_parts00_cursol_0_3', 128, 80)]
    for name, w, h in sizes:
        if name in stock and stock[name][2:] == (w, h):
            out.append((at, Recipe(name).add(TEXTURE, *stock[name]).add(DOTS)))
        at += 4 * w * h
    rim = stock.get('com_icn_select_01')
    if rim and rim[2:] == (64, 64):
        for i in range(1, 5):
            front = multiplayer._png(f'selected{i}')
            out.append((len(content) - (5 - i) * 4096, Recipe(f'selected{i}').add(TEXTURE, *rim)
                        .add(UNDER, own=rgba(front.pixels)).add(BLOCKS, 2)))
    return out


# ---- the helper file ------------------------------------------------------------------------------
class Studio:
    """Draws what a file of the project needs, and remembers it for the next one."""

    def __init__(self, result, library, outputs, final):
        self.result, self.library, self.outputs, self.final = result, library, outputs, final
        self.places = Places(result, library, outputs, final)
        self.figures, self.made = None, {}

    def content(self, ident):
        return self.library.content(ident, self.outputs)

    def wanted(self, rel, content):
        """[(place in the file, recipe)] that may be right."""
        if rel == 'multiplayer-ui.bin':
            return multiplayer_pictures(self.places, content)
        if not rel.startswith('menu/texture_x4/'):
            return []
        stock, new = self.places.textures(rel), {}
        for at, end, name in delta.textures(content):
            name = name.decode('latin1')
            if content[at + 16] == 13 and name not in stock:
                new[name] = at + struct.unpack_from('<I', content, at + 24)[0], end
        for name, (at, end) in new.items():
            if content[at:end] in self.made:
                self.found.append((at, end - at, *self.made[content[at:end]]))
        new = {name: spot for name, spot in new.items() if content[spot[0]:spot[1]] not in self.made}
        if not new:
            return []
        recipes = []
        if rel == CLASS_ART:
            self.figures = self.figures or Figures(self.places, self.result)
            recipes = [*class_pictures(self.places, self.result, new, self.figures).items()]
            recipes += [(r.name, r) for r in list_pictures(self.places, self.result, new, self.figures)]
        elif rel.endswith('/itemicon.dat'):
            recipes = [(r.name, r) for r in charm_pictures(self.places, rel, new)]
        elif rel.endswith('/com_icon.dat'):
            recipes = [(r.name, r) for r in button_pictures(self.places, self.result, new)]
        return [(new[name][0], recipe) for name, recipe in recipes if name in new]

    def helper(self, rel, content, source_number):
        """(steps, own bytes, content) of the helper file or None, and [(place, size, ident, place in there)] for the file."""
        self.found, number, chosen = [], ('out', len(self.outputs)), {}
        drawn, out, steps, own = {}, bytearray(), b'', b''
        for at, recipe in self.wanted(rel, content):
            key = repr(recipe.steps), bytes(recipe.own)
            if key not in drawn:
                drawn[key] = draw(recipe.steps, bytes(recipe.own), self.content)
            picture = drawn[key]
            right = sum(b - a for a, b in delta.equal_runs(content, at, picture, 0, len(picture), delta.BLOCK))
            if right * 4 >= len(picture) and right > chosen.get(at, (0,))[0]:
                chosen[at] = right, key, recipe
        spots = {}
        for at, (_right, key, recipe) in chosen.items():
            if key not in spots:
                spots[key] = len(out)
                out += drawn[key]
                a, b = recipe.encode(source_number)
                steps, own = steps + a, own + b
                self.made.setdefault(drawn[key], (number, spots[key]))
            self.found.append((at, len(drawn[key]), number, spots[key]))
        return (steps, own, bytes(out)) if out else None, self.found
