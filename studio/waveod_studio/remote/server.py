# Author: Matt Lalumiere
"""The network front of webapp.Api: TLS (unless turned off), pairing, one session per paired device, the allow list, pushed events.
Only peers on private or link-local addresses are answered."""
import base64
import binascii
import collections
import hashlib
import ipaddress
import os
import queue
import socket
import ssl
import threading
import time

from waveod_studio import dispatch as D
from waveod_studio.i18n import tr
from waveod_studio.remote import approval, files, policy, wire

MAX_CONNECTIONS = 8
FAILS, FAIL_WINDOW_S = 5, 60.0
HANDSHAKE_S = 10.0
QUEUE = 64
LOCAL_NETS = tuple(ipaddress.ip_network(n) for n in (
    '127.0.0.0/8', '10.0.0.0/8', '172.16.0.0/12', '192.168.0.0/16', '169.254.0.0/16', '::1/128', 'fc00::/7',
    'fe80::/10'))
# operations after which the state is read again at once, and those that change the layouts
MOVES = frozenset(('load', 'edit', 'run_action', 'favorite_apply', 'block_paste', 'move', 'copy', 'rename',
                   'live_controls', 'write_controls', 'erase', 'undo_erase', 'import_preset', 'import_pack',
                   'restore', 'level_apply', 'level_undo', 'assistant_apply', 'assistant_save'))
RESTYLES = frozenset(('layout_save', 'layout_delete'))


def plain_address(address):
    """the address as accept() gives it, without the interface, an IPv4 one that came over IPv6 as IPv4"""
    text = str(address).split('%')[0]
    try:
        ip = ipaddress.ip_address(text)
    except ValueError:
        return text
    return str(getattr(ip, 'ipv4_mapped', None) or ip)


def is_local(address):
    """is `address` on the local network or this computer?"""
    try:
        ip = ipaddress.ip_address(plain_address(address))
    except ValueError:
        return False
    return any(ip in n for n in LOCAL_NETS)


class Server:
    def __init__(self, api, store, window, cert, key, port=wire.PORT, name='', version='', accept=is_local,
                 changed=None, approvals=None):
        """changed(): the pedal may have changed by a remote's call (the state poller reads it at once)"""
        self.api, self.store, self.window = api, store, window
        self.approvals = approvals or approval.Approvals()
        self.name, self.version, self._accept, self._changed = name, version, accept, changed or (lambda: None)
        self.context = None                                 # no certificate: plain TCP, the person's choice
        if cert:
            self.context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            self.context.minimum_version = ssl.TLSVersion.TLSv1_2
            self.context.load_cert_chain(cert, key)
        self.secure = self.context is not None
        self._lock = threading.Lock()
        self._sessions = set()
        self._connections = 0
        self._fails = collections.defaultdict(collections.deque)
        self._closed = False
        if socket.has_dualstack_ipv6():
            self._sock = socket.create_server(('::', port), family=socket.AF_INET6, dualstack_ipv6=True)
        else:
            self._sock = socket.create_server(('0.0.0.0', port))
        self.port = self._sock.getsockname()[1]
        self._sock.settimeout(0.5)
        self._thread = threading.Thread(target=self._serve, daemon=True)
        self._thread.start()

    # ------------------------------------------------------------------ connections
    def _limited(self, peer):
        now = time.monotonic()
        with self._lock:
            d = self._fails[peer]
            while d and now - d[0] > FAIL_WINDOW_S:
                d.popleft()
            return len(d) >= FAILS

    def failed(self, peer):
        with self._lock:
            self._fails[peer].append(time.monotonic())

    def _serve(self):
        while not self._closed:
            try:
                conn, addr = self._sock.accept()
            except socket.timeout:
                continue
            except OSError:
                if self._closed:
                    break
                time.sleep(0.2)
                continue
            peer = plain_address(addr[0])
            with self._lock:
                full = self._connections >= MAX_CONNECTIONS
            if full or not self._accept(peer) or self._limited(peer):
                conn.close()
                continue
            with self._lock:
                self._connections += 1
            threading.Thread(target=self._handshake, args=(conn, peer), daemon=True).start()

    def _handshake(self, conn, peer):
        session = None
        try:
            conn.settimeout(HANDSHAKE_S)
            sock = self.context.wrap_socket(conn, server_side=True) if self.secure else conn
            session = Session(self, sock, peer)
            with self._lock:
                if self._closed:
                    raise OSError('closed')
                self._sessions.add(session)
            session.start()
        except (OSError, ValueError):
            if session is None:
                conn.close()
            else:
                session.channel.close()
                session.channel.sock.close()
            with self._lock:
                self._connections -= 1
                self._sessions.discard(session)

    def gone(self, session):
        with self._lock:
            if session in self._sessions:
                self._sessions.discard(session)
                self._connections -= 1

    def sessions(self):
        with self._lock:
            return [s for s in self._sessions if s.device]

    # ------------------------------------------------------------------ events
    def wanted(self):
        """the events some session subscribes to"""
        return set().union(*(s.subs for s in self.sessions()), set())

    def publish(self, event, data):
        for s in self.sessions():
            if event in s.subs:
                s.channel.send(dict(event=event, data=data))

    def connected(self):
        """the ids of the devices connected now"""
        return {s.device for s in self.sessions()}

    def drop(self, device_id):
        """the device was removed: cut it off"""
        for s in self.sessions():
            if s.device == device_id:
                s.end('removed')

    def close(self, reason='off'):
        with self._lock:
            self._closed = True
            sessions = list(self._sessions)
        self.window.cancel()
        self.approvals.cancel()
        try:
            self._sock.close()
        except OSError:
            pass
        for s in sessions:
            s.end(reason)
        for s in sessions:
            s.channel.join()
        self._thread.join(2)


