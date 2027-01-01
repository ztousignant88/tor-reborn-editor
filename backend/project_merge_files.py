"""The files of a project as the merge reads and changes them: unpacked once, packed again at the end."""
import struct
import zlib

from .standalone import containers
from tools.menu_mods.compiler.spell_icons import name_hash
from tools.menu_mods.compiler.tor_formats import Pakd, Xlce

BATTLE = 'battle/battle_data_release.dat'


def u16(data, at):
    return struct.unpack_from('<H', data, at)[0]


def put16(row, at, value):
    struct.pack_into('<H', row, at, value)


# ---- packs ------------------------------------------------------------------
def pack_ids(pack):
    """The numbers of the entries, or None if this pack has none."""
    head = 12 + 4 * len(pack)
    if not len(pack) or pack.offsets[0] - head - 4 < 4 * len(pack):
        return None
    ids = struct.unpack_from(f'<{len(pack)}I', pack.data, head)
    return list(ids) if any(ids) else None


def build_pack(entries, ids=None):
    """The layout of the game's own packs: head and every entry end on a multiple of 16."""
    count = len(entries)
    head = 12 + 4 * count + (4 * count if ids else 0) + 4
    at = (head + 15) & ~15
    offsets, body = [], bytearray()
    for data in entries:
        offsets.append(at + len(body))
        body += data
        body += bytes(-len(body) % 16)
    out = b'pakd' + struct.pack(f'<I{count}I', count, *offsets) + struct.pack('<I', at + len(body))
    if ids:
        out += struct.pack(f'<{count}I', *ids)
    return out.ljust(at, b'\0') + bytes(body)


def replaced(pack, changes):
    """The pack with other contents for some entries; head and numbers stay."""
    out = bytearray(pack.data[:pack.offsets[0]])
    for index in range(len(pack)):
        struct.pack_into('<I', out, 8 + 4 * index, len(out))
        out += changes.get(index, pack.entry(index))
    struct.pack_into('<I', out, 8 + 4 * len(pack), len(out))
    return bytes(out + pack.data[pack.total_size:])


# ---- tables with fixed rows ---------------------------------------------------
def table_with(table, rows):
    """The table with these rows, more or fewer than before; the end is padded like the game's."""
    header = bytearray(table.data[:table.header])
    struct.pack_into('<I', header, 4, len(rows))
    data = bytes(header) + b''.join(rows)
    return data + bytes(16 - len(data) % 16)


def rows_of(table):
    return [table.row(index) for index in range(table.count)]


# ---- compressed pictures ("ashg") ----------------------------------------------
def ashg_open(data):
    size, version, window = struct.unpack_from('<I', data, 8)[0], data[12], data[13] & 31
    if version == 0:
        return data[16:16 + size]
    if version != 2:
        raise ValueError('Unknown compressed picture')
    out, at, mask = bytearray(), 16, (1 << window) - 1
    while len(out) < size:
        first = data[at]
        if first < 128:
            out += data[at + 1:at + 1 + first]
            at += 1 + first
            if not first:
                raise ValueError('Damaged compressed picture')
            continue
        value = (first & 127) << 8 | data[at + 1]
        at += 2
        distance, length = (value & mask) + 1, (value >> window) + 3
        if distance > len(out):
            raise ValueError('Damaged compressed picture')
        while length:
            piece = out[-distance:][:length]
            out += piece
            length -= len(piece)
    if len(out) != size:
        raise ValueError('Damaged compressed picture')
    return bytes(out)


def ashg_pack(content, like):
    """Like compressAshg in web/js/lib/ashg.js."""
    window = like[13] & 31
    window = window if 1 <= window <= 15 else 7
    out, last, before = bytearray(b'ashg' + bytes(8) + like[12:16]), {}, {}
    far, most, at, start, end = 1 << window, 3 + (32767 >> window), 0, 0, len(content)

    def literals(stop):
        for piece in range(start, stop, 127):
            part = content[piece:min(piece + 127, stop)]
            out.append(len(part))
            out.extend(part)
    while at < end:
        best = distance = 0
        limit = min(most, end - at)
        old = last.get(content[at:at + 3], -1) if limit >= 3 else -1
        while old >= 0 and at - old <= far:
            if not best or content[old + best:old + best + 1] == content[at + best:at + best + 1]:
                size = 3
                while size < limit and content[old + size] == content[at + size]:
                    size += 1
                if size > best:
                    best, distance = size, at - old
                    if best == limit:
                        break
            old = before.get(old, -1)
        step = best or 1
        if best:
            literals(at)
            value = best - 3 << window | distance - 1
            out += bytes((128 | value >> 8, value & 255))
        for place in range(at, at + step):
            key = content[place:place + 3]
            before[place] = last.get(key, -1)
            last[key] = place
        at += step
        if best:
            start = at
    literals(end)
    struct.pack_into('<II', out, 4, len(out), end)
    out[12:15] = bytes((2, out[13] & 224 | window, zlib.crc32(content) & 255))
    out += bytes(-len(out) % 16)
    if ashg_open(out) != content:
        raise ValueError('A picture could not be packed again')
    return bytes(out)


