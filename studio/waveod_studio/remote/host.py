# Author: Matt Lalumiere
"""Serving, in whichever process has the pedal (the Studio or the headless service): the server, the state poller
and the announcement on the network, started and stopped as one. Nothing opens a socket until start() finds remote
control on."""
import socket
import threading

from waveod_studio.i18n import tr
from waveod_studio.remote import approval, autostart, certs, discovery, pairing, wire


def computer_name():
    return socket.gethostname().split('.')[0][:40] or 'waveod'


def version():
    try:
        from importlib.metadata import version as of
        return of('waveod-studio')
    except Exception:                       # noqa: BLE001 - run from the sources, or packaged without metadata
        return ''


def addresses():
    """this computer's addresses on its networks, for a phone that is told where to look. Sends nothing: a UDP
    socket "connected" to a private address only picks the interface."""
    out = []
    for probe in ('10.255.255.255', '192.168.255.255', '172.31.255.255'):
        try:
            with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
                s.connect((probe, 9))
                a = s.getsockname()[0]
        except OSError:
            continue
        if a != '0.0.0.0' and not a.startswith('127.') and a not in out:
            out.append(a)
    return out


class Host:
    def __init__(self, api, folder=None, force=False, announce=True):
        """force: serve even when the setting is off (development against the emulator); announce: DNS-SD"""
        self.api = api
        self.folder, self.force, self.announce = folder, force, announce
        self.store = pairing.Store(folder)
        self.approvals = approval.Approvals()
        self.server = self.window = self._poller = self._advert = None
        self.error = ''
        self._lock = threading.RLock()
        self._closed = threading.Event()
        self._watching = None

    @property
    def running(self):
        return self.server is not None

    def start(self):
        """serve when remote control is on; True when serving. A failure is kept in `error`."""
        with self._lock:
            if self.server is not None:
                return True
            if self._closed.is_set():
                return False
            settings = self.store.load()
            if not (settings['enabled'] or self.force):
                self.error = ''
                return False
            try:
                self.store.update(lambda d: None)               # gives the computer its id
                cert, key = certs.ensure(self.folder) if settings['secure'] else (None, None)
                from waveod_studio.remote import live, server
                window = pairing.Window(self.store, certs.fingerprint(cert) if cert else b'')
                name = computer_name()
                self.server = server.Server(self.api, self.store, window, cert, key, port=settings['port'],
                                            name=name, version=version(), approvals=self.approvals)
                self.window = window
                self._poller = live.Poller(self.api, self.server)
                self.server._changed = self._poller.poke
            except (OSError, RuntimeError, ValueError) as e:
                self.error = tr('py.remote_start_failed', error=str(e) or e.__class__.__name__)
                return False
            self.error = ''
            if self.announce:
                self._advert = discovery.advertise(name, self.server.port,
                                                   dict(id=self.store.load()['id'], v=str(wire.CONTRACT),
                                                        tls='1' if self.server.secure else '0'))
            return True

    def watch(self, every=1.0):
        """keep trying start() until close(): the headless service may still hold the port for a moment after the
        Studio opened"""
        def go():
            while not self._closed.is_set():
                self.start()
                self._closed.wait(every)
        if self._watching is None:
            self._watching = threading.Thread(target=go, daemon=True)
            self._watching.start()

    def close(self, reason):
        """stop, and stay stopped"""
        self._closed.set()
        if self._watching is not None:
            self._watching.join(3)
        self.stop(reason)

    def stop(self, reason='off'):
        with self._lock:
            advert, self._advert = self._advert, None
            poller, self._poller = self._poller, None
            server, self.server = self.server, None
            self.window = None
        if advert is not None:
            advert.close()
        if poller is not None:
            poller.close()
        if server is not None:
            server.close(reason)

    # ------------------------------------------------------------------ what the settings panel does
    def status(self):
        s = self.store.load()
        connected = self.server.connected() if self.server is not None else set()
        return dict(enabled=s['enabled'], running=self.running, port=self.server.port if self.server else s['port'],
                    secure=s['secure'], login=autostart.enabled(), error=self.error, name=computer_name(),
                    addresses=addresses() if self.running else [],
                    devices=[dict(d, connected=d['id'] in connected) for d in self.store.devices()])

    def change(self, changes):
        """{enabled: bool, port: int, secure: bool, login: bool}, any of them"""
        changes = dict(changes)
        if 'login' in changes:
            autostart.set_enabled(changes['login'] is True)
        restart = False

        def apply(d):
            nonlocal restart
            if 'enabled' in changes:
                d['enabled'] = changes['enabled'] is True
                restart = True
            if 'login' in changes:
                d['login'] = changes['login'] is True
            if 'port' in changes:
                port = int(changes['port'])
                if not 1024 <= port <= 65535:
                    raise RuntimeError(tr('py.remote_port'))
                restart = restart or port != d['port']
                d['port'] = port
            if 'secure' in changes:
                secure = changes['secure'] is not False
                restart = restart or secure != d['secure']
                d['secure'] = secure
        self.store.update(apply)
        if restart:
            self.stop('off')
            self.start()

    def pair_start(self):
        if not self.start():
            raise RuntimeError(self.error or tr('py.remote_off'))
        self.window.open()

    def pair_state(self):
        if self.window is None:
            return dict(open=False, seconds=0, code=None, device=None)
        return self.window.state()

    def pair_answer(self, allow, code):
        return self.window is not None and self.window.answer(allow, code)

    def pair_cancel(self):
        if self.window is not None:
            self.window.cancel()

    def set_level(self, device_id, level):
        self.store.set_level(device_id, level)
        if self.server is not None:             # it reconnects and learns its new list of operations
            for s in self.server.sessions():
                if s.device == device_id:
                    s.end('handover')

    def remove(self, device_id):
        self.store.remove(device_id)
        if self.server is not None:
            self.server.drop(device_id)
