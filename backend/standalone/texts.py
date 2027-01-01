"""Read me, licence file and the text for the mod page."""
import re
import textwrap
from pathlib import Path

from . import EDITOR_LINK, PACKAGE, PUBLISHED, mods

EDITOR = Path(__file__).resolve().parents[2]
FIELDS = {'name': 80, 'version': 20, 'author': 60, 'link': 300, 'description': 4000, 'news': 4000, 'credits': 4000}
ONE_LINE = ('name', 'version', 'author', 'link')


def cleaned(fields):
    """The answers of the window, in a form that is safe to put into files."""
    if not isinstance(fields, dict) or set(fields) - set(FIELDS):
        raise ValueError('Invalid standalone project details')
    result = {}
    for key, limit in FIELDS.items():
        value = fields.get(key, '')
        if not isinstance(value, str):
            raise ValueError('Invalid standalone project details')
        value = value.replace('\r\n', '\n').replace('\r', '\n')
        value = ''.join(c for c in value if c == '\n' or c.isprintable())
        value = ' '.join(value.split()) if key in ONE_LINE else value.strip()
        if len(value) > limit:
            raise ValueError(f'The {key} is too long (at most {limit} characters).')
        result[key] = value
    if not file_name(result['name']):
        raise ValueError('Give the mod a name.')
    if not result['version']:
        raise ValueError('Give the mod a version, for example 1.0.')
    if result['link'] and not re.fullmatch(r'https?://\S+', result['link']):
        raise ValueError('The link has to begin with https:// or http://.')
    return result


def file_name(name):
    """The name without what Windows does not allow in file names."""
    name = ' '.join(re.sub(r'[<>:"/\\|?*]', ' ', name).split()).strip('. ')
    if re.fullmatch(r'(?i)(con|prn|aux|nul|com\d|lpt\d)(\..*)?', name):
        name += ' mod'
    return name


def zip_name(info):
    return f'{file_name(info["name"])} {file_name(info["version"])}'.strip() + '.zip'


def names(info):
    """The two text files in the ZIP."""
    base = file_name(info['name'])
    return base + ' - Read me.txt', base + ' - License.txt'


def built_with(rows):
    return 'Built with TO:R Editor' + (' and its integrated mods.' if rows else '.')


def page(info, rows, others=()):
    """For the author's mod page. others: the mods it contains (credits.py)."""
    text = f'Built with TO:R Editor ({EDITOR_LINK})'
    if rows:
        text += ' and its integrated mods:\n' + '\n'.join('- ' + line for line in mods.lines(rows))
    if others:
        text += '\n\nContains:\n' + '\n'.join(contained(others))
    if info.get('credits'):
        text += '\n\nOther credits:\n' + info['credits']
    return text


def contained(others):
    from .credits import line
    out = []
    for row in others:
        out.append('- ' + line(row))
        if row.get('credits'):
            out.append(f'  Credits of {row["name"]}: ' + ' '.join(row['credits'].split()))
    return out


def keys(settings):
    rows = []
    if settings.get('fastForward'):
        rows += ['F3  normal speed', 'F4  5x speed everywhere, on and off']
    if settings.get('pspSpriteFilter'):
        rows += ['F5  sprites: retro or Reborn', 'F6  terrain: retro or Reborn']
    return rows


def wrapped(text):
    return '\n'.join(textwrap.fill(line, 110, subsequent_indent='  ' if re.match(r'(-|\d+\.) ', line) else '',
                                   break_long_words=False, break_on_hyphens=False) for line in text.split('\n'))


