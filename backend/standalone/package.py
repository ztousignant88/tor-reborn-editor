"""standalone-project.dat: the project as differences to the player's own game.

    "TORSTAND", format (4 bytes), CRC-32 of the rest (4 bytes), then chunks:
    tag (4), stored size (4), real size (4), zlib data
INFO  lines "name=value" for the loader and the editor
GAME  the original files it needs: path, first 12 bytes of the SHA-1, real size
FILE  the files it makes, in this order: where, path, how it is stored, member name, real size,
      first 12 bytes of the SHA-1 of the content, size of its steps, size of its own bytes
      (where 3: a file that is only drawn as a source for the files after it, see pictures.py)
NEWS  new entries for the game's file list: directory, number, path
EDIT  project.json, for the editor
BODY  one for every file: steps, then own bytes
Numbers are varints, texts are UTF-8 with their length in front.
"""
import hashlib
import json
import re
import struct
import zlib
from contextlib import contextmanager

from . import containers
from . import delta
from . import pictures

MAGIC, FORMAT = b'TORSTAND', 1
IN_GAME, BESIDE, EDITOR_ONLY = 0, 1, 2      # Data, beside the game's program, only for opening in the editor
HELPER = 3                                  # never written: pictures for the files after it (pictures.py)


def digest(data):
    return hashlib.sha1(data).digest()[:12]


def text(value):
    raw = value.encode('utf-8')
    return delta.varint(len(raw)) + raw


DAMAGED = 'The standalone project is damaged. Download it again.'
IN_DATA = re.compile(r"(?:[A-Za-z0-9_][A-Za-z0-9_ .()&'+-]*/)*[A-Za-z0-9_][A-Za-z0-9_ .()&'+-]*\.(?:dat|efz|bin)")
NEXT_TO_GAME = re.compile(r'(?:RougesReborn/)?[A-Za-z0-9][A-Za-z0-9_-]*(?:\.[A-Za-z0-9_-]+)*\.(?:bin|ini|flag|pak|json)')


def allowed(where, rel):
    """A package from the internet may only bring data files, and only where the mod keeps its files."""
    if where == HELPER:
        return rel == ''
    if where == BESIDE:
        return NEXT_TO_GAME.fullmatch(rel) is not None
    return where in (IN_GAME, EDITOR_ONLY) and IN_DATA.fullmatch(rel) is not None and '..' not in rel


LARGEST = 1 << 30                           # no part of a package is this large


def unzip(data, size):
    """Never more than the package says: a file from the internet could fill the memory otherwise."""
    if size > LARGEST:
        raise ValueError(DAMAGED)
    try:
        real = zlib.decompressobj().decompress(data, size + 1)
    except zlib.error:
        raise ValueError(DAMAGED) from None
    if len(real) != size:
        raise ValueError(DAMAGED)
    return real


def chunk(tag, data):
    small = zlib.compress(data, 9)
    return tag + struct.pack('<II', len(small), len(data)) + small


def figures(content, table, final, library):
    """The figures of the hiring screen (hire_sprites.py): where each is, and from which sprite it was cut."""
    from backend import art_registry
    paths = {e.id: e.path for d in art_registry.parse(table).directories if d.id == 20 for e in d.entries}
    out = []
    _version, palettes, count = struct.unpack_from('<IHH', content, 4)
    for i in range(count):
        actor, _family, _, at = struct.unpack_from('<HBBI', content, 12 + 1024 * palettes + 8 * i)
        width, height, _pivot, _ = struct.unpack_from('<4H', content, at)
        rel = paths.get(actor, '')
        if rel.lower() in final:
            out.append((at + 8, width, height, ('out', final[rel.lower()])))
        elif library.knows(rel):
            out.append((at + 8, width, height, ('game', library.knows(rel))))
    return out


