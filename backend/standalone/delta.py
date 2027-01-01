"""Describe one file as pieces of other files plus the author's own bytes, and rebuild it.

A description is a list of pieces that covers the file from start to end:
    (at, size, source, place, table)
source None: the author's own bytes. Otherwise `size` bytes from `place` in that source; with a
256-byte `table` every byte goes through it (recoloured sprites).
"""
import re
import struct
import zlib
from array import array
from bisect import bisect_left, bisect_right
from collections import Counter
from itertools import chain, islice

from .containers import sheet
from tools.menu_mods.compiler.tor_formats import FormatError, Pakd

W = 24                      # length of a mark's window, as in scan.c
STEP = 32                   # every mark's checksum is a multiple of this
RUN = re.compile(rb'\0{8,}')
SHORT = re.compile(rb'\0{3,}')
BLOCK = re.compile(rb'\0{16,}')
TEXT = re.compile(rb'(?<![^\0])[^\0]{16,}')
VISIBLE = re.compile(rb'[^\0]+')


# ---- comparing -----------------------------------------------------------------------------
def same(a, i, b, j, most):
    """How many bytes from a[i] and b[j] on are equal."""
    n, step = 0, 64
    most = min(most, len(a) - i, len(b) - j)
    while n < most:
        k = min(step, most - n)
        if a[i + n:i + n + k] == b[j + n:j + n + k]:
            n += k
            step = min(step * 4, 1 << 20)
            continue
        while k > 1:
            half = k // 2
            if a[i + n:i + n + half] == b[j + n:j + n + half]:
                n += half
                k -= half
            else:
                k = half
        return n
    return most


def same_back(a, i, b, j, most):
    n = 0
    most = min(most, i, j)
    while n < most:
        k = min(256, most - n)
        if a[i - n - k:i - n] == b[j - n - k:j - n]:
            n += k
            continue
        while n < most and a[i - n - 1] == b[j - n - 1]:
            n += 1
        break
    return n


def equal_runs(a, i, b, j, size, runs=RUN):
    """[(start, end)] of equal runs of 8 bytes and more, relative to i."""
    size = min(size, len(a) - i, len(b) - j)
    if size <= 0:
        return []
    x = int.from_bytes(a[i:i + size], 'little') ^ int.from_bytes(b[j:j + size], 'little')
    return [m.span() for m in runs.finditer(x.to_bytes(size, 'little'))]


class Damaged(ValueError):
    pass


WHOLE = 1_500_000                       # files up to this size are looked at completely in the first round


def telling(piece):
    return len(set(piece)) >= 6


# ---- parts of a pack -----------------------------------------------------------------------
def textures(data, start=0, end=None):
    """[(start, end, name)] of the pictures ("btx") in it, headers included."""
    out, at, end = [], start, len(data) if end is None else end
    while True:
        at = data.find(b'btx\0', at, end)
        if at < 0:
            return out
        stop = at + 4
        if at + 52 <= end:
            width, height, row = struct.unpack_from('<HHI', data, at + 8)
            begin, title = struct.unpack_from('<I8xI', data, at + 24)
            size = row * height if data[at + 16] != 13 else width * height
            if 40 <= title < begin <= 1024 and width and height and size and at + begin + size <= end:
                stop = at + begin + size
                out.append((at, stop, data[at + title:at + begin].split(b'\0')[0]))
        at = stop


def leaves(data):
    """[(path, start, end)] of everything in nested packs, without gaps. Pictures go by their names."""
    out, seen = [], Counter()

    def pictures(start, end, path):
        done = start
        for a, b, name in textures(data, start, end):
            seen[name] += 1
            if a > done:
                out.append((('before', name, seen[name]), done, a))
            out.append((('picture', name, seen[name]), a, b))
            done = b
        if end > done:
            out.append((path, done, end))

    def walk(start, end, path):
        body = data[start:end]
        if body[:4] == b'pakd':
            try:
                pack = Pakd(body)
            except FormatError:
                pack = None
            if pack and len(pack):
                out.append((path + ('head',), start, start + pack.offsets[0]))
                stops = pack.offsets[1:] + [pack.total_size]
                for i, (a, b) in enumerate(zip(pack.offsets, stops)):
                    if b > a:
                        walk(start + a, start + b, path + (i,))
                if start + pack.total_size < end:
                    out.append((path + ('tail',), start + pack.total_size, end))
                return
        pictures(start, end, path)
    walk(0, len(data), ())
    return out