class Session:
    """one connection. The channel's thread only queues; calls run in order on one thread, so that the edits of a
    dragged knob arrive as they were made, and the meters and the like on another so they never wait behind one."""

    def __init__(self, server, sock, peer):
        self.server, self.peer = server, peer
        self.device = None                  # the device's id once authenticated
        self.subs = set()
        self.box = files.Box()              # its uploads, and what calls saved for it
        self._pairing = False
        self._calls, self._quick = queue.Queue(QUEUE), queue.Queue(QUEUE)
        self.channel = wire.Channel(sock, self._message, self._closed, wire.MAX_FROM_CLIENT)
        self.channel.deadline = time.monotonic() + HANDSHAKE_S

    def start(self):
        for q in (self._calls, self._quick):
            threading.Thread(target=self._work, args=(q,), daemon=True).start()
        self.channel.start()

    def end(self, reason):
        if self.device:
            self.channel.send(dict(event='closing', data=dict(reason=reason)))
        self.channel.close()

    def _closed(self):
        self.server.window.abandon(self)
        self.server.approvals.cancel(self)
        for q in (self._calls, self._quick):
            while True:                     # what was queued is not run once the caller is gone
                try:
                    q.get_nowait()
                except queue.Empty:
                    break
            q.put(None)
        self.server.gone(self)

    def _message(self, msg):
        name = msg.get('name')
        if self.device and name == 'remote.ping':
            self.channel.send(dict(id=msg.get('id'), ok=True, result=None))
            return
        q = self._quick if self.device and name in policy.AT_ONCE else self._calls
        try:
            q.put_nowait(msg)
        except queue.Full:
            self.channel.send(D.refused(msg.get('id'), 'remote.busy', tr('py.remote_busy')))

    def _work(self, q):
        while True:
            msg = q.get()
            if msg is None:
                if q is self._calls:        # after the last call that could be using a file
                    self.box.close()
                return
            try:
                if self.device:
                    self._call(msg)
                elif not self.channel.closing:      # refused already: what came with it is not looked at
                    self._before(msg)
            except Exception as e:          # noqa: BLE001 - a bad message must not leave the session without a worker
                self.channel.send(D.refused(msg.get('id'), 'error', str(e) or e.__class__.__name__))
                if not self.device:
                    self.channel.close()

    def _refuse(self, mid, code, text):
        self.channel.send(D.refused(mid, code, tr(text)))
        self.channel.close()

    def _before(self, msg):
        """pairing or authentication; anything else closes the connection"""
        mid, name, args = msg.get('id'), msg.get('name'), msg.get('args')
        a = args[0] if isinstance(args, list) and len(args) == 1 and isinstance(args[0], dict) else {}
        if name == 'remote.hello' and not self._pairing:
            self._hello(mid, a)
        elif name == 'remote.pair_begin' and not self._pairing:
            self._pair_begin(mid, a)
        elif name == 'remote.pair_reveal' and self._pairing:
            self._pair_reveal(mid, a)
        else:
            self.channel.close()

    def _pair_begin(self, mid, a):
        device = a.get('device') if isinstance(a.get('device'), dict) else {}
        device = dict(name=str(device.get('name') or '?')[:40], platform=str(device.get('platform') or '?')[:16])
        try:
            commit = bytes.fromhex(a.get('commit'))
        except (TypeError, ValueError):
            commit = b''
        ns = self.server.window.begin(self, commit, device) if len(commit) == 32 else None
        if ns is None:
            self.server.failed(self.peer)
            self._refuse(mid, 'remote.pair_closed', 'py.remote_pair_closed')
            return
        self._pairing = True
        wait = self.server.window.remaining() + 10
        self.channel.idle = wait                # the phone waits for the person at the computer
        self.channel.deadline = time.monotonic() + wait
        self.channel.send(dict(id=mid, ok=True, result=dict(ns=ns.hex(), id=self.server.store.load()['id'],
                                                            name=self.server.name)))

    def _pair_reveal(self, mid, a):
        try:
            nc = bytes.fromhex(a.get('nc'))
        except (TypeError, ValueError):
            nc = b''
        got = self.server.window.reveal(self, nc)
        if got is None:
            self.server.failed(self.peer)
            self._refuse(mid, 'remote.pair_refused', 'py.remote_pair_refused')
            return
        rec, token = got
        self.channel.send(dict(id=mid, ok=True, result=dict(device_id=rec['id'], token=token, level=rec['level'])))
        self.channel.close()

    def _hello(self, mid, a):
        contract = a.get('contract')
        if not isinstance(contract, int) or not wire.CONTRACT_MIN <= contract <= wire.CONTRACT:
            older = isinstance(contract, int) and contract < wire.CONTRACT_MIN
            self._refuse(mid, 'remote.contract', 'py.remote_update_app' if older else 'py.remote_update_computer')
            return
        rec = self.server.store.check(a.get('device_id'), a.get('token'), self.server.secure)
        if rec is None:
            self.server.failed(self.peer)
            self._refuse(mid, 'remote.auth', 'py.remote_auth')
            return
        self.server.store.seen(rec['id'])
        try:
            state = self.server.api.live_state()
        except Exception:                   # noqa: BLE001 - the pedal's trouble is not the session's
            state = None
        self.device = rec['id']
        self.channel.deadline = None
        level = self._level(rec)
        if level == 'full':
            self.channel.max_in = wire.MAX_FROM_FULL
        ops = policy.LEVELS[level]
        self.channel.send(dict(id=mid, ok=True, result=dict(
            contract=wire.CONTRACT, contract_min=wire.CONTRACT_MIN,
            service=dict(id=self.server.store.load()['id'], name=self.server.name, version=self.server.version),
            level=level, operations=sorted(ops), state=state)))

    def _level(self, rec):
        """what the device may do now: full only over TLS"""
        level = rec['level'] if rec['level'] in policy.LEVELS else 'play'
        return 'edit' if level == 'full' and not self.server.secure else level

    def _file(self, mid, name, args):
        """remote.file_*: uploading and downloading, a chunk per message"""
        try:
            a = args if isinstance(args, list) else []
            if name == 'remote.file_open' and len(a) == 2:
                result = dict(file=self.box.open(str(a[0]), a[1]), chunk=files.CHUNK)
            elif name == 'remote.file_write' and len(a) == 2:
                result = dict(size=self.box.write(str(a[0]), base64.b64decode(a[1], validate=True)))
            elif name == 'remote.file_read' and len(a) == 2:
                data, size = self.box.read(str(a[0]), a[1])
                result = dict(data=base64.b64encode(data).decode('ascii'), size=size,
                              eof=a[1] + len(data) >= size)
            elif name == 'remote.file_drop' and len(a) == 1:
                self.box.drop(str(a[0]))
                result = None
            else:
                raise files.Error(tr('py.remote_bad_call'))
        except (files.Error, OSError, TypeError, ValueError, binascii.Error):
            self.channel.send(D.refused(mid, 'remote.file', tr('py.remote_file_bad')))
            return
        self.channel.send(dict(id=mid, ok=True, result=result))

    def _confirm(self, rec, path):
        """the firmware in `path` is written only if the person at the computer says so"""
        info = self.server.api.firmware_info(path)
        with open(path, 'rb') as f:
            digest = hashlib.sha256(f.read()).hexdigest()
        self.server.approvals.ask(self, dict(device=rec['name'], action='firmware', file=os.path.basename(path),
                                             version=info['version'], size=info['size'], sha256=digest[:16]))

    def _call(self, msg):
        mid, name, args = msg.get('id'), msg.get('name'), msg.get('args', [])
        rec = self.server.store.device(self.device)     # its level and whether it still is paired, now
        if rec is None:
            self.end('removed')
            return
        if name == 'remote.subscribe':
            kinds = args[0] if isinstance(args, list) and args and isinstance(args[0], list) else []
            self.subs = {k for k in kinds if k in ('state', 'meters', 'layouts')}
            self.channel.send(dict(id=mid, ok=True, result=None))
            if 'state' in self.subs:
                state = self.server.api.live_state()
                self.channel.send(dict(event='state', data=state))
            return
        level = self._level(rec)
        if isinstance(name, str) and name.startswith('remote.file_'):
            if level != 'full':
                self.channel.send(D.refused(mid, 'remote.not_allowed', tr('py.remote_not_allowed')))
            else:
                self._file(mid, name, args)
            return
        api = self.server.api
        if name not in policy.AT_ONCE and (getattr(api, '_updating', False) or getattr(api, '_progress', None)):
            self.channel.send(D.refused(mid, 'remote.pedal_busy', tr('py.remote_pedal_busy')))
            return

        def ok(n, a):
            return policy.allowed(level, n, a) and policy.paths_ok(n, a, self.box.owns)
        try:
            call = self.box.call(msg.get('files', ()) if level == 'full' else ())
            if name in policy.CONFIRMED and isinstance(args, list) and ok(name, args):
                self._confirm(rec, args[0])
                rec = self.server.store.device(self.device)         # still allowed after the wait?
                if rec is None or self._level(rec) != 'full' or self.channel.closing:
                    return
        except approval.Refused as e:
            self.channel.send(D.refused(mid, e.code, str(e)))
            return
        except Exception as e:              # noqa: BLE001 - a bad file is told to the caller
            self.channel.send(D.refused(mid, 'error', str(e) or e.__class__.__name__))
            return
        with call:
            reply = D.dispatch(api, msg, ok)
        if reply['ok']:
            made = call.made()
            if made:
                reply['files'] = made
            if name == 'update_download_firmware':
                self.box.allow(reply['result']['path'])
        try:
            self.channel.send(reply)
        except (TypeError, ValueError):     # a result that is not JSON (NaN from the pedal)
            self.channel.send(D.refused(mid, 'error', tr('py.remote_bad_call')))
        if reply['ok'] and name in MOVES:
            self.server._changed()
        if reply['ok'] and name in RESTYLES:
            self.server.publish('layouts', {})