# ---- names inside pictures -------------------------------------------------------
def renamed_texture(leaf, name):
    """A picture under another name. The name stands in the picture's own head."""
    at, pixels = struct.unpack_from('<I', leaf, 36)[0], struct.unpack_from('<I', leaf, 24)[0]
    raw = name.encode('ascii') + b'\0'
    if leaf[:4] != b'btx\0' or at + len(raw) > pixels:
        raise ValueError('The new name does not fit into the picture')
    return leaf[:at] + raw.ljust(pixels - at, b'\0') + leaf[pixels:]


class Pictures:
    """An archive of icons or faces ("ARC"). The game finds a picture by the hash of its name."""

    def __init__(self, data):
        count, total = struct.unpack_from('<HH', data, 6)
        if data[:4] != b'ARC\0' or count != total or not count:
            raise ValueError('Unknown layout of a picture archive')
        offsets = struct.unpack_from(f'<{count}I', data, 48)
        self.head, self.rows, at = data[:48], {}, up(48 + 4 * count)
        for _ in range(count):
            kind, small, index, key, _, large, length, _, big = struct.unpack_from('<IHHIBBBBI', data, at)
            name = data[at + 20:at + 20 + length].rstrip(b'\0').decode('ascii')
            start = offsets[index]
            body = data[start:start + up(32 + struct.unpack_from('<I', data, start)[0])]
            if kind != 0x786574 or body[32:36] != b'btx\0' or name in self.rows:
                raise ValueError('Unknown layout of a picture archive')
            self.rows[name] = (index, big if large else small, key, body)
            at += up(20 + length)
        end = max(offsets[index] + len(body) for index, _, _, body in self.rows.values())
        self.tail = data[end:]
        self.sorted = [row[2] for row in self.rows.values()] == sorted(row[2] for row in self.rows.values())

    def body(self, name):
        return self.rows[name][3] if name in self.rows else None

    def with_bodies(self, bodies):
        """The archive with exactly these pictures (name -> body). New ones get a number of their own."""
        old = sorted((name for name in self.rows if name in bodies), key=lambda name: self.rows[name][0])
        order = [*old, *(name for name in bodies if name not in self.rows)]
        free = max(row[1] for row in self.rows.values()) + 1
        records, data = {}, {}
        for index, name in enumerate(order):
            raw = name.encode('ascii') + b'\0'
            if name in self.rows:
                _, number, key, _ = self.rows[name]
            else:
                number, key, free = free, name_hash(name), free + 1
            record = struct.pack('<IHHIBBBBI', 0x786574, 0 if number > 65535 or name not in self.rows else number, index, key, 0, 1, len(raw), 0, number)
            records[name] = (key, (record + raw).ljust(up(20 + len(raw)), b'\0'))
            data[name] = bodies[name].ljust(up(len(bodies[name])), b'\0')
        directory = sorted(records, key=lambda name: records[name][0]) if self.sorted else [
            *(name for name in self.rows if name in records), *(name for name in order if name not in self.rows)]
        count = len(order)
        start = up(48 + 4 * count) + sum(len(record) for _, record in records.values())
        offsets, out = [], bytearray()
        for name in order:
            offsets.append(start + len(out))
            out += data[name]
        head = bytearray(self.head)
        struct.pack_into('<HH', head, 6, count, count)
        return (bytes(head) + struct.pack(f'<{count}I', *offsets)).ljust(up(48 + 4 * count), b'\0') \
            + b''.join(records[name][1] for name in directory) + bytes(out) + self.tail

    def renamed(self, names):
        """Pictures under other names (old -> new); the name also stands in the picture."""
        bodies = {}
        for name, (_, _, _, body) in self.rows.items():
            if name in names:
                size = struct.unpack_from('<I', body)[0]
                leaf = renamed_texture(body[32:32 + size], names[name])
                body = struct.pack('<I', len(leaf)) + body[4:32] + leaf
            bodies[names.get(name, name)] = body
        return self.with_bodies(bodies)


def up(value):
    return (value + 31) & ~31


def renamed_object(data, old, new):
    """Every picture in this object whose name begins with `old`, under `new` (renameObject in artregistry.js)."""
    if data[:4] == b'ashg':
        content = ashg_open(data)
        after = renamed_object(content, old, new)
        return data if after == content else ashg_pack(after, data)
    if data[:4] == b'pakd':
        pack = Pakd(data)
        changes = {index: after for index in range(len(pack))
                   if (after := renamed_object(pack.entry(index), old, new)) != pack.entry(index)}
        if not changes:
            return data
        out = replaced(pack, {index: after + bytes(-len(after) % 16) for index, after in changes.items()})
        return out
    if data[:4] == b'btx\0' and len(data) >= 52:
        at = struct.unpack_from('<I', data, 36)[0]
        name = data[at:data.index(0, at)].decode('ascii')
        if name.startswith(old):
            return renamed_texture(data, new + name[len(old):])
    return data