def build(result, library, info, progress=lambda done, total, name: None):
    """result: what Apply would write (apply_result). Returns (package, report)."""
    # the menu comes last: some of its pictures are drawn from the sprites and colours of the project
    jobs = [(IN_GAME, rel, data) for rel, data in sorted(result.changed.items(), key=lambda f: f[0].startswith('menu/'))]
    jobs += [(BESIDE, name, data) for name, data in sorted(result.runtime.items())
             if name != 'dinput8.dll']
    final = {}
    jobs += [(EDITOR_ONLY, rel, data) for rel, data in sorted(result.project.items())
             if result.files[rel] != data]
    needed, outputs, files, bodies, report = [], [], [], [], []
    numbers, twins, studio = {}, {}, pictures.Studio(result, library, outputs, final)

    def source_number(ident):
        kind, value = ident
        if kind == 'out':
            return value * 2 + 1
        if value not in numbers:
            numbers[value] = len(needed)
            needed.append(value)
        return numbers[value] * 2

    for where, rel, _data in jobs:
        if not allowed(where, rel):
            raise ValueError(f'"{rel}" cannot be part of a standalone project.')
    def add(where, rel, kind, member, content, check, steps, own, pieces):
        outputs.append(content)
        files.append((where, rel, kind, member, len(content), check, len(steps), len(own)))
        bodies.append(chunk(b'BODY', steps + own))
        report.append({'where': where, 'path': rel, 'size': len(content), 'own': len(own), 'steps': len(steps),
                       'packed': len(bodies[-1]), 'sources': len({p[2] for p in pieces} - {None}),
                       'recoloured': any(p[4] for p in pieces)})

    for done, (where, rel, data) in enumerate(jobs):
        progress(done, len(jobs), rel)
        kind, member, content = containers.unpack(data)
        primary = None
        if where == EDITOR_ONLY and rel.lower() in final:
            primary = ('out', final[rel.lower()])
        elif where != BESIDE and library.knows(rel):
            primary = ('game', library.knows(rel))
        check = digest(content)
        if content and check in twins:      # map events bring the same file under many names
            pieces = [(0, len(content), ('out', twins[check]), 0, None)]
            content = outputs[twins[check]]
        else:
            helper, drawn = studio.helper(rel, content, source_number) if where != EDITOR_ONLY else (None, ())
            if helper:
                add(HELPER, '', 0, '', helper[2], digest(helper[2]), helper[0], helper[1], ())
            number = twins[check] = len(outputs)
            cut = figures(content, result.table, final, library) if where == BESIDE and rel == 'hire-sprites.bin' else ()
            pieces = delta.describe(content, number, primary, library, outputs, rel.lower().startswith('object/'), cut, drawn)
        steps, own = delta.encode(content, pieces, source_number)
        if where == IN_GAME:
            final[rel.lower()] = len(outputs)
        add(where, rel, kind, member, content, check, steps, own, pieces)
    game = b''.join(text(rel) + digest(library.stored(rel)) + delta.varint(len(library.content(('game', rel), outputs)))
                    for rel in needed)
    table = b''.join(delta.varint(where) + text(rel) + delta.varint(kind) + text(member) + delta.varint(size) + check
                     + delta.varint(steps) + delta.varint(own)
                     for where, rel, kind, member, size, check, steps, own in files)
    news = b''.join(delta.varint(r['directory']) + delta.varint(r['id']) + text(r['path']) for r in result.registrations
                    if r['path'] in result.files)
    lines = ''.join(f'{key}={" ".join(str(value).split())}\n' for key, value in info.items())
    body = b''.join((chunk(b'INFO', lines.encode('utf-8')), chunk(b'GAME', delta.varint(len(needed)) + game),
                     chunk(b'FILE', delta.varint(len(files)) + table), chunk(b'NEWS', news),
                     chunk(b'EDIT', json.dumps(result.meta, separators=(',', ':')).encode('utf-8')), *bodies))
    return MAGIC + struct.pack('<II', FORMAT, zlib.crc32(body)) + body, report


class Reader:
    def __init__(self, data):
        self.data, self.at = data, 0

    def number(self):
        value = shift = 0
        while True:
            byte = self.data[self.at]
            self.at += 1
            value |= (byte & 127) << shift
            shift += 7
            if byte < 128:
                return value

    def raw(self, size):
        piece = self.data[self.at:self.at + size]
        if len(piece) != size:
            raise ValueError(DAMAGED)
        self.at += size
        return piece

    def text(self):
        return self.raw(self.number()).decode('utf-8')


