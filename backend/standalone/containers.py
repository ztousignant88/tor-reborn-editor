"""The three ways the game stores a file, and where a battle sprite keeps its picture."""
import io
import struct
import zipfile

from tools.menu_mods.compiler.torcrypt import decrypt, encrypt
from tools.menu_mods.compiler.tor_formats import Pakd, decompress_mlz0

RAW, DAT, MLZ0 = 0, 1, 2


def unpack(data):
    """(kind, member name, content). A .dat is an encrypted ZIP with one member."""
    if data[:4] == b'MLZ0':
        return MLZ0, '', decompress_mlz0(data)
    if len(data) > 38:
        try:
            with zipfile.ZipFile(io.BytesIO(decrypt(data))) as archive:
                members = archive.infolist()
                if len(members) == 1 and not members[0].is_dir():
                    return DAT, members[0].filename, archive.read(members[0])
        except (zipfile.BadZipFile, RuntimeError, IndexError, struct.error):
            pass
    return RAW, '', data


def pack(kind, member, content):
    if kind == RAW:
        return content
    if kind == MLZ0:
        return mlz0(content)
    out = io.BytesIO()
    with zipfile.ZipFile(out, 'w') as archive:
        info = zipfile.ZipInfo(member, (2022, 11, 11, 0, 0, 0))
        info.compress_type = zipfile.ZIP_DEFLATED
        archive.writestr(info, content, compresslevel=1)
    return encrypt(out.getvalue())


def mlz0(content):
    """A plain LZ4 block: matches found through a table of the last place of every four bytes."""
    out, last, at, start, end = bytearray(b'MLZ0' + struct.pack('<I', len(content))), {}, 0, 0, len(content)

    def length(n):
        while n >= 255:
            out.append(255)
            n -= 255
        out.append(n)

    def put(literals, distance=0, size=0):
        out.append(min(len(literals), 15) << 4 | (min(size - 4, 15) if distance else 0))
        if len(literals) >= 15:
            length(len(literals) - 15)
        out.extend(literals)
        if distance:
            out.extend(struct.pack('<H', distance))
            if size - 4 >= 15:
                length(size - 19)
    while at + 12 < end:
        key = content[at:at + 4]
        old = last.get(key)
        last[key] = at
        if old is None or at - old > 65535:
            at += 1
            continue
        size = 4
        while at + size < end - 5 and content[old + size] == content[at + size]:
            size += 1
        put(content[start:at], at - old, size)
        at += size
        start = at
    put(content[start:])
    return bytes(out)


def sheet(content):
    """(offset, width, height, bits) of the indexed picture in an unpacked object file, or None."""
    try:
        base, body = 0, content             # X.dat holds it in the second pack, X00.dat in the third
        while body[:4] == b'pakd':
            pack = Pakd(body)
            base += pack.offsets[0]
            body = pack.entry(0)
        texture = 16 + struct.unpack_from('<I', body, 20)[0]
        _, size, start = struct.unpack_from('<III', body, texture)
        width, height, bits = struct.unpack_from('<HHH', body, texture + 20)
    except (ValueError, struct.error, IndexError):
        return None
    if bits not in (4, 8) or not width or not height or width * height * bits // 8 > size or texture + start + size > len(body):
        return None
    return base + texture + start, width, height, bits


def dots(content, place):
    at, width, height, bits = place
    data = content[at:at + width * height * bits // 8]
    if bits == 8:
        return data
    both = bytearray(2 * len(data))
    both[0::2] = data.translate(bytes(i & 15 for i in range(256)))
    both[1::2] = data.translate(bytes(i >> 4 for i in range(256)))
    return bytes(both)
