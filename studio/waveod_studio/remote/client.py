# Author: Matt Lalumiere
"""The other end of the contract, for the phone apps (in their embedded Python) and the tests. Standard library
only; it writes no file: pair() hands the credentials to the caller, who keeps them in the platform's secure
storage.

    creds = client.pair(host, port, {'name': 'My iPhone', 'platform': 'ios'}, on_code=show_six_digits)
    api = client.RemoteApi(creds, app='ios 0.1.0', on_event=handle_event, on_link=handle_link)
    api.start(); api.subscribe(['state']); api.call('load', [12])

call() answers in the shape of the mobile bridge, {id, ok, result | message, code}. A call is never repeated: one
whose connection dropped is reported failed, whether or not the computer ran it.

Files (a `full` device): the computer's file dialogs are never opened for a device. Upload what the person picked
and pass it to the pick_* call (or favorite_import, theme_open) that would have opened one:

    handle = api.upload('My sound.wvp', data)
    picked = api.call('pick_preset', files=[handle])['result']
    api.call('import_preset', [12, picked['path']])

A call that saves a file (export_preset, backup, favorite_export, theme_save, dump_flash) answers with `files`,
[{file, name, size}]: download(files[0]['file']) gives the bytes. update_firmware waits for a yes at the computer:
give it, restore, backup and dump_flash a timeout of 900 s and poll 'progress' meanwhile."""
import base64
import hashlib
import json
import secrets
import socket
import ssl
import threading
import time

from waveod_studio.i18n import tr
from waveod_studio.remote import wire

RETRY_S = (1, 1, 2, 3, 5)


class RemoteError(RuntimeError):
    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


def _unreachable():
    return RemoteError('remote.unreachable', tr('py.remote_unreachable'))


def connect(host, port, expected=None, timeout=10.0, secure=True):
    """(the socket, the certificate's SHA-256). With `expected` (32 bytes), a different certificate closes the
    connection before anything is sent. secure=False: plain TCP, for a computer whose person turned TLS off; there is
    no certificate, so the fingerprint is empty."""
    if not secure:
        try:
            return socket.create_connection((host, int(port)), timeout=timeout), b''
        except OSError:
            raise _unreachable() from None
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.check_hostname = False                  # the certificate is self-signed: its fingerprint is the check
    context.verify_mode = ssl.CERT_NONE
    try:
        raw = socket.create_connection((host, int(port)), timeout=timeout)
        try:
            tls = context.wrap_socket(raw)
        except BaseException:
            raw.close()
            raise
    except OSError:
        raise _unreachable() from None
    seen = hashlib.sha256(tls.getpeercert(binary_form=True)).digest()
    if expected is not None and seen != expected:
        tls.close()
        raise RemoteError('remote.identity', tr('py.remote_identity'))
    return tls, seen


class _Blocking:
    """one request and its answer at a time, for pairing"""

    def __init__(self, sock):
        self.sock, self.buf, self.id = sock, bytearray(), 0

    def ask(self, name, arg):
        self.id += 1
        try:
            self.sock.sendall(wire.encode(dict(id=self.id, name=name, args=[arg])))
            while b'\n' not in self.buf:
                chunk = self.sock.recv(65536)
                if not chunk or len(self.buf) > wire.MAX_FROM_SERVICE:
                    raise _unreachable()
                self.buf += chunk
            line, _, rest = bytes(self.buf).partition(b'\n')
            self.buf = bytearray(rest)
            r = json.loads(line)
        except (OSError, ValueError):
            raise _unreachable() from None
        if not r.get('ok'):
            raise RemoteError(str(r.get('code')), str(r.get('message')))
        return r['result']


def pair(host, port, device, on_code, timeout=150.0, secure=True):
    """pair with the computer at host:port. on_code(six digits) is called before the computer asks its person: show
    them so the two can be compared. Returns the credentials, a dict of strings, a port and `secure`.
    secure=False only when the person chose it: it is never fallen back to."""
    sock, fingerprint = connect(host, port, secure=secure)
    try:
        sock.settimeout(timeout)
        link = _Blocking(sock)
        nc = secrets.token_bytes(32)
        first = link.ask('remote.pair_begin', dict(commit=hashlib.sha256(nc).hexdigest(), device=device))
        on_code(wire.pair_code(fingerprint, nc, bytes.fromhex(first['ns'])))
        got = link.ask('remote.pair_reveal', dict(nc=nc.hex()))
        return dict(id=first['id'], name=first['name'], fingerprint=fingerprint.hex(), device_id=got['device_id'],
                    token=got['token'], host=host, port=int(port), secure=bool(secure))
    finally:
        sock.close()


