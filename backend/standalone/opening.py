"""A standalone project becomes a normal project again: from its ZIP, or from the mod beside the game.

The package holds project.json and the differences to the player's own game. Its files are made again from the
original game files on this computer. A ZIP comes from the internet: only standalone-project.dat is read from it,
nothing in it is run, and every path and setting is checked before anything is written.
"""
import hashlib
import io
import json
import os
import re
import shutil
import zipfile
import zlib
from uuid import uuid4

from . import PACKAGE, clean_game, containers, credits, package, texts

MOST = 512 << 20             # bytes of a ZIP or package
OPENED = 'openedFrom'         # in project.json: the package it was opened from
ANSWERS = 'standalone.json'   # beside it: the answers of the last build
HELD = 4 << 30               # bytes of all files of a project, unpacked


def from_zip(data):
    """The package in a ZIP (in any folder of it), or the package itself."""
    if data[:8] == package.MAGIC:
        return data
    try:
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            found = [row for row in archive.infolist() if row.filename.replace('\\', '/').rsplit('/', 1)[-1].lower() == PACKAGE]
            if not found:
                raise ValueError(f'There is no {PACKAGE} in this ZIP. Only standalone projects made with TO:R Editor can be opened.')
            if len(found) > 1:
                raise ValueError('There is more than one standalone project in this ZIP. Extract it and choose one of them.')
            if found[0].file_size > MOST:
                raise ValueError(package.DAMAGED)
            with archive.open(found[0]) as file:
                return file.read(MOST + 1)
    except (zipfile.BadZipFile, zlib.error, RuntimeError, NotImplementedError, EOFError):
        raise ValueError('This file is not a standalone project. Choose the ZIP of a mod made with TO:R Editor.') from None


def project_name(info, taken):
    """A name the editor allows for projects, and that no project has yet."""
    name = ' '.join(re.sub(r"[^A-Za-z0-9 _\-().']", ' ', f'{info["name"]} {info["version"]}').split()).lstrip(" _-().'")
    name = texts.file_name(name[:60]) or 'Standalone project'
    result, number, taken = name, 2, {row.casefold() for row in taken}
    while result.casefold() in taken:
        end = f' ({number})'
        result, number = name[:60 - len(end)].rstrip() + end, number + 1
    return result


def read(data, game):
    """(meta, {path: (SHA-1 of the original or None, original or None, project file)})"""
    made = package.Package(from_zip(data))
    if made.info.get('game') != '1.0.8':
        raise ValueError('This standalone project is for another version of the game.')
    meta, places = made.meta, {(where, rel): index for index, (where, rel, *_) in enumerate(made.files)}
    with package.checked():
        if not isinstance(meta, dict) or not isinstance(meta['files'], dict) or not isinstance(meta.get('editor', {}), dict):
            raise ValueError(package.DAMAGED)
        wanted = {}
        for rel, entry in meta['files'].items():
            if not package.allowed(package.IN_GAME, rel) or not isinstance(entry, dict) or rel.lower() == 'filetable.bin':
                raise ValueError(package.DAMAGED)
            place = next(((where, rel) for where in (package.EDITOR_ONLY, package.IN_GAME) if (where, rel) in places), None)
            if place:
                wanted[place] = rel
            # Otherwise the project's file was the original one: nothing of the mod is in it.
    if len({rel.lower() for rel in wanted.values()}) != len(wanted) or sum(made.files[places[place]][4] for place in wanted) > HELD:
        raise ValueError(package.DAMAGED)
    files = {}
    for (_where, rel), (kind, member, content) in made.rebuild(game.read, (package.IN_GAME, package.EDITOR_ONLY), wanted).items():
        original = game.read(rel) if rel.lower() in game.stock else None
        data = containers.pack(kind, member, content)
        files[rel] = hashlib.sha1(original).hexdigest() if original is not None else None, original, data
    return meta, files, made.info


