"""Warren Report People entries for project characters.

Stored in the project as editor.customPeople and written at Apply to
custom-people.bin for the Steam loader (loader-source/steam/modules/custom_people.c).
"""
import re
import struct
import unicodedata

from . import art_registry

FILE = 'custom-people.bin'
KEY = 'customPeople'
LIMIT = 128          # the loader can show up to 76 at once (free report ids)
SHOW = ('army', 'always')
PICTURE_FIRST, PICTURE_LAST = 3001, 3999
NAME_LIMIT, FULL_LIMIT, BIO_LIMIT = 40, 120, 4000
NEWLINE = b'\xef\xa3\xbf\x80'
LEADER = b'\xef\xa3\xbf\x93'


def _text(value, limit, label, required=False, lines=False):
    if not isinstance(value, str):
        raise ValueError(f'Invalid People {label}')
    text = unicodedata.normalize('NFC', value).replace('\r\n', '\n').replace('\r', '\n')
    text = re.sub(r'[\x00-\x09\x0b-\x1f\x7f\uf8ff]', '', text).strip()
    if not lines:
        text = ' '.join(text.split())
    if len(text) > limit:
        raise ValueError(f'Keep the People {label} within {limit} characters')
    if required and not text:
        raise ValueError(f'Enter a People {label}')
    return text


def settings(rows=None):
    if rows is None:
        return []
    if not isinstance(rows, list) or len(rows) > LIMIT:
        raise ValueError('Invalid Warren Report People entries')
    clean, seen = [], set()
    for row in rows:
        if not isinstance(row, dict) or set(row) != {'template', 'name', 'full', 'bio', 'show', 'picture'}:
            raise ValueError('Invalid Warren Report People entry')
        template, show, picture = row['template'], row['show'], row['picture']
        if type(template) is not int or not 1 <= template <= 65534 or template in seen:
            raise ValueError('Invalid or duplicate People character')
        if show not in SHOW:
            raise ValueError('Invalid People visibility')
        if type(picture) is not int or picture and not PICTURE_FIRST <= picture <= PICTURE_LAST:
            raise ValueError('Invalid People picture')
        seen.add(template)
        clean.append({'template': template, 'name': _text(row['name'], NAME_LIMIT, 'name', True),
                      'full': _text(row['full'], FULL_LIMIT, 'full name'),
                      'bio': _text(row['bio'], BIO_LIMIT, 'biography', lines=True),
                      'show': show, 'picture': picture})
    return clean


def game_text(text):
    """Plain editor text to game bytes: line breaks and {Leader} become control codes."""
    out = bytearray()
    for i, line in enumerate(text.split('\n')):
        if i:
            out += NEWLINE
        parts = re.split(r'(\{Leader\})', line, flags=re.I)
        for part in parts:
            out += LEADER if part.lower() == '{leader}' else part.encode('utf-8')
    return bytes(out)


def runtime(project):
    editor = project.get('editor', {})
    characters = {c['template'] for c in art_registry.characters(editor.get('customCharacters', project.get('customCharacters')))}
    rows = [row for row in settings(editor.get(KEY)) if row['template'] in characters]
    if not rows:
        return b''
    out = bytearray(b'TORPPL01' + struct.pack('<I', len(rows)))
    for row in rows:
        out += struct.pack('<HBBHH', row['template'], SHOW.index(row['show']), 0, row['picture'], 0)
        for field in ('name', 'full', 'bio'):
            data = game_text(row[field])
            if len(data) > 0xffff:
                raise ValueError('A People biography is too long')
            out += struct.pack('<H', len(data)) + data
    return bytes(out)


def ini(data):
    return b'\r\n[CustomPeople]\r\nEnabled=1\r\n' if data else b''