class RemoteApi:
    """a paired computer. on_event(name, data) and on_link(state, code, message) run on other threads; state is
    'connecting', 'connected', 'away' (will try again) or 'stopped' (it will not: unpaired, or versions differ)."""

    def __init__(self, credentials, app='', on_event=None, on_link=None):
        self.credentials, self.app = dict(credentials), app
        self._on_event = on_event or (lambda *a: None)
        self._on_link = on_link or (lambda *a: None)
        self.welcome = None                         # remote.hello's answer while connected
        self.state = 'away'
        self._lock = threading.Lock()
        self._channel = None
        self._pending = {}                          # id: [event, reply]
        self._next = 0
        self._subs = []
        self._closing = False
        self._up = threading.Event()
        self._down = threading.Event()
        self._wake = threading.Event()
        self._thread = None
        self._reason = ''                           # why the computer said it was closing

    def set_address(self, host, port):
        """discovery found the computer somewhere else"""
        self.credentials.update(host=host, port=int(port))
        self._wake.set()

    def start(self):
        if self._thread is None:
            self._thread = threading.Thread(target=self._run, daemon=True)
            self._thread.start()

    def wait(self, timeout=10.0):
        """until connected; False when it is not"""
        return self._up.wait(timeout)

    def close(self):
        self._closing = True
        self._wake.set()
        with self._lock:
            ch = self._channel
        if ch is not None:
            ch.close()
        self._down.set()
        if self._thread is not None:
            self._thread.join(3)

    def subscribe(self, events):
        self._subs = list(events)
        if self._up.is_set():
            return self.call('remote.subscribe', [self._subs])
        return None

    def upload(self, name, data, timeout=30.0):
        """`data` (bytes) as a file on the computer, for this connection; its handle. Raises RemoteError."""
        got = self._ok(self.call('remote.file_open', [name, len(data)], timeout))
        for at in range(0, len(data), got['chunk']):
            part = base64.b64encode(data[at:at + got['chunk']]).decode('ascii')
            self._ok(self.call('remote.file_write', [got['file'], part], timeout))
        return got['file']

    def download(self, handle, timeout=30.0):
        """the bytes of a file a call saved. Raises RemoteError."""
        data = bytearray()
        while True:
            got = self._ok(self.call('remote.file_read', [handle, len(data)], timeout))
            data += base64.b64decode(got['data'])
            if got['eof']:
                return bytes(data)

    @staticmethod
    def _ok(reply):
        if not reply.get('ok'):
            raise RemoteError(reply.get('code'), reply.get('message'))
        return reply['result']

    def call(self, name, args=(), timeout=30.0, files=()):
        with self._lock:
            ch = self._channel if self._up.is_set() else None
            self._next += 1
            mid = self._next
            if ch is not None:
                slot = self._pending[mid] = [threading.Event(), None]
        if ch is None:
            return self._failed(mid)
        try:
            msg = dict(id=mid, name=name, args=list(args))
            if files:
                msg['files'] = list(files)
            sent = ch.send(msg)
        except (TypeError, ValueError):
            sent = False
        if sent:
            slot[0].wait(timeout)
        with self._lock:
            self._pending.pop(mid, None)
        return slot[1] if slot[1] is not None else self._failed(mid)

    @staticmethod
    def _failed(mid):
        e = _unreachable()
        return dict(id=mid, ok=False, code=e.code, message=str(e))

    # ------------------------------------------------------------------ the connection
    def _link(self, state, code='', message=''):
        self.state = state
        self._on_link(state, code, message)

    def _message(self, msg):
        if 'event' in msg:
            if msg['event'] == 'closing':
                self._reason = (msg.get('data') or {}).get('reason', '')
            self._on_event(msg['event'], msg.get('data'))
            return
        with self._lock:
            slot = self._pending.get(msg.get('id'))
        if slot is not None:
            slot[1] = msg
            slot[0].set()

    def _lost(self):
        with self._lock:
            self._up.clear()
            self._channel, self.welcome = None, None
            pending = list(self._pending.items())
        for mid, slot in pending:
            if slot[1] is None:
                slot[1] = self._failed(mid)
                slot[0].set()
        self._down.set()

    def _run(self):
        tries = 0
        while not self._closing:
            self._reason = ''
            self._link('connecting')
            try:
                self._session()
                tries = 0
            except RemoteError as e:
                if e.code in ('remote.auth', 'remote.contract'):
                    self._link('stopped', e.code, str(e))
                    return
                self._link('away', e.code, str(e))
            if self._closing:
                break
            if self._reason == 'removed':
                self._link('stopped', 'remote.auth', tr('py.remote_auth'))
                return
            if self.state == 'connected':
                self._link('away', 'remote.unreachable', tr('py.remote_unreachable'))
            self._wake.wait(1 if self._reason == 'handover' else RETRY_S[min(tries, len(RETRY_S) - 1)])
            self._wake.clear()
            tries += 1

    def _session(self):
        """one connection, from the handshake until it drops"""
        c = self.credentials
        secure = c.get('secure') is not False
        sock, _ = connect(c['host'], c['port'], bytes.fromhex(c['fingerprint']) if secure else None, timeout=5.0,
                          secure=secure)
        self._down.clear()
        ch = wire.Channel(sock, self._message, self._lost, wire.MAX_FROM_SERVICE)
        with self._lock:
            self._channel = ch
            self._next += 1
            mid = self._next
            slot = self._pending[mid] = [threading.Event(), None]
        ch.start()
        try:
            ch.send(dict(id=mid, name='remote.hello', args=[dict(contract=wire.CONTRACT, device_id=c['device_id'],
                                                                  token=c['token'], app=self.app)]))
            slot[0].wait(10)
            reply = slot[1]
            if not reply or not reply.get('ok'):
                reply = reply or self._failed(mid)
                raise RemoteError(reply.get('code'), reply.get('message'))
            self.welcome = reply['result']
            with self._lock:
                if self._channel is not ch:
                    raise _unreachable()
                self._up.set()
            self._link('connected')
            if self._subs:
                ch.send(dict(id=0, name='remote.subscribe', args=[self._subs]))
            ping = time.monotonic() + wire.PING_S
            while not self._down.wait(max(0.0, ping - time.monotonic())) and not self._closing:
                ping = time.monotonic() + wire.PING_S
                ch.send(dict(id=0, name='remote.ping', args=[]))
        finally:
            with self._lock:
                self._pending.pop(mid, None)
            ch.close()
            ch.join()
