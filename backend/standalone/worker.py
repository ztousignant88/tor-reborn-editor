"""One build in a process of its own: it needs up to 3 GB and two to three minutes for the largest projects.

One line of JSON comes in, lines of JSON go out: {"percent", "message"}, at last {"result"} or {"error"}.
The build stops when the editor closes this process's input.
"""
import getpass
import hashlib
import io
import json
import os
import platform
import shutil
import sys
import threading
import time
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent


def loader():
    """The DLL that goes into the ZIP; its checksum is the one the editor knows."""
    from backend import battle_encounters, menu_runtime
    name = menu_runtime.bundle()['compatibleExecutables'][battle_encounters.STEAM_HASH]
    data = (HERE.parents[1] / 'tools/menu_mods' / name['loader']).read_bytes()
    if hashlib.sha256(data).hexdigest() != name['dllSHA256']:
        raise ValueError('The bundled menu mod is missing or changed; reinstall the editor update')
    if 'standalone-project.dat'.encode('utf-16-le') not in data:
        raise ValueError('The loader of this editor does not know standalone projects; reinstall the editor update')
    return data


def compare(result, data, game):
    """The test build: everything the package makes against everything Apply would write."""
    from . import containers, package
    from backend import art_registry
    made = package.Package(data)
    back = made.rebuild(game.read, (package.IN_GAME, package.BESIDE, package.EDITOR_ONLY))
    want = {(package.IN_GAME, rel): content for rel, content in result.changed.items()}
    want |= {(package.BESIDE, rel): content for rel, content in result.runtime.items() if rel != 'dinput8.dll'}
    want |= {(package.EDITOR_ONLY, rel): content for rel, content in result.project.items() if result.files[rel] != content}
    wrong = sorted(rel for _place, rel in set(want) ^ set(back))
    wrong += [key[1] for key in want if key in back and containers.unpack(want[key]) != back[key]]
    sizes = {rel: len(content) for rel, content in result.files.items()}
    if art_registry.reconcile(result.stock_table, made.news, sizes, []) != result.table:
        wrong.append('FileTable.bin')
    if wrong:
        raise ValueError('The test build does not match the project, so no ZIP was made. Different: ' + ', '.join(wrong[:8]))
    return {rel: content for (_place, rel), (_kind, _member, content) in back.items()}


def zipped(rows):
    out, now = io.BytesIO(), time.localtime()[:6]
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in rows:
            entry = zipfile.ZipInfo(name, now)
            entry.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(entry, data)
    data = out.getvalue()
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        if [(row.filename, archive.read(row)) for row in archive.infolist()] != rows:
            raise ValueError('The ZIP could not be made.')
    return data


def build(job, progress):
    import serve
    from backend import menu_runtime
    from . import PACKAGE, PUBLISHED, apply_result, clean_game, credits, mods, package, private, texts, titles
    info, name = texts.cleaned(job['info']), job['project']
    progress(1, "Reading the project")
    dll = loader()
    meta = json.loads((Path(job['snapshot']) / name / serve.PROJECT_FILE).read_text(encoding='utf-8'))
    game = clean_game.CleanGame(job['data'], job['backups'], job['projects'])
    titles.prepare(meta, lambda done, total: progress(2 + 13 * done // total, f'Drawing map titles, {done} of {total}'))
    result = apply_result.applied(serve, game, job['snapshot'], name,
                                  lambda percent, text: progress(15 + percent * 25 // 100, text))
    progress(40, 'Looking for what is new')
    library = package.GameLibrary(game, (HERE / 'search-1.0.8.bin').read_bytes())
    result.meta = {**result.meta, 'standalone': info}
    data, rows = package.build(result, library, {**{key: info[key] for key in ('name', 'version', 'author')}, 'game': '1.0.8'},
                               lambda done, total, rel: progress(42 + 43 * done // max(total, 1), f'Packing file {done + 1} of {total}'))
    library = None
    progress(86, 'Test build: comparing every file with the project')
    contents = compare(result, data, game)
    progress(94, 'Looking for personal data')
    found = private.findings(meta, contents, {getpass.getuser(), platform.node()})
    progress(96, 'Writing the ZIP')
    used, (read_me, licence), others = mods.listed(result.settings), texts.names(info), credits.others(meta, info)
    archive = zipped([
        ('dinput8.dll', dll), (PACKAGE, data),
        (read_me, texts.file_bytes(texts.read_me(info, used, result.settings, others))),
        (licence, texts.file_bytes(texts.licence(info, hashlib.sha256(dll).hexdigest())))])
    out = Path(job['out'])
    out.mkdir(parents=True, exist_ok=True)
    target = out / texts.zip_name(info)
    part = target.with_name(target.name + '.part')
    try:
        part.write_bytes(archive)
        os.replace(part, target)
    finally:
        part.unlink(missing_ok=True)
    made = [row for row in rows if row['where'] != package.HELPER]
    new = [row['path'] for row in result.registrations if row['path'] in result.files]
    return {'file': str(target), 'size': len(archive), 'package': len(data), 'published': PUBLISHED,
            'changed': sum(row['where'] == package.IN_GAME for row in made), 'new': len(new),
            'space': sum(map(len, result.changed.values())), 'compared': len(contents),
            'leftOut': result.left_out, 'private': [list(row) for row in found[:20]],
            'mods': mods.lines(used), 'page': texts.page(info, used, others)}


def main():
    sys.stdout.reconfigure(encoding='utf-8', newline='\n')
    # The helpers that draw map titles must not inherit the line this process waits on: Windows would stop them.
    orders = os.fdopen(os.dup(0), 'rb')
    nothing = os.open(os.devnull, os.O_RDONLY)
    os.dup2(nothing, 0)
    out, lock = sys.stdout, threading.Lock()
    sys.stdout = sys.stderr           # nothing else may get between the lines

    def say(**row):
        with lock:
            out.write(json.dumps(row) + '\n')
            out.flush()
    job = json.loads(orders.readline())

    def watch():
        orders.read()              # returns when the editor has closed
        shutil.rmtree(job['snapshot'], ignore_errors=True)
        os._exit(3)
    threading.Thread(target=watch, daemon=True).start()
    if os.name == 'nt':
        import ctypes
        ctypes.windll.kernel32.SetPriorityClass(ctypes.c_void_p(-1), 0x4000)     # leave the computer usable
    try:
        say(result=build(job, lambda percent, message: say(percent=percent, message=message)))
    except Exception as error:
        import traceback
        traceback.print_exc()
        text = str(error)
        if isinstance(error, MemoryError):
            text = 'There is not enough free memory for this build. Close other programs and try again.'
        elif isinstance(error, PermissionError) and error.filename:
            text = f'{Path(error.filename).name} cannot be written. Is it open in another program?'
        say(error=text or type(error).__name__)
    out.flush()
    os._exit(0)


if __name__ == '__main__':
    main()
