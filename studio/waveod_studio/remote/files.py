# Author: Matt Lalumiere
"""The files of one connection. A device never names a path of the computer: it uploads into a folder made for its
session, and where Studio would open a file dialog, the call gets what was uploaded or a new place in that folder."""
import os
import re
import shutil
import tempfile
import threading

from waveod_studio.i18n import tr

MAX_FILE, MAX_SESSION, MAX_FILES = 64 << 20, 160 << 20, 64
CHUNK = 512 << 10

_here = threading.local()


def current():
    """the call a device is making on this thread, or None: the Studio's own page"""
    return getattr(_here, 'call', None)


def _safe(name):
    name = re.sub(r'[^\w .()\[\]+-]+', ' ', os.path.basename(str(name).replace('\\', '/'))).strip().lstrip('.')
    stem, ext = os.path.splitext(name)
    return (stem[:80] + ext[:12]) or 'file'


class Error(RuntimeError):
    pass


def _bad():
    return Error(tr('py.remote_file_bad'))


class Box:
    def __init__(self):
        self._folder = None
        self._files = {}                # handle: dict(path, size (announced), have)
        self._owned = set()             # the paths a call of this session may name
        self._n = 0

    def _place(self, name):
        if self._folder is None:
            self._folder = tempfile.mkdtemp(prefix='waveod-remote-')
        if len(self._files) >= MAX_FILES:
            raise _bad()
        self._n += 1
        sub = os.path.join(self._folder, str(self._n))
        os.mkdir(sub)
        return str(self._n), os.path.join(sub, _safe(name))

    def open(self, name, size):
        """a file to be uploaded; its handle"""
        if not isinstance(size, int) or isinstance(size, bool) or not 0 <= size <= MAX_FILE:
            raise _bad()
        if size + sum(f['size'] for f in self._files.values()) > MAX_SESSION:
            raise _bad()
        handle, path = self._place(name)
        with open(path, 'wb'):
            pass
        self._files[handle] = dict(path=path, size=size, have=0)
        return handle

    def write(self, handle, data):
        f = self._files.get(handle)
        if f is None or f['have'] + len(data) > f['size']:
            raise _bad()
        with open(f['path'], 'ab') as out:
            out.write(data)
        f['have'] += len(data)
        return f['have']

    def read(self, handle, offset):
        """(the bytes from offset, a chunk at most; the file's size)"""
        f = self._files.get(handle)
        if f is None or not isinstance(offset, int) or isinstance(offset, bool) or offset < 0:
            raise _bad()
        with open(f['path'], 'rb') as src:
            src.seek(offset)
            return src.read(CHUNK), f['have']

    def drop(self, handle):
        f = self._files.pop(handle, None)
        if f is not None:
            self._owned.discard(f['path'])
            shutil.rmtree(os.path.dirname(f['path']), ignore_errors=True)

    def owns(self, path):
        f = next((f for f in self._files.values() if f['path'] == path), None)
        return path in self._owned or (f is not None and f['have'] == f['size'])

    def allow(self, path):
        """a file the service itself fetched for this session (a downloaded firmware)"""
        self._owned.add(str(path))

    def call(self, handles=()):
        """the context of one call: `handles`, what its file dialog gives"""
        if not isinstance(handles, list) and handles != ():
            raise _bad()
        paths = []
        for h in handles:
            f = self._files.get(h) if isinstance(h, str) else None
            if f is None or f['have'] != f['size']:
                raise _bad()
            paths.append(f['path'])
        return Call(self, paths)

    def close(self):
        if self._folder is not None:
            shutil.rmtree(self._folder, ignore_errors=True)
        self._folder, self._files, self._owned = None, {}, set()


class Call:
    def __init__(self, box, given):
        self.box, self.given, self._saves = box, given, []

    def __enter__(self):
        _here.call = self
        return self

    def __exit__(self, *exc):
        _here.call = None

    def ask(self, save, name, many):
        """what webapp.Api._ask_path answers for a device: None is a cancelled dialog"""
        if not save:
            return (list(self.given) or None) if many else next(iter(self.given), None)
        handle, path = self.box._place(name or 'file')
        self._saves.append(handle)
        self.box._files[handle] = dict(path=path, size=0, have=0)
        return path

    def made(self):
        """the files the call wrote: [dict(file, name, size)], ready to be read"""
        out = []
        for handle in self._saves:
            f = self.box._files[handle]
            folder = os.path.dirname(f['path'])
            for name in sorted(os.listdir(folder)):     # the code may have added the extension
                path = os.path.join(folder, name)
                size = os.path.getsize(path)
                f.update(path=path, size=size, have=size)
                out.append(dict(file=handle, name=name, size=size))
                break
        return out