class Source:
    def __init__(self, ident, data):
        self.ident, self.data = ident, data
        self._leaves = self._pictures = None

    @property
    def leaves(self):
        if self._leaves is None:
            self._leaves = {path: (a, b) for path, a, b in leaves(self.data)}
        return self._leaves

    @property
    def pictures(self):
        if self._pictures is None:
            self._pictures = {}
            for path, (a, _b) in self.leaves.items():
                if path[:1] == ('picture',):
                    self._pictures.setdefault(path[1], []).append((self.ident, a))
        return self._pictures


# ---- one file against one source -------------------------------------------------------------
def _find(new, at, end, old, near):
    """The next place where `new` goes on like `old`: (at, place), or how far there is none."""
    low, high = max(0, near - (1 << 16)), min(len(old), near + (1 << 20))
    probe, tried = at, 0
    while probe + W <= end and tried < 60:
        window = new[probe:probe + W]
        if telling(window):
            tried += 1
            hit = old.find(window, near, high)
            if hit < 0:
                hit = old.find(window, low, near + W)
            if hit >= 0:
                back = same_back(new, probe, old, hit, probe - at)
                return probe - back, hit - back, tried
        far = probe - at
        probe += 16 if far < 256 else 128 if far < 4096 else 2048
    return probe if probe + W <= end else end


def in_place(new, start, end, old, near):
    """Runs that are where they always were, or [] if that is less than half of it."""
    runs, total = [], 0
    for far in range(0, min(end - start, len(old) - near), 1 << 20):
        for a, b in equal_runs(new, start + far, old, near + far, min(1 << 20, end - start - far)):
            total += b - a
            if b - a >= 64 or telling(new[start + far + a:start + far + b]):
                if runs and runs[-1][1] == far + a:
                    runs[-1] = runs[-1][0], far + b
                else:
                    runs.append((far + a, far + b))
    return runs if total * 2 >= end - start else []


def against(new, start, end, source, near, out):
    """Cover new[start:end] with pieces of `source`; what is not found becomes own bytes."""
    done, state = 0, [start, 0]
    for a, b in in_place(new, start, end, source.data, near):
        if a > done:
            _search(new, start + done, start + a, source, near + done, out, state)
        out.append((start + a, b - a, source.ident, near + a, None))
        done = b
    if start + done < end:
        _search(new, start + done, end, source, near + done, out, state)


def _search(new, start, end, source, near, out, state):
    """state: from where to search again, and how many searches in a row brought nothing."""
    old, at = source.data, start
    while at < end:
        n = same(new, at, old, near, end - at) if near < len(old) else 0
        if n >= 8 or n and at + n == end:
            out.append((at, n, source.ident, near, None))
            at += n
            near += n
            continue
        # changed in place?
        hop = None
        for size in (256, 4096):
            runs = [(a, b) for a, b in equal_runs(new, at, old, near, min(size, end - at)) if a]
            good = next((i for i, (a, b) in enumerate(runs) if b - a >= 64 or telling(new[at + a:at + b])), None)
            if good is not None:
                hop = runs[:good + 1]
                break
        if hop and hop[-1][0] <= 256:
            pass
        else:
            found = None
            if at >= state[0]:
                found = _find(new, at, end, old, near)
                if not isinstance(found, tuple):    # look less and less often in a stretch that is simply new
                    state[1] += 1
                    state[0], found = min(found, at + (256 << min(state[1], 12))), None
                elif found[2] <= 4 or same(new, found[0], old, found[1], end - found[0]) >= 1024:
                    state[1] = 0
                else:                               # a crumb after a long search
                    state[1] += 1
                    state[0] = found[0] + (256 << min(state[1], 12))
            if found and (not hop or found[0] - at < hop[-1][0]):
                if found[0] > at:
                    out.append((at, found[0] - at, None, 0, None))
                at, near, _ = found
                continue
            far = 0
            while not hop and far < end - at:       # window after window, overlapping a little
                for a, b in equal_runs(new, at + far, old, near + far, min(65536, end - at - far)):
                    if far + a and (b - a >= 64 or telling(new[at + far + a:at + far + b])):
                        hop = [(far + a, far + b)]
                        break
                far += 65536 - 64
            if not hop:
                out.append((at, end - at, None, 0, None))
                return
        last = 0
        for a, b in hop[:-1]:
            if a > last:
                out.append((at + last, a - last, None, 0, None))
            out.append((at + a, b - a, source.ident, near + a, None))
            last = b
        a = hop[-1][0]
        if a > last:
            out.append((at + last, a - last, None, 0, None))
        at += a
        near += a


