"""Does a package tell something about the author's computer? Paths, the Windows user name, email addresses."""
import json
import re

PATH = re.compile(r'''(?<![A-Za-z])[A-Za-z]:[\\/]+(?:Users|Documents and Settings)[\\/]+[^\s"'<>|\\/]+|(?<![A-Za-z])[A-Za-z]:\\+[A-Za-z0-9_][^"'<>|\r\n\t]{2,}''')
MAIL = re.compile(r'(?<![\w.+-])[\w.+-]{2,40}@[A-Za-z0-9-]{2,40}(?:\.[A-Za-z0-9-]{2,20}){0,2}\.[A-Za-z]{2,6}(?![\w-])')
# In game files only what cannot be a coincidence in a picture. Every pattern begins with fixed letters: that is fast in 100 MB.
ENDS = 'com net org de fr it es jp io gg co uk ca me eu nl pl ru br'.split()
FOLDER = re.compile(rb'Users[\\/]+[\w .-]{2,30}')
HOST = re.compile(rb'@[a-z0-9-]{3,40}\.(?:' + '|'.join(ENDS).encode() + rb')(?![\w-])')
WIDE_FOLDER = re.compile(rb'U\0s\0e\0r\0s\0(?:[\\/]\0)+(?:[\w .-]\0){2,30}')
WIDE_HOST = re.compile(rb'@\0(?:[a-z0-9-]\0){3,40}\.\0(?:' + '|'.join('\0'.join(end) for end in ENDS).encode() + rb')\0(?![\w-]\0)')

def strings(value, path=()):
    if isinstance(value, dict):
        for key, child in value.items():
            yield path, str(key)
            yield from strings(child, (*path, str(key)))
    elif isinstance(value, list):
        for child in value:
            yield from strings(child, path)
    elif isinstance(value, str) and len(value) < 20000:       # longer ones are pictures
        yield path, value


def search(where, text, names):
    for match in (*PATH.finditer(text), *MAIL.finditer(text)):
        yield where, match[0][:120]
    for name in names:
        if len(name) > 2 and re.search(rf'(?<!\w){re.escape(name)}(?!\w)', text, re.I):
            yield where, name


def findings(meta, contents, names):
    """meta: project.json; contents: {file: content}; names: user name and computer name. [(where, text)]"""
    result = []
    for path, value in strings(meta):
        result += search('project settings' + (f' ({" > ".join(path[:3])})' if path else ''), value, names)
    for rel, data in contents.items():
        if rel.lower().endswith(('.ini', '.json', '.flag')):
            result += search(rel, data.decode('utf-8', 'replace'), names)
            continue
        for pattern, step, before in ((FOLDER, 1, rb'[A-Za-z]:[\\/]+$'), (WIDE_FOLDER, 2, rb'[A-Za-z]:[\\/]+$'),
                                      (HOST, 1, rb'[\w.+-]{3,40}$'), (WIDE_HOST, 2, rb'[\w.+-]{3,40}$')):
            for match in pattern.finditer(data):
                start = match.start()
                front = re.search(before, bytes(data[max(start - 40 * step, start % step):start:step]))
                if front:
                    result.append((rel, (front[0] + match[0][::step]).decode('ascii', 'replace')[:120]))
    return list(dict.fromkeys(result))