def checked_settings(meta, files, runtime):
    """The project's own settings, as far as the editor knows them. A wrong one stops the opening."""
    from backend import art_registry, icon_import, world_map
    editor = {key: value for key, value in meta.get('editor', {}).items() if isinstance(key, str) and re.fullmatch(r'[A-Za-z][A-Za-z0-9]{0,59}', key)}
    try:
        for key in ('customCharacters', 'customIcons'):         # early projects kept them beside "editor"
            if key not in editor and meta.get(key):
                editor[key] = meta[key]
        for row in art_registry.registrations(editor.get('artEntries')):
            if row['path'] not in files:
                raise ValueError(row['path'])
        art_registry.characters(editor.get('customCharacters'))
        icon_import.catalog(editor.get('customIcons'))
        world_map.edits(editor.get(world_map.KEY))
        runtime.project_settings({'editor': editor})
    except (ValueError, TypeError, KeyError, AttributeError):
        raise ValueError('This standalone project has settings this editor does not know. It may need a newer version of the editor.') from None
    return editor


def own_answers(value, projects):
    """What the author answered in the build window, if it is the author of this editor who opens the mod again."""
    try:
        mine = texts.cleaned(value)
    except ValueError:
        return None
    return mine if mine['author'] and mine['author'].casefold() == last_author(projects).casefold() else None


def answers(path):
    """The answers of a project's last build."""
    try:
        value = json.loads(path.read_text(encoding='utf-8'))
        return {key: value[key] for key in texts.FIELDS if isinstance(value.get(key), str)}
    except (OSError, ValueError, AttributeError):
        return {}


def last_author(projects):
    files = sorted(projects.glob(f'*/{ANSWERS}'), key=lambda path: path.stat().st_mtime, reverse=True)
    return next((author for path in files if (author := answers(path).get('author'))), '')


def open_project(config, data, runtime, now, atomic):
    """Write the project. Returns what the window shows."""
    from backend import project_merge
    data = from_zip(data)
    mark = hashlib.sha1(data).hexdigest()
    for path in config.project_root.glob('*/project.json'):
        try:
            old = json.loads(path.read_text(encoding='utf-8'))
        except (OSError, ValueError):
            continue
        if old.get(OPENED) == mark and old.get('saved') == old.get('created'):          # opened before, and as it was
            return {'project': path.parent.name, 'about': credits.listed(old)[-1], 'files': len(old['files']), 'again': True}
    game = clean_game.CleanGame(config.data_root, config.backup_root, config.project_root)
    meta, files, info = read(data, game)
    about = credits.about(meta.get('standalone'), info)
    editor = checked_settings(meta, files, runtime)
    config.project_root.mkdir(parents=True, exist_ok=True)
    name = project_name(about, [path.name for path in config.project_root.iterdir()])
    moment = now()
    result = {'name': name, 'created': moment, 'saved': moment, 'editor': editor, 'files': {}, credits.KEY: credits.with_this(meta, about), OPENED: mark}
    stage = config.project_root / ('.open-stage-' + uuid4().hex)
    try:
        (stage / 'files').mkdir(parents=True)
        for rel, (base, _original, content) in files.items():
            path = stage / 'files' / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(content)
            result['files'][rel] = {'base': base, 'sha1': hashlib.sha1(content).hexdigest(), 'size': len(content), 'saved': moment}
        (stage / 'project.json').write_text(json.dumps(result, indent=1), encoding='utf-8')
        if answers := own_answers(meta.get('standalone'), config.project_root):
            (stage / ANSWERS).write_text(json.dumps(answers, indent=1, ensure_ascii=False), encoding='utf-8')
        for _base, original, _content in files.values():
            if original is not None:
                project_merge.remember_base(config, original, atomic)
        os.rename(stage, config.project_root / name)
    finally:
        if stage.is_dir():
            shutil.rmtree(stage)
    return {'project': name, 'about': about, 'files': len(files)}
