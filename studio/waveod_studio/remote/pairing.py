# Author: Matt Lalumiere
"""remote.json (the settings and the paired devices) and the pairing window. A device's token is kept only as its
SHA-256."""
import hashlib
import hmac
import json
import os
import secrets
import threading
import time

from waveod_studio import paths
from waveod_studio.i18n import tr
from waveod_studio.remote import wire

LEVELS = ('play', 'edit', 'full')
WINDOW_S = 120
MAX_DEVICES = 16


def write_json(path, data):
    """whole and renamed into place, readable by this user only"""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = '%s.%d.new' % (path, os.getpid())
    fd = os.open(tmp, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(fd, 'w', encoding='utf-8') as f:
        json.dump(data, f, indent=1, ensure_ascii=False)
    os.replace(tmp, path)


def _hash(token):
    return hashlib.sha256(token.encode('utf-8')).hexdigest()


class Store:
    """read again from the file on every use: the Studio and the headless service take turns with it"""

    def __init__(self, folder=None):
        self.path = os.path.join(folder or paths.data_dir(), 'remote.json')
        self._lock = threading.RLock()

    def load(self):
        try:
            with open(self.path, encoding='utf-8') as f:
                d = json.load(f)
            if not isinstance(d, dict):
                d = {}
        except (OSError, ValueError):
            d = {}
        port = d.get('port')
        return dict(version=1, enabled=d.get('enabled') is True,
                    port=port if isinstance(port, int) and 0 <= port < 65536 else wire.PORT,
                    secure=d.get('secure') is not False, login=d.get('login') is True, id=str(d.get('id') or ''),
                    devices=[x for x in d.get('devices') or [] if isinstance(x, dict) and x.get('id')])

    def update(self, change):
        """change(data) edits it; returns what it returns"""
        with self._lock:
            d = self.load()
            if not d['id']:
                d['id'] = secrets.token_hex(16)
            out = change(d)
            write_json(self.path, d)
            return out

    def devices(self):
        """for the panel: without the hashes"""
        return [dict({k: x.get(k) for k in ('id', 'name', 'platform', 'level', 'paired', 'seen')},
                     secure=x.get('secure') is not False) for x in self.load()['devices']]

    def add_device(self, name, platform, secure=True):
        """(the record, the token: given out once). `secure`: paired over TLS."""
        token = secrets.token_hex(32)
        now = int(time.time())
        rec = dict(id=secrets.token_hex(8), name=name, platform=platform, level='play', token_sha256=_hash(token),
                   paired=now, seen=now, secure=secure)

        def change(d):
            if len(d['devices']) >= MAX_DEVICES:
                raise RuntimeError(tr('py.remote_too_many_devices', n=MAX_DEVICES))
            d['devices'].append(rec)
        self.update(change)
        return rec, token

    def check(self, device_id, token, secure=True):
        """the device's record, or None. A token is good only over the kind of connection it was given out on: one
        that travelled in the clear never opens a TLS session, and turning TLS off does not expose the others."""
        found = None
        want = _hash(str(token))
        for x in self.load()['devices']:
            if (x['id'] == device_id and (x.get('secure') is not False) == secure
                    and hmac.compare_digest(str(x.get('token_sha256', '')), want)):
                found = x
        return found

    def device(self, device_id):
        return next((x for x in self.load()['devices'] if x['id'] == device_id), None)

    def seen(self, device_id):
        def change(d):
            for x in d['devices']:
                if x['id'] == device_id:
                    x['seen'] = int(time.time())
        self.update(change)

    def set_level(self, device_id, level):
        if level not in LEVELS:
            raise RuntimeError(tr('py.remote_bad_call'))

        def change(d):
            for x in d['devices']:
                if x['id'] == device_id:
                    if level == 'full' and (x.get('secure') is False or not d['secure']):
                        raise RuntimeError(tr('py.remote_full_needs_secure'))
                    x['level'] = level
        self.update(change)

    def remove(self, device_id):
        def change(d):
            d['devices'] = [x for x in d['devices'] if x['id'] != device_id]
        self.update(change)


class Window:
    """one pairing at a time: opened at the computer, the phone commits to nc, gets ns, reveals nc; both show the
    code and the person allows or refuses at the computer"""

    def __init__(self, store, fingerprint):
        self.store, self.fingerprint = store, fingerprint
        self._lock = threading.Lock()
        self._until = 0.0
        self._attempt = None            # dict(owner, commit, ns, device, code, answer, event)

    def open(self, seconds=WINDOW_S):
        self.cancel()
        with self._lock:
            self._until = time.monotonic() + seconds

    def remaining(self):
        return max(0.0, self._until - time.monotonic())

    def state(self):
        with self._lock:
            a = self._attempt
            waiting = a is not None and a['code'] is not None and a['answer'] is None
            return dict(open=self.remaining() > 0, seconds=int(self.remaining()),
                        code=a['code'] if waiting else None,
                        device=dict(a['device']) if waiting else None)

    def cancel(self):
        with self._lock:
            self._until = 0.0
            if self._attempt is not None:
                self._attempt['event'].set()
                self._attempt = None

    def begin(self, owner, commit, device):
        """ns (bytes), or None when no pairing is possible. `owner` identifies the connection."""
        with self._lock:
            if self.remaining() <= 0 or self._attempt is not None:
                return None
            ns = secrets.token_bytes(32)
            self._attempt = dict(owner=owner, commit=commit, ns=ns, device=device, code=None, answer=None,
                                 event=threading.Event())
            return ns

    def abandon(self, owner):
        with self._lock:
            if self._attempt is not None and self._attempt['owner'] is owner:
                self._attempt['event'].set()
                self._attempt = None
                self._until = 0.0       # one try per window: a guess cannot be repeated

    def reveal(self, owner, nc):
        """waits for the person's answer: (record, token), or None when refused, timed out or wrong"""
        with self._lock:
            a = self._attempt
            if a is None or a['owner'] is not owner or a['code'] is not None:
                return None
            if not hmac.compare_digest(hashlib.sha256(nc).digest(), a['commit']):
                a = None
            else:
                a['code'] = wire.pair_code(self.fingerprint, nc, a['ns'])
        if a is None:
            self.abandon(owner)
            return None
        a['event'].wait(self.remaining())
        with self._lock:
            ok = self._attempt is a and a['answer'] is True
            if self._attempt is a:
                self._attempt = None
                self._until = 0.0
        if not ok:
            return None
        return self.store.add_device(a['device']['name'], a['device']['platform'], secure=bool(self.fingerprint))

    def answer(self, allow, code=None):
        """the click at the computer; `code`: the one the person saw, so an answer never lands on another try"""
        with self._lock:
            a = self._attempt
            if a is None or a['code'] is None or (code is not None and code != a['code']):
                return False
            a['answer'] = bool(allow)
            a['event'].set()
            return True
