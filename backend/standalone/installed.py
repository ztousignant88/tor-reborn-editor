"""A standalone mod that somebody has extracted beside the game this editor works with.

While standalone-project.dat is there, the game plays that mod and not what the editor applies. Its dinput8.dll
belongs to the mod, not to an earlier Apply.
"""
import os
from contextlib import contextmanager
from functools import lru_cache

from . import PACKAGE

LOADER = 'dinput8.dll'


def root(config):
    return config.data_root.resolve().parent


def _reads_packages(path):
    """Is it the editor's loader, one that knows standalone projects?"""
    return path.is_file() and PACKAGE.encode('utf-16-le') in path.read_bytes()


def found(config):
    """{name, version} of the mod beside the game, or None."""
    path = root(config) / PACKAGE
    try:
        stat = path.stat()
    except OSError:
        return None
    return dict(_about(path, stat.st_mtime_ns, stat.st_size)) if path.is_file() else None


@lru_cache(maxsize=2)
def _about(path, _changed, _size):
    from . import package
    try:
        info = package.Package(path.read_bytes()).info
    except ValueError:
        info = {}
    return {'name': info.get('name') or 'A standalone mod', 'version': info.get('version', '')}


def data(config):
    """The package of the mod beside the game."""
    path = root(config) / PACKAGE
    if not path.is_file():
        raise FileNotFoundError('There is no standalone mod beside the game')
    return path.read_bytes()


def switch_off(config):
    """Move the mod's two files into a folder of their own beside the game. Returns the folder's name."""
    from backend import menu_runtime
    from . import texts
    mod = found(config)
    if not mod:
        raise FileNotFoundError('There is no standalone mod beside the game any more')
    menu_runtime.assert_game_closed(config)
    base = texts.file_name(f'Switched off - {mod["name"]} {mod["version"]}')[:120].strip()
    home, name, number = root(config), base, 2
    while (home / name).exists():
        name, number = f'{base} ({number})', number + 1
    (home / name).mkdir()
    if _reads_packages(home / LOADER):
        os.replace(home / LOADER, home / name / LOADER)
    os.replace(home / PACKAGE, home / name / PACKAGE)
    return name


def switch_on(config, name):
    """Put back what switch_off has moved, unless something else is there by now."""
    home = root(config)
    folder = home / str(name)
    if folder.parent != home or not folder.name.startswith('Switched off - ') or not (folder / PACKAGE).is_file():
        raise FileNotFoundError('This standalone mod is not there any more')
    if (home / PACKAGE).exists() or (folder / LOADER).is_file() and (home / LOADER).exists():
        raise FileExistsError('Another mod is beside the game by now')
    if (folder / LOADER).is_file():
        os.replace(folder / LOADER, home / LOADER)
    os.replace(folder / PACKAGE, home / PACKAGE)
    if not any(folder.iterdir()):
        folder.rmdir()


@contextmanager
def kept(config):
    """Restore originals takes the editor's own loader away. The one of a standalone mod stays."""
    loader = root(config) / LOADER
    aside = loader.with_name('dinput8.standalone')
    if not found(config) or not _reads_packages(loader):
        yield
        return
    from backend import menu_runtime
    menu_runtime.assert_game_closed(config)
    os.replace(loader, aside)
    try:
        yield
    finally:
        os.replace(aside, loader)
