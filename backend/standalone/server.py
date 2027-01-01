"""The editor's side of "Build Standalone Project": what the window shows, one build at a time, the result."""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

from . import EDITOR_LINK, PUBLISHED, credits, mods, texts
from .apply_result import EXCLUDED
from .opening import ANSWERS as REMEMBERED, answers, last_author

EDITOR = Path(__file__).resolve().parents[2]
COPY = 'tor-standalone-'               # the project as it was when the build began, in the folder for temporary files


class Builds:
    def __init__(self, config, out=EDITOR / 'standalone'):
        self.config, self.out = config, Path(out)
        self.lock, self.job = threading.Lock(), None

    # The window
    def details(self, name):
        from backend import menu_runtime
        meta, folder = self.config.project(name), self.config.project_dir(name)
        fields = {'name': name, 'version': '1.0', 'author': last_author(self.config.project_root), 'description': '', 'news': '', 'link': '', 'credits': '',
                  **answers(folder / REMEMBERED)}
        settings = menu_runtime.project_settings(meta)
        rows = mods.listed(settings)
        return {'project': name, 'contains': [credits.line(row) for row in credits.others(meta, fields)], 'fields': fields, 'limits': texts.FIELDS, 'mods': mods.lines(rows), 'editor': EDITOR_LINK,
                'leftOut': [label for key, label in EXCLUDED.items() if settings.get(key)], 'published': PUBLISHED,
                'running': self.job['id'] if self.running() and self.job['project'] == name else ''}

    def running(self):
        return bool(self.job and self.job['state'] == 'running')

    # The build
    def start(self, name, fields):
        info = texts.cleaned(fields)
        with self.lock:
            if self.running():
                raise ValueError(f'"{self.job["project"]}" is still being built. Wait for it or cancel it first.')
            folder = self.config.project_dir(name)
            for old in Path(tempfile.gettempdir()).glob(COPY + '*'):         # an editor was stopped during a build
                if old.is_dir() and time.time() - old.stat().st_mtime > 86400:
                    shutil.rmtree(old, ignore_errors=True)
            snapshot = Path(tempfile.mkdtemp(prefix=COPY))
            try:
                with self.config.write_lock:            # one moment of the project, while the author can go on working
                    self.config.project(name)
                    shutil.copytree(folder, snapshot / name)
                    part = folder / (REMEMBERED + '.part')
                    part.write_text(json.dumps(info, indent=1, ensure_ascii=False), encoding='utf-8')
                    os.replace(part, folder / REMEMBERED)
                request = {'project': name, 'info': info, 'snapshot': str(snapshot), 'data': str(self.config.data_root),
                           'backups': str(self.config.backup_root), 'projects': str(self.config.project_root), 'out': str(self.out)}
                process = subprocess.Popen([sys.executable, '-X', 'utf8', '-B', '-m', 'backend.standalone.worker'], cwd=EDITOR,
                                           stdin=subprocess.PIPE, stdout=subprocess.PIPE, encoding='utf-8',
                                           env={**os.environ, 'PYTHONHASHSEED': '0'},      # the same project always gives the same file
                                           creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0) if os.name == 'nt' else 0)
                process.stdin.write(json.dumps(request) + '\n')
                process.stdin.flush()
            except BaseException:
                shutil.rmtree(snapshot, ignore_errors=True)
                raise
            self.job = job = {'id': os.urandom(16).hex(), 'project': name, 'state': 'running', 'percent': 0, 'message': 'Starting',
                              'process': process, 'began': time.monotonic()}
            threading.Thread(target=self._follow, args=(job, snapshot), daemon=True).start()
            return job['id']

    def _follow(self, job, snapshot):
        process, end = job['process'], None
        try:
            for line in process.stdout:
                try:
                    row = json.loads(line)
                except ValueError:
                    continue
                if 'percent' in row:
                    job.update(percent=max(job['percent'], row['percent']), message=row['message'])
                else:
                    end = row
                    break
            process.stdin.close()
            process.wait(20)
        except (OSError, subprocess.TimeoutExpired):
            process.kill()
        finally:
            shutil.rmtree(snapshot, ignore_errors=True)
        if end and 'result' in end:
            job.update(state='complete', percent=100, message='Ready', result={**end['result'], 'seconds': round(time.monotonic() - job['began'])})
        elif job.get('cancelled'):
            job.update(state='failed', message='Cancelled. No ZIP was made.')
        else:
            job.update(state='failed', message=end['error'] if end else 'The build ended without a result. There may not be enough free memory.')

    def _find(self, token):
        if not isinstance(token, str) or not re.fullmatch(r'[0-9a-f]{32}', token):
            raise ValueError('Invalid build identifier')
        if not self.job or self.job['id'] != token:
            raise FileNotFoundError('This build is not known any more')
        return self.job

    def status(self, token):
        job = self._find(token)
        return {key: job[key] for key in ('state', 'percent', 'message', 'project', 'result') if key in job}

    def cancel(self, token):
        job = self._find(token)
        if job['state'] == 'running':
            job['cancelled'] = True
            job['process'].kill()

    def reveal(self, token):
        """Show the finished ZIP in the Explorer. Only a file this editor has just made."""
        job = self._find(token)
        path = Path(job.get('result', {}).get('file', ''))
        if job['state'] != 'complete' or not path.is_file():
            raise FileNotFoundError('The ZIP is not there any more')
        subprocess.Popen(f'explorer /select,"{path}"')
