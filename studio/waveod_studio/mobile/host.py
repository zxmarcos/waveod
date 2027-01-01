# Author: Matt Lalumiere
"""The phone app's side of Python: one JSON object per line in, one out. The app writes {id, name, args} and reads
{id, ok, result | code, message} and {event, data}. It talks to a waveod service on a computer through
remote/client.py (specs/010-remote-service). The credentials are the app's to keep (the Keychain): connect() is
given them, and status() answers without the token.

The descriptors are named by WAVEOD_IN and WAVEOD_OUT."""
import json
import os
import tempfile
import threading

from waveod_studio.mobile import book
from waveod_studio.remote import client

# what the page may ask of the computer; the service has its own list on top
REMOTE = frozenset(('presets', 'block', 'load', 'edit', 'run_action'))
# these may wait on a person at the computer, or move the whole of the pedal's memory
LONG = frozenset(('update_firmware', 'backup', 'restore', 'dump_flash'))


class Host:
    def __init__(self, send, platform='ios'):
        self._send = send                       # send(dict), from any thread
        self.platform = platform                # what the computer lists this device as
        self.api = None
        self.saved = None
        self.link = dict(state='none', code='', message='')
        self.state = None                       # live_state, as the service last sent it
        self.level = 'play'
        self.busy = 0                           # calls of Studio's page that have not come back

    # ------------------------------------------------------------------ from the computer
    def _event(self, name, data):
        if name == 'state':
            self.state = data
            self._send(dict(event='state', data=None))

    def _link(self, state, code, message):
        self.link = dict(state=state, code=code, message=message)
        if state == 'connected':
            welcome = self.api.welcome if self.api else None
            if welcome:
                self.level = welcome.get('level', 'play')
                self.state = welcome.get('state') or self.state
        else:
            self.state = None
        self._send(dict(event='link', data=self.link))

    # ------------------------------------------------------------------ from the app
    def connect(self, credentials):
        saved = {k: credentials.get(k) for k in ('name', 'host', 'port', 'secure')}
        if self.busy and saved == self.saved:   # back from the background: a long call keeps its connection
            return
        self.disconnect()
        self.saved = saved
        api = client.RemoteApi(credentials, app=self.platform)

        # a connection that has been replaced says nothing more
        api._on_event = lambda n, d: self._event(n, d) if self.api is api else None
        api._on_link = lambda *a: self._link(*a) if self.api is api else None
        self.api = api
        api.subscribe(['state'])
        api.start()

    def disconnect(self):
        api, self.api = self.api, None
        self.saved, self.state = None, None
        self.link = dict(state='none', code='', message='')
        if api is not None:
            api.close()

    def book(self, stored, op, arg=None):
        return book.change(stored, op, arg)

    def status(self):
        return dict(saved=self.saved, link=self.link, level=self.level, state=self.state)

    def pair(self, host, port, secure, device):
        return client.pair(host, int(port), dict(name=device, platform=self.platform),
                           lambda code: self._send(dict(event='code', data=code)), secure=bool(secure))

    def studio(self, mid, op, args, paths=()):
        """a call of Studio's own page. `paths`: the files the person picked on this device, uploaded to stand for
        the computer's file dialog. Files the call saved there come back as `saved`, paths on this device."""
        api = self.api
        if api is None:
            return client.RemoteApi._failed(mid)
        self.busy += 1
        try:
            handles = []
            for path in paths:
                with open(path, 'rb') as f:
                    handles.append(api.upload(os.path.basename(path), f.read()))
            extra = dict(files=handles) if handles else {}
            reply = dict(api.call(op, args, timeout=900.0 if op in LONG else 120.0, **extra))
            made = reply.pop('files', None)
            if reply.get('ok') and made:
                folder = tempfile.mkdtemp(prefix='waveod-saved-')
                reply['saved'] = []
                for one in made:
                    data = api.download(one['file'])
                    path = os.path.join(folder, os.path.basename(one['name']) or 'file')
                    with open(path, 'wb') as f:
                        f.write(data)
                    reply['saved'].append(path)
            return reply
        finally:
            self.busy -= 1

    def handle(self, msg):
        """the reply to one message of the app"""
        mid, name, args = msg.get('id'), msg.get('name'), msg.get('args') or []
        try:
            if name == 'call':                  # [operation, args]: Studio's own page; the service's list decides
                return dict(self.studio(mid, *args), id=mid)
            if name == 'call_files':            # [operation, args, paths picked on this device]
                return dict(self.studio(mid, *args), id=mid)
            if name in REMOTE:
                if self.api is None:
                    return dict(client.RemoteApi._failed(mid))
                reply = self.api.call(name, args)
                return dict(reply, id=mid)
            if name in ('connect', 'disconnect', 'status', 'pair', 'book'):
                return dict(id=mid, ok=True, result=getattr(self, name)(*args))
            return dict(id=mid, ok=False, code='remote.not_allowed', message=str(name))
        except Exception as e:                  # noqa: BLE001 - told to the app
            return dict(id=mid, ok=False, code=getattr(e, 'code', 'error'), message=str(e) or type(e).__name__)


def serve(source, sink):
    """handle the app's messages until it closes the pipe; each on its own thread, since some wait on the network"""
    lock = threading.Lock()

    def send(obj):
        line = json.dumps(obj, ensure_ascii=False) + '\n'
        with lock:
            sink.write(line)
            sink.flush()

    host = Host(send)
    for line in source:
        msg = json.loads(line)
        if msg.get('name') in ('connect', 'disconnect', 'status', 'book'):      # in order, and quick
            send(host.handle(msg))
        else:
            threading.Thread(target=lambda m=msg: send(host.handle(m)), daemon=True).start()
    host.disconnect()


def main():
    with open(int(os.environ['WAVEOD_IN']), encoding='utf-8') as source, \
            open(int(os.environ['WAVEOD_OUT']), 'w', encoding='utf-8') as sink:
        serve(source, sink)
