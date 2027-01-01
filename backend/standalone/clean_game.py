"""The untouched game, seen through whatever is installed at the moment.

A standalone project is always compared with Steam's original files. Every file is
checked against Steam's own checksum (stock-1.0.8.bin); if the installed one was
changed, the editor's backup is used. Nothing here writes to the game, the backups
or the projects.
"""
import fnmatch
import hashlib
import json
import lzma
from pathlib import Path

HERE = Path(__file__).resolve().parent
EXE = 'Tactics Ogre Reborn.exe'


class NotOriginal(ValueError):
    pass


def load_stock(path=HERE / 'stock-1.0.8.bin'):
    """{lower-case path in Data: (path, first 12 bytes of the SHA-1)}"""
    data = lzma.decompress(Path(path).read_bytes())
    end = data.index(b'\0\0')
    names = data[:end].decode('utf-8').split('\0')
    digests = data[end + 2:]
    if len(digests) != 12 * len(names):
        raise ValueError('The list of original game files is damaged.')
    return {name.lower(): (name, digests[12 * i:12 * i + 12]) for i, name in enumerate(names)}


class CleanGame:
    def __init__(self, data_root, backups=None, projects=None, stock=None):
        self.data_root = Path(data_root).resolve()
        self.backups = Path(backups) if backups else None
        self.bases = Path(projects) / '.merge-bases' if projects else None
        self.stock = stock or load_stock()
        self.folders = {name.rsplit('/', 1)[0] for name in self.stock if '/' in name}
        self.known = {}      # rel -> (real path, time, size)
        self.used = set()    # every original file somebody asked for
        # The folder itself does not exist: a path below it is only a name.
        self.root = self._path_class()(self.data_root.parent / 'untouched game')

    def real(self, rel):
        """The file on disk that still holds the original content."""
        name, digest = self.stock[rel.lower()]
        self.used.add(name)
        if name in self.known:
            path, when, size = self.known[name]
            now = path.stat()
            if (now.st_mtime_ns, now.st_size) == (when, size):
                return path
        places = [self.data_root / name]
        if self.backups:
            places.append(self.backups / name)
        if self.bases and self.bases.is_dir():
            places += self.bases.glob(digest.hex() + '*')
        for path in places:
            if path.is_file() and hashlib.sha1(path.read_bytes()).digest()[:12] == digest:
                now = path.stat()
                self.known[name] = (path, now.st_mtime_ns, now.st_size)
                return path
        raise NotOriginal(f'The original of Data/{name} is not on this computer any more. Verify the game files in Steam first.')

    def read(self, rel):
        if rel.lower() not in self.stock:
            raise FileNotFoundError(rel + ' is not one of the game\'s files')
        return self.real(rel).read_bytes()

    def _path_class(game):
        class CleanPath(type(Path())):
            def _rel(self):
                """Path in Data, '' for Data itself, None for anything beside it."""
                text = str(self).replace('\\', '/')[len(str(game.root)):].strip('/')
                if text.lower() == 'data':
                    return ''
                return text[5:] if text.lower().startswith('data/') else None

            def _exe(self):
                return self._rel() is None and self.name.lower() == EXE.lower()

            def resolve(self, strict=False):
                rel = self._rel()
                parts = [p for p in (rel or '').split('/') if p != '.']
                if '..' in parts:
                    raise PermissionError('path escapes data root')
                known = game.stock.get('/'.join(parts).lower()) if parts else None
                return game.root / 'Data' / known[0] if known else self

            def is_symlink(self):
                return False

            def is_file(self, **_):
                return bool(self._rel()) and self._rel().lower() in game.stock or self._exe()

            def is_dir(self, **_):
                return self._rel() == '' or (self._rel() or '\0').lower() in game.folders

            def exists(self, **_):
                return self.is_file() or self.is_dir()

            def _real(self):
                if self._exe():
                    return game.data_root.parent / EXE
                if not self.is_file():
                    raise FileNotFoundError(str(self._rel()) + " is not one of the game's files")
                return game.real(self._rel())

            def read_bytes(self):
                return self._real().read_bytes()

            def stat(self, **_):
                return self._real().stat()

            def open(self, *args, **kwargs):
                if args and args[0] not in ('r', 'rb') or kwargs.get('mode', 'r') not in ('r', 'rb'):
                    raise PermissionError('The original game is read only here.')
                return self._real().open(*args, **kwargs)

            def glob(self, pattern, **_):
                folder = self._rel().lower()
                for low, (name, _digest) in game.stock.items():
                    head, _, tail = low.rpartition('/')
                    if head == folder and fnmatch.fnmatch(tail, pattern.lower()):
                        yield game.root / 'Data' / name

            def _never(self, *_, **__):
                raise PermissionError('The original game is read only here.')

            write_bytes = write_text = unlink = mkdir = rename = replace = touch = chmod = _never
        return CleanPath


def config(serve, game, projects, name, meta):
    """An editor configuration that sees the untouched game and one project, and can't write."""
    class CleanConfig(serve.EditorConfig):
        def __init__(self):
            super().__init__(game.root / 'Data', game.root / 'no backups', Path(projects).resolve(), True)

        def state(self):
            return {}

        def save_state(self, state):
            raise PermissionError('Building a standalone project never writes.')

        save_project = save_restriction_groups = save_state

        def project(self, wanted):
            if wanted != name:
                raise FileNotFoundError(wanted)
            return json.loads(json.dumps(meta))

        def applied_base(self, rel, applied):
            path = self.resolve(rel)
            return path if path.is_file() else None
    return CleanConfig()