# ---- spell visuals ("EFX0") ---------------------------------------------------------
def visuals_of(content, chunks=False):
    """{number of a sequence: its records}, or all records as (place, size, kind, sequence)."""
    rows, at = [], 16
    if struct.unpack_from('<I', content, 12)[0] != len(content):
        raise ValueError('Unknown layout of the spell visuals')
    while at < len(content):
        size, _, kind, _, owner = struct.unpack_from('<IHHIH', content, at)
        if size < 16 or size % 16 or at + size > len(content):
            raise ValueError('Unknown layout of the spell visuals')
        rows.append((at, size, kind, owner))
        at += size
    if chunks:
        return rows
    out = {}
    for at, size, kind, owner in rows:
        if kind in (0x600, 0x610, 0x620):
            out.setdefault(owner, []).append(content[at:at + size])
    return out


def merge_visuals(base, mine, new):
    """The open project's list with the added sequences behind its own; None if the game's own records were changed."""
    def split(content):
        first, own, last, end = visuals_of(base), [], bytearray(), 16
        for at, size, kind, owner in visuals_of(content, chunks=True):
            if kind in (0x600, 0x610, 0x620):
                end = at + size
                if owner not in first:
                    own.append((owner, content[at:end]))
                    continue
            last += content[at:at + size]
        return own, bytes(last), end
    (_, old, _), (a, first, end), (b, second, _) = map(split, (base, mine, new))
    if old != first or old != second:
        return None
    known = {owner for owner, _ in a}
    out = bytearray(mine[:end] + b''.join(data for owner, data in b if owner not in known) + mine[end:])
    struct.pack_into('<I', out, 12, len(out))
    return bytes(out)


# ---- the files of one project -------------------------------------------------------
class Files:
    """rows: {path: (SHA-1 of the starting file, data)}; original(path) gives the starting file or None."""

    def __init__(self, rows, original):
        self.rows, self.original = dict(rows), original
        self.contents, self.changed, self.bases = {}, set(), {}

    def __contains__(self, path):
        return path in self.rows

    def content(self, path):
        """The unpacked file, None if the project does not have it."""
        if path not in self.contents:
            if path not in self.rows:
                return None
            self.contents[path] = containers.unpack(self.rows[path][1])
        return self.contents[path][2]

    def base(self, path):
        """The unpacked file this project started from, None for a new one or if it is not on this computer."""
        if path not in self.bases:
            data = self.original(path)
            self.bases[path] = containers.unpack(data)[2] if data is not None else None
        return self.bases[path]

    def take(self, path):
        """A file of the game this project has not changed yet."""
        data = self.original(path)
        if path not in self.rows and data is not None:
            self.rows[path] = hashlib.sha1(data).hexdigest(), data

    def put(self, path, content):
        kind, member, before = self.contents[path]
        if content != before:
            self.contents[path] = kind, member, content
            self.changed.add(path)

    def move(self, old, new, member=None):
        """The file under another path."""
        self.content(old)
        kind, name, content = self.contents.pop(old)
        self.contents[new] = kind, member or name, content
        self.rows[new] = (None, self.rows.pop(old)[1])
        self.changed.discard(old)
        self.changed.add(new)

    def drop(self, path):
        self.rows.pop(path, None)
        self.contents.pop(path, None)
        self.changed.discard(path)

    def result(self):
        for path in self.changed:
            self.rows[path] = (self.rows[path][0], containers.pack(*self.contents[path]))
        self.changed = set()
        return self.rows

    # Parts of a packed file
    def pack(self, path):
        content = self.content(path)
        return Pakd(content) if content is not None and content[:4] == b'pakd' else None

    def table(self, path, index):
        pack = self.pack(path)
        if pack is None or index >= len(pack) or pack.entry(index)[:4] != b'xlce':
            return None
        return Xlce(pack.entry(index))

    def put_entries(self, path, changes):
        pack = self.pack(path)
        changes = {index: data for index, data in changes.items() if data != pack.entry(index)}
        if changes:
            self.put(path, replaced(pack, changes))

    def edit_rows(self, path, index, change):
        """change(number, row as bytearray) edits the rows of a table where it stands."""
        table = self.table(path, index)
        if table is None:
            return
        after = {}
        for number in range(table.count):
            row = bytearray(table.row(number))
            change(number, row)
            if row != table.row(number):
                after[number] = bytes(row)
        if after:
            self.put_entries(path, {index: table.replace(after)})