def read_me(info, rows, settings, others=()):
    name, (this, licence) = info['name'], names(info)
    parts = [name + '\n' + f'Version {info["version"]}' + (f' by {info["author"]}' if info['author'] else '')
             + '. An unofficial mod for Tactics Ogre: Reborn, Steam version 1.0.8 on Windows.\n' + built_with(rows)
             + (f'\n{info["link"]}' if info['link'] else '')
             + ('' if PUBLISHED else '\nTEST BUILD, not for sharing: its loader has not been published yet.')]

    def part(title, text):
        parts.append(title + '\n' + (text if isinstance(text, str) else '\n'.join(text)))
    if info['description']:
        parts.append(info['description'])
    if info['news']:
        part("WHAT'S NEW", info['news'])
    part('INSTALL', [
        '1. Close the game.',
        '2. In Steam, right-click Tactics Ogre: Reborn > Manage > Browse local files. The folder with "Tactics Ogre Reborn.exe" opens.',
        f'3. Extract this ZIP there. dinput8.dll and {PACKAGE} must be beside "Tactics Ogre Reborn.exe", not in a folder of their own.',
        '4. Start the game from Steam. The first start prepares the mod and can take a few seconds longer.',
        '',
        'If you use other mods that change game files, restore the originals first.',
        'If Windows asks whether to replace files: with an older version of this mod, replace them all. Otherwise another mod is '
        'already there. Only one mod can use dinput8.dll. That includes projects from TO:R Editor and other mods built with it.',
        'This mod uses your normal saves.'])
    if keys(settings):
        part('KEYS', keys(settings))
    part('SETTINGS', 'What is switched on is in menu-mods.ini, in the folder "Standalone" that the first start makes. You can change it with '
                     'Notepad while the game is closed. A new version of the mod sets it back.')
    if rows:
        part('MODS USED', [f'These come from TO:R Editor ({EDITOR_LINK}):', *('- ' + line for line in mods.lines(rows))])
    if others:
        part('CONTAINS', ['These standalone projects are part of this mod:', *contained(others)])
    if info['credits']:
        part('OTHER CREDITS', info['credits'])
    part('REMOVE', [
        f'Close the game and delete dinput8.dll, {PACKAGE}, the folder "Standalone" and the two text files of this mod. '
        'The game itself was never changed.'])
    part('IF SOMETHING GOES WRONG', [
        '- A message says what is missing: do what it says and start the game again.',
        '- Nothing has changed in the game: check step 3. If there is no folder "Standalone" after a start, the game did not load '
        'dinput8.dll. Some virus scanners put unknown DLL files into quarantine.',
        '- When you report a problem, please send menu-mods.log from the folder "Standalone".'])
    part('WHAT IS IN HERE', [
        'dinput8.dll  the loader of TO:R Editor. The game loads it when it starts, and it passes everything meant for Windows on to the '
        'real dinput8.dll of your Windows folder.',
        f'{PACKAGE}  the mod: what it changes, and what its author made.',
        f'{this}, {licence}',
        '',
        'The files of the game are not included. The loader reads your own copy of the game and puts the changed files into the folder '
        '"Standalone".'])
    parts.append(f'The loader is free software under the GNU General Public License, version 3 (see the license file). Source code: {EDITOR_LINK}\n'
                 'Tactics Ogre: Reborn belongs to Square Enix. This mod has no connection with them.')
    return wrapped('\n\n\n'.join(parts)) + '\n'


def licence(info, loader):
    """The licence of the loader; it does not say anything about the author's own work."""
    mit = (EDITOR / 'third-party/licenses/bcdec-MIT.txt').read_text(encoding='utf-8').strip()
    head = (f'{info["name"]} was built with TO:R Editor: {EDITOR_LINK}\n\n'
            'This license is for dinput8.dll, the loader of TO:R Editor. Its source code is in the folder "loader-source" of TO:R Editor:\n'
            f'{EDITOR_LINK}/releases\n'
            f'SHA-256 of this dinput8.dll: {loader}\n\n'
            'The loader unpacks textures with code after Sergii Kudlai\'s bcdec (https://github.com/iOrange/bcdec). Its license is at the end of this file.\n')
    line = '\n' + '-' * 80 + '\n\n'
    return head + line + (EDITOR / 'LICENSE').read_text(encoding='utf-8').strip() + '\n' + line + mit + '\n'


def file_bytes(text):
    """Windows line ends; the mark at the start is for old versions of Notepad."""
    return text.replace('\r\n', '\n').replace('\n', '\r\n').encode('utf-8-sig')
