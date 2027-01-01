# Author: Matt Lalumiere
"""Copies of what Studio deletes from the pedal, so it can be put back (spec 004). Each item is two files in
data_dir()/vault: <id>.bin, the pedal's own bytes, and <id>.json, what they are. A delete goes ahead only after save()
has written both and read them back. Nothing but pedal content is ever stored here (no settings, keys or tokens)."""
import json
import os
import time
import zlib

from waveod_studio import paths
from waveod_studio.i18n import tr

KINDS = ('preset', 'module', 'drum', 'favorite', 'theme', 'ir', 'capture')


class VaultError(RuntimeError):
    pass


def root():
    return os.path.join(paths.data_dir(), 'vault')


def _write(path, body):
    with open(path, 'wb') as f:
        f.write(body)
        f.flush()
        os.fsync(f.fileno())
    with open(path, 'rb') as f:
        if f.read() != body:
            raise OSError('read back differs')


def save(kind, place, name, data):
    """a verified copy of `data`, taken from `place` (preset index, drum place, favorite key, module id); its id.
    VaultError when it cannot be written: the caller must not delete then."""
    data = bytes(data)
    now = time.time()
    meta = dict(kind=kind, place=place, name=name, size=len(data), crc32=zlib.crc32(data), created=now)
    base = '%s-%09d-%s-%x' % (time.strftime('%Y%m%d-%H%M%S', time.localtime(now)), int(now % 1 * 1e9), kind,
                              meta['crc32'])
    try:
        os.makedirs(root(), exist_ok=True)
        _write(os.path.join(root(), base + '.bin'), data)
        _write(os.path.join(root(), base + '.json'), json.dumps(meta, ensure_ascii=False).encode('utf-8'))
    except OSError as e:
        raise VaultError(tr('py.vault_write', error=e)) from None
    return base


def items():
    """every copy, newest first: [dict(id, kind, place, name, size, crc32, created)]"""
    try:
        names = os.listdir(root())
    except OSError:
        return []
    out = []
    for n in sorted(names, reverse=True):
        if not n.endswith('.json'):
            continue
        try:
            with open(os.path.join(root(), n), encoding='utf-8') as f:
                m = json.load(f)
            if m['kind'] in KINDS:
                out.append(dict(m, id=n[:-5]))
        except (OSError, ValueError, KeyError, TypeError):
            continue                                        # not one of ours, or cut short: not offered
    return out


def load(id_):
    """(meta, bytes) of a copy, checked; VaultError when it is gone or damaged"""
    m = next((x for x in items() if x['id'] == id_), None)
    if m is None:
        raise VaultError(tr('py.vault_gone'))
    try:
        with open(os.path.join(root(), m['id'] + '.bin'), 'rb') as f:
            data = f.read()
    except OSError:
        raise VaultError(tr('py.vault_gone')) from None
    if len(data) != m['size'] or zlib.crc32(data) != m['crc32']:
        raise VaultError(tr('py.vault_damaged', name=m['name']))
    return m, data