@contextmanager
def checked():
    try:
        yield
    except (IndexError, KeyError, UnicodeDecodeError, struct.error, json.JSONDecodeError, delta.Damaged):
        raise ValueError(DAMAGED) from None


class Package:
    def __init__(self, data):
        with checked():
            self._open(data)

    def _open(self, data):
        if data[:8] != MAGIC:
            raise ValueError('This is not a standalone project.')
        version, check = struct.unpack_from('<II', data, 8)
        if version != FORMAT:
            raise ValueError('This standalone project needs a newer version of the editor.')
        if zlib.crc32(data[16:]) != check:
            raise ValueError(DAMAGED)
        self.bodies, at, found = [], 16, {}
        while at < len(data):
            tag = data[at:at + 4]
            small, size = struct.unpack_from('<II', data, at + 4)
            part = data[at + 12:at + 12 + small]
            at += 12 + small
            if tag == b'BODY':
                self.bodies.append((part, size))
            else:
                found[tag] = unzip(part, size)
        self.info = dict(line.split('=', 1) for line in found[b'INFO'].decode('utf-8').splitlines())
        reader = Reader(found[b'GAME'])
        self.needs = [(reader.text(), reader.raw(12), reader.number()) for _ in range(reader.number())]
        reader = Reader(found[b'FILE'])
        self.files = [(reader.number(), reader.text(), reader.number(), reader.text(), reader.number(), reader.raw(12),
                       reader.number(), reader.number()) for _ in range(reader.number())]
        if not all(allowed(where, rel) for where, rel, *_ in self.files) or not all(allowed(IN_GAME, rel) for rel, *_ in self.needs):
            raise ValueError(DAMAGED)
        reader, self.news = Reader(found[b'NEWS']), []
        while reader.at < len(reader.data):
            self.news.append({'directory': reader.number(), 'id': reader.number(), 'path': reader.text()})
        self.meta = json.loads(found[b'EDIT'])

    def rebuild(self, read, places=(IN_GAME, BESIDE), only=None):
        """{(where, path): (kind, member, content)} from the player's own files. read(path) -> stored file.
        only: the (where, path) that are needed, if not all."""
        with checked():
            return self._rebuild(read, places, only)

    def _rebuild(self, read, places, only):
        game, made, out = {}, {}, {}

        def source(number, own):
            if number & 1:
                if number >> 1 > own:
                    raise ValueError(DAMAGED)
                return None if number >> 1 == own else make(number >> 1)
            index = number >> 1
            if index not in game:
                rel, check, size = self.needs[index]
                try:
                    stored = read(rel)
                except FileNotFoundError:
                    raise ValueError(f'Data/{rel} is missing. Verify the game files in Steam.') from None
                if digest(stored) != check:
                    raise ValueError(f'Data/{rel} is not the original file.')
                game[index] = containers.unpack(stored)[2]
                if len(game[index]) != size:
                    raise ValueError(f'Data/{rel} is not the original file.')
            return game[index]

        def make(index):
            if index not in made:
                where, rel, kind, member, size, check, steps, own = self.files[index]
                part, whole = self.bodies[index]
                body = unzip(part, whole)
                if whole != steps + own or size > LARGEST:
                    raise ValueError(DAMAGED)
                if where == HELPER:
                    content = pictures.draw(pictures.read_steps(body[:steps]), body[steps:], lambda number: source(number, index))
                else:
                    content = delta.rebuild(body[:steps], body[steps:], size, lambda number: source(number, index))
                if digest(content) != check:
                    raise ValueError(DAMAGED)
                made[index] = content
            return made[index]
        for index, (where, rel, kind, member, *_rest) in enumerate(self.files):
            if where in places and (only is None or (where, rel) in only):
                out[where, rel] = kind, member, make(index)
        return out


class GameLibrary(delta.Library):
    def __init__(self, game, index):
        import lzma
        self.game = game
        super().__init__(lzma.decompress(index), lambda rel: containers.unpack(game.read(rel))[2])

    def knows(self, rel):
        row = self.game.stock.get(rel.lower())
        return row[0] if row else None

    def stored(self, rel):
        return self.game.read(rel)