def identical(new, start, end, source, library, outputs, number):
    """(ident, place) of this very picture somewhere in the game or in an earlier file of the project."""
    picture = new[start:end]
    if source:
        name = next(name for a, _b, name in textures(new, start, end) if a == start)
        for ident, at in source.pictures.get(name, ()):
            if source.data[at:at + end - start] == picture:
                return ident, at
    spot = library.picture(picture)
    if spot and library.content(spot[0], outputs)[spot[1]:spot[1] + end - start] == picture:
        return spot
    tried, step = set(), max(65536, (end - start) // 4)         # looking into a few places of a big one is enough
    for key, mark in chain.from_iterable(marks(new, a, min(end, a + 65536)) for a in range(start, end, step)):
        hit = library.look(key)
        if not hit or hit[0] == ('out', number):
            continue
        spot = hit[0], hit[1] - (mark - start)
        if spot[1] < 0 or spot in tried:
            continue
        tried.add(spot)
        if library.content(hit[0], outputs)[spot[1]:spot[1] + end - start] == picture:
            return spot
        if len(tried) == 12:
            break
    return None


def namesake(new, start, end, title, source, library, outputs):
    """The game's picture of this name that is most like it: (Source, place)."""
    best, size = (0, None, 0), end - start
    places = [(source.ident, at) for ident, at in source.pictures.get(title, ())] if source else []
    for ident, at in places + list(islice(library.pictures(title), 8)):
        old = source.data if source and ident == source.ident else library.content(ident, outputs)
        equal = sum(b - a for a, b in equal_runs(new, start, old, at, min(size, len(old) - at)))
        if equal > best[0]:
            best = equal, ident, at
    if best[0] * 8 < size:
        return None
    return source if source and best[1] == source.ident else Source(best[1], library.content(best[1], outputs)), best[2]


def compare(new, source, twin=lambda start, end, is_picture: None, kin=lambda start, end, title: None):
    """Go part by part, so that a part that grew doesn't disturb the others."""
    out, follow = [], 0
    for path, start, end in leaves(new):
        known = twin(start, end, path[:1] == ('picture',))
        if known:
            out.append((start, end - start, *known, None))
            if source and known[0] == source.ident:
                follow = known[1] + end - start
            continue
        if path[:1] == ('picture',):
            known = kin(start, end, path[1])
            if known:
                against(new, start, end, *known, out)
                if known[0] is source:
                    follow = known[1] + end - start
                continue
        if not source:
            out.append((start, end - start, None, 0, None))
            continue
        place = source.leaves.get(path)
        near = follow
        if place and place[0] != follow:
            n = min(end - start, 65536)
            here = same(new, start, source.data, follow, n)
            there = same(new, start, source.data, place[0], n)
            if there >= here:
                near = place[0]
        before = len(out)
        against(new, start, end, source, near, out)
        follow = next((p[3] + p[1] + end - p[0] - p[1] for p in reversed(out[before:]) if p[2] is not None), near + end - start)
    return out


def texts(new, pieces, source):
    """Single texts that ended up somewhere else are found by how they begin."""
    if not any(p[2] is None and p[1] >= 16 for p in pieces):
        return pieces
    old, first, found = source.data, {}, []
    for m in TEXT.finditer(old):
        first.setdefault(old[m.start():m.start() + 16], m.start())
    for at, size, ident, _place, _table in pieces:
        if ident is not None or size < 16:
            continue
        done = at
        for m in TEXT.finditer(new, at, at + size):
            place = first.get(new[m.start():m.start() + 16])
            if place is None or m.start() < done:
                continue
            back = same_back(new, m.start(), old, place, m.start() - done)
            size_there = back + same(new, m.start(), old, place, at + size - m.start())
            found.append((m.start() - back, size_there, source.ident, place - back, None))
            done = m.start() - back + size_there
    return _splice(pieces, found, 16) if found else pieces


def blocks(new, pieces, ident, old):
    """Short strips of pictures and tables (64 bytes and more): the source in blocks of 32 bytes, looked up directly."""
    own = [p for p in pieces if p[2] is None and p[1] >= 64]
    total = sum(p[1] for p in own)
    if total < 4096 or len(old) > 40_000_000:
        return pieces
    step = 1 if total < 400_000 else 4          # tables and textures sit at multiples of four, figures anywhere
    first, found = {}, []
    for at in range(0, len(old) - 31, 32):
        window = old[at:at + 32]
        if window not in first:
            first[window] = at
    for at, size, *_ in own:
        end, done, t = at + size, at, at + -at % step
        while t + 32 <= end:
            window = new[t:t + 32]
            place = first.get(window)
            if place is None or not telling(window):
                t += step
                continue
            back = same_back(new, t, old, place, t - done)
            ahead = same(new, t, old, place, end - t)
            if back + ahead >= 48:
                found.append((t - back, back + ahead, ident, place - back, None))
                done = t + ahead
            t = max(t + step, done + -done % step)
    return _splice(pieces, found, 48) if found else pieces


def moved(new, pieces, content, hints=None):
    """Things that moved usually moved together: try the most frequent distances on everything still own."""
    ways, out = Counter(hints or ()), []
    for at, size, ident, place, table in pieces:
        if ident is not None and table is None and content(ident) is not None:
            ways[ident, place - at] += min(size, 4096)
    ways = [(ident, way, content(ident)) for (ident, way), _ in ways.most_common(12)]
    for number, piece in enumerate(pieces):
        at, size, ident, _place, _table = piece
        best, much = None, 0
        if ident is None and size >= 16:
            near = {(p[2], p[3] - p[0]) for p in pieces[max(0, number - 4):number + 5] if p[2] is not None and p[4] is None}
            near = [(ident, way, content(ident)) for ident, way in near if content(ident) is not None]
            for ident, way, old in ways + near:
                if 0 <= at + way < len(old):
                    runs = [(a, b) for a, b in equal_runs(new, at, old, at + way, size) if b - a >= 64 or b - a >= 16 and telling(new[at + a:at + b])]
                    if sum(b - a for a, b in runs) > much:
                        best, much = (ident, way, runs), sum(b - a for a, b in runs)
        if not best:
            out.append(piece)
            continue
        done = 0
        for a, b in best[2]:
            if a > done:
                out.append((at + done, a - done, None, 0, None))
            out.append((at + a, b - a, best[0], at + a + best[1], None))
            done = b
        if done < size:
            out.append((at + done, size - done, None, 0, None))
    return out


# ---- the rest of the game --------------------------------------------------------------------
def _key(window):
    h = 14695981039346656037
    for byte in window:
        h = (h ^ byte) * 1099511628211 & 0xffffffffffffffff
    return h >> 32


def marks(data, start, end):
    """[(key, at)] of all marks in a stretch."""
    crc, out = zlib.crc32, []
    for at in range(start, end - W + 1):
        if not crc(data[at:at + W]) & (STEP - 1):
            window = data[at:at + W]
            if telling(window):
                out.append((_key(window), at))
    return out


class Library:
    """The search index of the untouched game plus everything the project itself already brought."""

    def __init__(self, blob, read):
        n, m, s, r = struct.unpack_from('<4I', blob)
        at = 16
        end = at
        for _ in range(n):
            end = blob.index(b'\0', end) + 1
        self.names = blob[at:end - 1].decode().split('\0')

        def take(kind, count):
            nonlocal end
            a = array(kind)
            size = a.itemsize * count
            a.frombytes(blob[end:end + size])
            end += size
            return a
        steps = take('I', m)
        total = 0
        for i, step in enumerate(steps):
            total += step
            steps[i] = total
        self.keys, self.files, self.places = steps, take('H', m), take('I', m)
        self.sheets = [struct.unpack_from('<HIHHH', blob, end + 12 * i) for i in range(s)]
        end += 12 * s
        self.shape_keys, self.shape_sheets, self.shape_rows = take('I', r), take('H', r), take('H', r)
        (n,) = struct.unpack_from('<I', blob, end)
        end += 4
        self.titles, self.wholes, self.title_files, self.title_places = take('I', n), take('I', n), take('H', n), take('I', n)
        self.exact = {whole: i for i, whole in enumerate(self.wholes)}
        self.read = read                # name of a game file -> its content, unpacked
        self.own = {}                   # key -> (number of an earlier output, place)
        self.cache = {}

    def look(self, key):
        i = bisect_left(self.keys, key)
        if i < len(self.keys) and self.keys[i] == key:
            return ('game', self.names[self.files[i]]), self.places[i]
        return self.own.get(key)

    def picture(self, piece):
        """Where the game has a picture that is probably exactly this one."""
        i = self.exact.get(zlib.crc32(piece))
        return None if i is None else (('game', self.names[self.title_files[i]]), self.title_places[i])

    def pictures(self, title):
        """Where the game has pictures of this name."""
        key = zlib.crc32(title)
        i = bisect_left(self.titles, key)
        while i < len(self.titles) and self.titles[i] == key:
            yield ('game', self.names[self.title_files[i]]), self.title_places[i]
            i += 1

    def content(self, ident, outputs):
        if ident[0] == 'out':
            return outputs[ident[1]]
        if ident not in self.cache:
            while sum(map(len, self.cache.values())) > 150_000_000:
                self.cache.pop(next(iter(self.cache)))
            self.cache[ident] = self.read(ident[1])
        return self.cache[ident]

    def votes(self, data):
        """Which files does this new file resemble? Looks at up to 1.5 MB of it, spread out."""
        size = len(data)
        if size <= WHOLE:
            spans = [(0, size)]
        else:
            spans = [(a, a + 65536) for a in range(0, size - 65536, (size - 65536) // 22)]
        found, count, ways = [], Counter(), Counter()
        for a, b in spans:
            for key, at in marks(data, a, b):
                found.append((key, at))
                hit = self.look(key)
                if hit:
                    count[hit[0]] += 1
                    ways[hit[0], hit[1] - at] += 1
        return found, count, Counter({way: 1000 * n for way, n in ways.items() if n > 20})

    def shapes(self, picture, width, height):
        """Which of the game's sprites have the same outline?"""
        mask, count = picture.translate(b'\0' + b'\1' * 255), Counter()
        for y in range(0, height, 8):
            row = mask[y * width:(y + 1) * width]
            if row.count(b'\0\1') >= 2:
                key = zlib.crc32(row)
                i = bisect_left(self.shape_keys, key)
                while i < len(self.shape_keys) and self.shape_keys[i] == key:
                    if self.shape_rows[i] == y:
                        count[self.shape_sheets[i]] += 1
                    i += 1
        return count


def elsewhere(new, pieces, library, outputs, number, known=None, least=64):
    """Look in the rest of the game (and in earlier files of the project) for what is still 'own'."""
    out, places = [], [at for _key, at in known or ()]
    for piece in pieces:
        at, size, ident, _place, _table = piece
        if ident is not None or size < 48:
            out.append(piece)
            continue
        end, done = at + size, at
        for key, mark in marks(new, at, end) if known is None else known[bisect_left(places, at):bisect_right(places, end - W)]:
            if mark < done:
                continue
            hit = library.look(key)
            if hit is None:
                library.own.setdefault(key, (('out', number), mark))
                continue
            source, place = hit
            old = library.content(source, outputs) if source != ('out', number) else new
            if old[place:place + W] != new[mark:mark + W]:
                continue
            back = same_back(new, mark, old, place, mark - done)
            ahead = same(new, mark, old, place, end - mark)
            if back + ahead < least:
                continue
            if mark - back > done:
                out.append((done, mark - back - done, None, 0, None))
            out.append((mark - back, back + ahead, source, place - back, None))
            done = mark + ahead
        if done < end:
            out.append((done, end - done, None, 0, None))
    return out


# ---- recoloured sprites ------------------------------------------------------------------------
def colour_table(old, new, bits):
    """The best "this colour becomes that colour" between two pictures of the same size."""
    pairs = Counter(zip(old, new))
    if bits == 4:
        half = Counter()
        for (a, b), n in pairs.items():
            half[a & 15, b & 15] += n
            half[a >> 4, b >> 4] += n
        pairs = half
    best, table = {}, list(range(16 if bits == 4 else 256))
    for (a, b), n in pairs.items():
        if n > best.get(a, 0):
            best[a] = n
            table[a] = b
    if bits == 4:
        return bytes(table[i & 15] | table[i >> 4] << 4 for i in range(256))
    return bytes(table)


def recolour(new, pieces, library, primary, outputs):
    """If the sprite's picture is a recoloured picture of the game, say so."""
    from .containers import dots
    place = sheet(new)
    if not place:
        return pieces
    at, width, height, bits = place
    size = width * height * bits // 8
    end = at + size
    own = sum(min(p[0] + p[1], end) - max(p[0], at) for p in pieces if p[2] is None and p[0] < end and p[0] + p[1] > at)
    if own < 256:
        return pieces
    choices = []
    if primary is not None:
        old = sheet(primary.data)
        if old and old[1] == width and old[3] == bits:
            choices.append((primary.ident, old[0], old[2]))
    for number, _ in library.shapes(dots(new, place), width, height).most_common(3):
        name, start, w, h, b = library.sheets[number]
        ident = ('game', library.names[name])
        if w == width and b == bits and all(c[0] != ident for c in choices):
            choices.append((ident, start, h))
    picture, best = new[at:end], None
    for ident, start, rows in choices:
        part = min(size, width * rows * bits // 8)
        old = library.content(ident, outputs)[start:start + part]
        table = colour_table(old, picture[:part], bits)
        made = old.translate(table)
        runs = equal_runs(picture, 0, made, 0, part)
        # Empty stretches say nothing about a likeness.
        filled = sum(b - a - picture.count(0, a, b) for a, b in runs)
        left = size - sum(b - a for a, b in runs)
        if left < own and filled and (best is None or left < best[0]):
            best = (left, ident, start, table, runs)
    if best is None or best[0] > own * 0.8:
        return pieces
    _left, ident, start, table, runs = best
    if table == bytes(range(256)):
        table = None
    out = [p for p in cut(pieces, 0, at)]
    last = 0
    for a, b in runs:
        if a > last:
            out.append((at + last, a - last, None, 0, None))
        out.append((at + a, b - a, ident, start + a, table))
        last = b
    if last < size:
        out.append((at + last, size - last, None, 0, None))
    return out + cut(pieces, end, len(new))


def patchwork(new, pieces, library, outputs):
    """Figures cut out of other sprites: one matching row leads to the rows above and below it.
    The search index names the sprites; the rest is then looked up in these sprites directly."""
    place = sheet(new)
    if not place:
        return pieces
    at, width, height, bits = place
    row = width * bits // 8
    end = at + row * height
    sheets = {('game', library.names[s[0]]): s for s in library.sheets}
    used = Counter()

    def indexed(own):
        for first, last in own:
            for key, mark in marks(new, max(first, at), min(last, end)):
                hit = library.look(key)
                if hit and hit[0] in sheets:
                    yield hit[0], mark, hit[1]

    def direct(own):
        """One try for every few rows of what is left; gives up where nothing is found for long."""
        missed, best = 0, [i for i, _ in used.most_common(6)]
        for first, last in own:
            first, last = max(first, at), min(last, end)
            if (first - at) // row % 5 or missed > 80:
                continue
            for mark in range(first, last - W + 1, W):
                if not telling(new[mark:mark + W]):
                    continue
                for ident in best:
                    _n, start, other, rows, depth = sheets[ident]
                    hit = library.content(ident, outputs).find(new[mark:mark + W], start, start + other * rows * depth // 8)
                    if hit >= 0:
                        missed = 0
                        yield ident, mark, hit
                        break
                else:
                    missed += 1
    for hits in (indexed, direct):
        own = [(p[0], p[0] + p[1]) for p in pieces if p[2] is None and p[0] < end and p[0] + p[1] > at and p[1] >= 4]
        found = _follow(new, own, hits(own), place, sheets, library, outputs, used)
        pieces = _splice(pieces, found)
        if not used:
            break
    return pieces


def _follow(new, own, hits, place, sheets, library, outputs, used):
    at, width, height, bits = place
    row = width * bits // 8
    end = at + row * height
    starts, found, seen = [a for a, _ in own], [], set()

    def gaps(a, b):
        i = max(0, bisect_right(starts, a) - 1)
        while i < len(own) and own[i][0] < b:
            c, d = max(a, own[i][0]), min(b, own[i][1])
            if d > c:
                yield c, d
            i += 1
    for ident, mark, place_there in hits:
        _name, start, other, rows, depth = sheets[ident]
        step = other * depth // 8
        if depth != bits or not start <= place_there < start + step * rows:
            continue
        old = library.content(ident, outputs)
        if old[place_there:place_there + W] != new[mark:mark + W]:
            continue
        shift = ((place_there - start) % step - (mark - at) % row, (place_there - start) // step - (mark - at) // row)
        if (ident, shift, (mark - at) // row // 16) in seen:
            continue
        before = len(found)
        for way in (1, -1):
            missed, k = 0, 0 if way == 1 else -1
            while missed < 6:
                t, s = mark + k * row, place_there + k * step
                if not at <= t < end or not start <= s < start + step * rows:
                    break
                k += way
                left, right = min((t - at) % row, (s - start) % step, 96), min(row - (t - at) % row, step - (s - start) % step, 96)
                good = False
                for a, b in equal_runs(new, t - left, old, s - left, left + right):
                    a, b = t - left + a, t - left + b
                    good |= a <= t < b or new.count(0, a, b) < b - a
                    for c, d in gaps(a, b):
                        if d - c >= 4 and new.count(0, c, d) < d - c:
                            found.append((c, d - c, ident, c - t + s, None))
                if good:
                    missed = 0
                    seen.add((ident, shift, (t - at) // row // 16))
                else:
                    missed += 1
        if len(found) > before:
            used[ident] += 1
    return found


def cutouts(new, pieces, figures, content):
    """Single figures that were cut out of a known sprite: [(at, width, height, ident of the sprite)]."""
    found = []
    for at, width, height, ident in figures:
        old = content(ident)
        place = sheet(old)
        if not place or place[3] != 8:
            continue
        start, across, rows, _bits = place
        end, open_dots, tried = start + across * rows, bytearray(new[at:at + width * height]), 0
        for run in VISIBLE.finditer(bytes(open_dots)):
            a, b = run.start(), min(run.end(), (run.start() // width + 1) * width)
            if b - a < 6 or tried >= 60 + 2 * height or not any(open_dots[a:b]):
                continue
            tried += 1
            hit = old.find(new[at + a:at + b], start, end)
            if hit < 0:                     # two parts of the body can meet in this row
                b = a + (b - a) // 2
                hit = old.find(new[at + a:at + b], start, end) if b - a >= 6 else -1
            if hit < 0 or (hit - start) % across + b - a > across:
                continue
            left, top = (hit - start) % across - a % width, (hit - start) // across - a // width
            for y in range(max(0, -top), min(height, rows - top)):
                x0, x1 = max(0, -left), min(width, across - left)
                t, o = y * width + x0, start + (y + top) * across + left + x0
                for c, d in equal_runs(new, at + t, old, o, x1 - x0, SHORT):
                    # only what is still open, and only if there is something to see
                    while c < d and not open_dots[t + c]:
                        c += 1
                    while d > c and not open_dots[t + d - 1]:
                        d -= 1
                    if d - c >= 3 and all(open_dots[t + c:t + d]) or d - c >= 6 and any(open_dots[t + c:t + d]):
                        found.append((at + t + c, d - c, ident, o + c, None))
                        open_dots[t + c:t + d] = bytes(d - c)
    return _splice(pieces, found, 3) if found else pieces


def _splice(pieces, found, least=4):
    """Put what was found into the own stretches it lies in."""
    found.sort(key=lambda p: (p[0], -p[1]))
    out, i = [], 0
    for piece in pieces:
        if piece[2] is not None:
            out.append(piece)
            continue
        done, stop = piece[0], piece[0] + piece[1]
        while i < len(found) and found[i][0] < stop:
            a, n, ident, s, _ = found[i]
            i += 1
            late = max(0, done - a)
            if n - late < least:
                continue
            a, n, s = a + late, n - late, s + late
            if a > done:
                out.append((done, a - done, None, 0, None))
            out.append((a, n, ident, s, None))
            done = a + n
        if done < stop:
            out.append((done, stop - done, None, 0, None))
    return out


def cut(pieces, start, end):
    out = []
    for at, size, ident, place, table in pieces:
        a, b = max(at, start), min(at + size, end)
        if b > a:
            out.append((a, b - a, ident, place + a - at if ident is not None else 0, table))
    return out


def lay_over(pieces, found):
    """Put these pieces in place of whatever is there."""
    out, i, done = [], 0, 0

    def until(end):
        nonlocal i, done
        while i < len(pieces) and pieces[i][0] < end:
            at, size, ident, place, table = pieces[i]
            a, b = max(at, done), min(at + size, end)
            if b > a:
                out.append((a, b - a, ident, place + a - at if ident is not None else 0, table))
            if at + size > end:
                break
            i += 1
        done = max(done, end)
    for piece in found:
        until(piece[0])
        out.append(piece)
        done = piece[0] + piece[1]
        while i < len(pieces) and pieces[i][0] + pieces[i][1] <= done:
            i += 1
    until(pieces[-1][0] + pieces[-1][1] if pieces else 0)
    return out


def fills(new, pieces, number, least=48):
    """Empty areas and other patterns that go on and on: a copy of what stands 16 bytes before."""
    found = []
    for at, size, ident, *_ in pieces:
        if ident is None and size >= 2 * least:
            found += [(at + 16 + a, b - a, ('out', number), at + a, None) for a, b in equal_runs(new, at + 16, new, at, size - 16) if b - a >= least]
    return _splice(pieces, found, least) if found else pieces


# ---- all of it ---------------------------------------------------------------------------------
def describe(new, number, primary, library, outputs, is_sprite=False, figures=(), drawn=()):
    """primary: ident of the file it was made from, or None if nobody knows. drawn: see pictures.Studio."""
    seen, ways = [], None
    if primary is None and len(new) >= 256:
        seen, count, ways = library.votes(new)
        if count:
            best = count.most_common(1)[0]
            if best[1] >= 3 or best[1] * 2 >= len(seen):
                primary = best[0]
    source = Source(primary, library.content(primary, outputs)) if primary is not None else None
    def twin(start, end, is_picture):
        for ident, way in ways or () if end - start >= 1024 else ():
            if start + way >= 0 and library.content(ident, outputs)[start + way:end + way] == new[start:end]:
                return ident, start + way
        return identical(new, start, end, source, library, outputs, number) if is_picture else None
    pieces = tidy(compare(new, source, twin,
                          lambda start, end, title: namesake(new, start, end, title, source, library, outputs)))
    if drawn:
        pieces = tidy(lay_over(pieces, [(at + a, b - a, ident, place + a, None) for at, size, ident, place in sorted(drawn)
                                        for a, b in equal_runs(new, at, library.content(ident, outputs), place, size, BLOCK)]))
    before = lambda ident: None if ident == ('out', number) else library.content(ident, outputs)
    if figures:
        pieces = cutouts(new, pieces, figures, before)
    if ways:                                # it can resemble several files
        pieces = tidy(moved(new, pieces, before, ways))
    if not is_sprite:
        pieces = tidy(fills(new, moved(new, pieces, before), number, 4096))    # only the vast ones: they cost time
    else:
        pieces = recolour(new, pieces, library, source, outputs)
        pieces = patchwork(new, pieces, library, outputs)
    complete = seen and len(new) <= WHOLE
    pieces = tidy(elsewhere(new, pieces, library, outputs, number, seen if complete else None))
    for key, at in seen:
        library.own.setdefault(key, (('out', number), at))
    if is_sprite:
        return pieces
    if source:
        pieces = texts(new, pieces, source)
    used = Counter()
    for _at, size, ident, _place, _table in pieces:
        if ident is not None and ident != ('out', number):
            used[ident] += size
    for ident, _ in used.most_common(6):
        pieces = blocks(new, pieces, ident, library.content(ident, outputs))
    return tidy(fills(new, moved(new, pieces, before), number))


def tidy(pieces):
    """Join neighbours that belong together."""
    out = []
    for piece in pieces:
        at, size, ident, place, table = piece
        if out:
            a, n, i, p, t = out[-1]
            if i == ident and t is table and (ident is None or p + n == place):
                out[-1] = (a, n + size, i, p, t)
                continue
        out.append(piece)
    return out


# ---- as bytes ----------------------------------------------------------------------------------
def varint(n):
    out = bytearray()
    while n > 127:
        out.append(n & 127 | 128)
        n >>= 7
    out.append(n)
    return bytes(out)


def encode(new, pieces, source_number):
    """(steps, own bytes). A step is a varint: the lowest two bits say what, the rest how much.
    0 own bytes, 1 copy, 2 move in the source, 3 other: lowest two bits 0 choose source, 1 table."""
    steps, own = bytearray(), bytearray()
    current, near, table = None, 0, None
    for at, size, ident, place, want in pieces:
        if ident is None:
            steps += varint(size << 2)
            own += new[at:at + size]
            near += size
            continue
        if ident != current:
            steps += varint(source_number(ident) << 4 | 3)
            current, near = ident, 0
        if want is not table and want != table:
            steps += varint((1 if want is None else 5) << 2 | 3)
            if want is not None:
                own += want
        table = want
        if place != near:
            move = place - near
            steps += varint((move << 1 if move >= 0 else (-move << 1) - 1) << 2 | 2)
        steps += varint(size << 2 | 1)
        near = place + size
    return bytes(steps), bytes(own)


def rebuild(steps, own, size, source):
    """The other way round. source(number) -> content. Checks every number, as the loader must."""
    out, at, near, taken, old, table = bytearray(), 0, 0, 0, b'', None
    while at < len(steps):
        value = shift = 0
        while True:
            byte = steps[at]
            at += 1
            value |= (byte & 127) << shift
            shift += 7
            if byte < 128:
                break
        what, n = value & 3, value >> 2
        if what == 0:
            if taken + n > len(own):
                raise Damaged('own bytes')
            out += own[taken:taken + n]
            taken += n
            near += n
        elif what == 1:
            if near < 0 or (near >= len(out) if old is out else near + n > len(old)) or len(out) + n > size:
                raise Damaged('copy')
            while n:                    # a piece of the file itself may run into what it is just making
                piece = old[near:near + n]
                out += piece.translate(table) if table else piece
                near += len(piece)
                n -= len(piece)
        elif what == 2:
            near += -((n + 1) >> 1) if n & 1 else n >> 1
        elif n & 3 == 0:
            old, near = source(n >> 2), 0
            if old is None:
                old = out               # a file may repeat pieces of itself
        elif n == 1:
            table = None
        elif n == 5:
            table = own[taken:taken + 256]
            taken += 256
            if len(table) != 256:
                raise Damaged('colour table')
        else:
            raise Damaged('step')
        if len(out) > size:
            raise Damaged('too long')
    if len(out) != size or taken != len(own):
        raise Damaged('length')
    return bytes(out)
