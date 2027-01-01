"""The remote service over real TLS on this computer (specs/010-remote-service), with a stand-in for the API: off means
no socket, pairing, authentication, the allow list, events, limits. No pedal. Needs `cryptography`.
python tests/test_remote_server.py"""
import hashlib
import os
import secrets
import socket
import sys
import tempfile
import threading
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
try:
    import cryptography                                                     # noqa: F401
except ImportError:
    print('skipped: the remote service needs the cryptography package')
    sys.exit(0)
from waveod_studio.remote import client, discovery, files, host, pairing, server, wire    # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def until(cond, seconds=5.0):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if cond():
            return True
        time.sleep(0.02)
    return bool(cond())


class FakeApi:
    def __init__(self):
        self.calls, self.gen = [], 1
        self._updating, self._progress = False, None
        self.slow = threading.Event()
        self.slow.set()

    def live_state(self):
        return dict(pedal=dict(phase='connected'), gen=self.gen)

    def status(self):
        return dict(phase='connected')

    def meters(self):
        return dict(in_peak=0.5)

    def load(self, index):
        self.slow.wait(5)
        self.calls.append(('load', index))
        self.gen += 1

    def edit(self, op, a=0, b=0, c=0, value=0.0, text=None):
        self.calls.append(('edit', op, a))
        self.gen += 1
        return dict(result=0, gen=self.gen)

    def set_settings(self, changes):
        self.calls.append(('set_settings', changes))

    def layout_save(self, layout):
        return layout

    def erase(self, index):
        self.calls.append(('erase', index))

    def pick_preset(self):
        device = files.current()                        # what webapp.Api._ask_path does
        path = device.ask(False, 'preset', False) if device else '/the/computer'
        return None if path is None else dict(path=path)

    def import_preset(self, index, path):
        with open(path, 'rb') as f:
            self.calls.append(('import', index, f.read()))

    def backup(self, path=None):
        path = path or files.current().ask(True, 'waveod presets.wvbak', False)
        with open(path, 'wb') as f:
            f.write(b'B' * 1300000)
        return dict(file=os.path.basename(path))

    def firmware_info(self, path):
        return dict(path=path, version='v9', size=os.path.getsize(path))

    def update_firmware(self, path):
        self.calls.append(('firmware', os.path.basename(path)))

    def rig(self):
        raise RuntimeError('boom')

    def _secret(self):
        self.calls.append('private')


def raw(port, *messages, fingerprint=None, wait=1.0):
    """send messages on a new connection; the lines that came back and whether it was closed"""
    sock, _ = client.connect('127.0.0.1', port, fingerprint)
    sock.settimeout(wait)
    got, closed = b'', False
    try:
        for m in messages:
            sock.sendall(m if isinstance(m, bytes) else wire.encode(m))
        while True:
            chunk = sock.recv(65536)
            if not chunk:
                closed = True
                break
            got += chunk
    except socket.timeout:
        pass
    except OSError:
        closed = True
    sock.close()
    return got.decode(), closed


def pair(serving, allow=True, name='Test phone'):
    """(credentials or the error, what each side showed)"""
    serving.pair_start()
    shown, out = {}, {}

    def phone():
        try:
            out['creds'] = client.pair('127.0.0.1', serving.server.port, dict(name=name, platform='test'),
                                       lambda c: shown.update(phone=c), timeout=20)
        except client.RemoteError as e:
            out['error'] = e
    t = threading.Thread(target=phone)
    t.start()
    until(lambda: serving.pair_state()['code'])
    shown['computer'] = serving.pair_state()['code']
    time.sleep(0.05)
    shown['paired_before'] = len(serving.store.devices())
    serving.pair_answer(allow, shown['computer'])
    t.join(10)
    return out.get('creds') or out.get('error'), shown


def plain():
    """TLS turned off at the computer: same pairing and tokens, and neither kind of pairing opens the other"""
    with tempfile.TemporaryDirectory() as folder:
        api = FakeApi()
        h = host.Host(api, folder=folder, announce=False)
        h.store.update(lambda d: d.update(enabled=True, port=0))
        h.change(dict(secure=False))
        try:
            check(h.status()['secure'] is False and h.running and not h.server.secure, 'serves without TLS')
            check(not os.path.exists(os.path.join(folder, 'remote-cert.pem')), 'and makes no certificate for it')
            port = h.server.port
            h.pair_start()
            codes, got = [], {}
            t = threading.Thread(target=lambda: got.update(creds=client.pair(
                '127.0.0.1', port, dict(name='Plain', platform='ios'), codes.append, secure=False)))
            t.start()
            until(lambda: h.pair_state()['code'])
            check(codes and h.pair_state()['code'] == codes[0], 'both show the same code without TLS')
            h.pair_answer(True, codes[0])
            t.join(5)
            creds = got.get('creds') or {}
            check(creds.get('secure') is False and creds.get('fingerprint') == '', 'the credentials say it is plain')
            api_ = client.RemoteApi(creds)
            api_.start()
            check(api_.wait(5) and api_.call('load', [3])['ok'] and ('load', 3) in api.calls, 'and calls work')
            api_.close()
            check(h.status()['devices'][0]['secure'] is False, 'the device is listed as not encrypted')
            did, token = creds['device_id'], creds['token']
            check(h.store.check(did, token, True) is None, 'a token sent in the clear never opens a TLS session')
            rec, secret = h.store.add_device('Safe', 'ios')
            check(h.store.check(rec['id'], secret, False) is None and h.store.check(rec['id'], secret, True),
                  'nor does a TLS pairing work in the clear')
        finally:
            h.close('quit')


def main():
    folder = tempfile.mkdtemp()
    api = FakeApi()
    serving = host.Host(api, folder=folder, announce=False)

    # ------------------------------------------------------------ off by default
    check(not serving.start() and serving.server is None and not serving.error, 'off by default: nothing is served')
    serving.store.update(lambda d: d.update(port=0))
    check(not os.path.exists(os.path.join(folder, 'remote-key.pem')), 'and no key is made')
    serving.store.update(lambda d: d.update(enabled=True))
    check(serving.start() and serving.server.port > 0, 'on: it serves (%s)' % serving.error)
    port = serving.server.port
    if os.name == 'posix':
        modes = {f: os.stat(os.path.join(folder, f)).st_mode & 0o777 for f in ('remote-key.pem', 'remote.json')}
        check(set(modes.values()) == {0o600}, 'key and settings readable by the user only: %s' % modes)

    # ------------------------------------------------------------ pairing
    nc, ns, fp = bytes([2]) * 32, bytes([3]) * 32, bytes([1]) * 32
    check(wire.pair_code(fp, nc, ns) == '652415' and hashlib.sha256(nc).hexdigest()
          == '75877bb41d393b5fb8455ce60ecd8dda001d06316496b14dfa7f895656eeca4a', "the contract's test vector")
    reply, closed = raw(port, dict(id=1, name='remote.pair_begin', args=[dict(commit='00' * 32, device={})]))
    check('remote.pair_closed' in reply and closed, 'no pairing until it is started at the computer')
    creds, shown = pair(serving)
    check(isinstance(creds, dict) and shown['phone'] == shown['computer'] and len(shown['phone']) == 6,
          'both sides show the same six digits')
    check(shown['paired_before'] == 0 and len(serving.store.devices()) == 1, 'paired only after Allow')
    check(creds['token'] not in open(os.path.join(folder, 'remote.json')).read(), 'only the hash of the token is kept')
    refused, _ = pair(serving, allow=False)
    check(getattr(refused, 'code', '') == 'remote.pair_refused' and len(serving.store.devices()) == 1,
          'Refuse pairs nothing')
    serving.pair_start()
    reply, closed = raw(port, dict(id=1, name='remote.pair_begin', args=[dict(commit=hashlib.sha256(nc).hexdigest())]),
                        dict(id=2, name='remote.pair_reveal', args=[dict(nc='11' * 32)]))
    check('pair_refused' in reply and closed and not serving.pair_state()['open'],
          'a reveal that does not match the commitment ends the window')
    serving.server._fails.clear()

    # ------------------------------------------------------------ before authentication
    for what, msg in (('a call', dict(id=1, name='load', args=[1])), ('a ping', dict(id=1, name='remote.ping', args=[])),
                      ('not JSON', b'hello\n'), ('not an object', b'[1]\n'), ('an endless line', b'x' * (wire.MAX_FROM_CLIENT + 10)),
                      ('NaN', b'{"id":NaN}\n')):
        reply, closed = raw(port, msg)
        check(closed and not reply and not api.calls, '%s closes an unauthenticated connection' % what)
    hello = dict(contract=1, device_id=creds['device_id'], token='0' * 64)
    reply, closed = raw(port, dict(id=1, name='remote.hello', args=[hello]))
    check('remote.auth' in reply and closed, 'a wrong token is refused')
    reply, closed = raw(port, dict(id=1, name='remote.hello', args=[dict(hello, contract=99)]))
    check('remote.contract' in reply and closed, 'another contract is told in words')
    for _ in range(server.FAILS):
        serving.server.failed('127.0.0.1')
    try:
        raw(port, dict(id=1, name='remote.hello', args=[hello]))
        limited = False
    except client.RemoteError:
        limited = True
    check(limited, 'repeated failures from one address are not answered')
    serving.server._fails.clear()
    try:
        client.connect('127.0.0.1', port, bytes(32))
        code = ''
    except client.RemoteError as e:
        code = e.code
    check(code == 'remote.identity', 'another certificate is refused before anything is sent')
    check(all(server.is_local(a) for a in ('127.0.0.1', '192.168.1.5', '10.1.2.3', '172.20.0.1', '169.254.1.1', '::1',
                                           'fe80::1%en0', 'fd00::2', '::ffff:192.168.0.9')), 'local addresses')
    check(not any(server.is_local(a) for a in ('8.8.8.8', '172.32.0.1', '100.64.0.1', '2001:4860::1', '::ffff:1.1.1.1',
                                               'nonsense')), 'public addresses are not')

    # ------------------------------------------------------------ a session
    events, links = [], []
    phone = client.RemoteApi(creds, app='test', on_event=lambda n, d: events.append((n, d)),
                             on_link=lambda s, c, m: links.append((s, c)))
    phone.subscribe(['state'])
    phone.start()
    check(phone.wait(5) and phone.welcome['level'] == 'play' and 'load' in phone.welcome['operations']
          and 'erase' not in phone.welcome['operations'], 'connected, told what it may do')
    check(until(lambda: any(n == 'state' for n, _ in events)), 'the state arrives on subscribing')
    n = len(events)
    check(phone.call('load', [5])['ok'] and ('load', 5) in api.calls, 'a call runs')
    check(until(lambda: len(events) > n and events[-1][1]['gen'] == api.gen), 'and the new state is pushed')
    api.gen += 1
    check(until(lambda: events[-1][1]['gen'] == api.gen, 2), 'a change made at the pedal too')
    r = phone.call('rig')
    check(not r['ok'] and r['code'] == 'error' and r['message'] == 'boom', "an operation's error comes back")

    api.calls.clear()
    for name, args in (('erase', [1]), ('_secret', []), ('update_firmware', ['/tmp/x']), ('remote_set', [{}]),
                       ('remote_pair_start', []), ('edit', [11, 0]), ('edit', [11.0, 0]), ('edit', [11.5, 0]),
                       ('edit', ['11', 0]), ('edit', []), ('set_settings', [{'standby': 1}]), ('__class__', [])):
        r = phone.call(name, args)
        check(not r['ok'] and r['code'] == 'remote.not_allowed', 'play: %s%s refused' % (name, args))
    check(not api.calls, 'none of them reached the API')

    api.slow.clear()
    got = []
    threads = [threading.Thread(target=lambda i=i: got.append(phone.call('load', [i])['ok'])) for i in (1, 2, 3)]
    for t in threads:
        t.start()
        time.sleep(0.05)
    t0 = time.monotonic()
    check(phone.call('status', timeout=2)['ok'] and time.monotonic() - t0 < 1, 'status does not wait behind a call')
    api.slow.set()
    for t in threads:
        t.join(5)
    check(got == [True] * 3 and [c[1] for c in api.calls] == [1, 2, 3], 'calls run in the order they were made')

    api._updating = True
    check(phone.call('load', [1])['code'] == 'remote.pedal_busy', 'refused while the Studio writes a firmware')
    api._updating = False

    phone.subscribe(['state', 'meters', 'layouts'])
    check(until(lambda: any(n == 'meters' and d == dict(in_peak=0.5) for n, d in events)), 'meters on request')
    check(phone.call('layout_save', [dict(id='x')])['ok'] and until(lambda: ('layouts', {}) in events),
          'a changed layout is announced')

    # ------------------------------------------------------------ levels, handover, removal
    device = serving.store.devices()[0]['id']
    check(serving.status()['devices'][0]['connected'], 'the panel shows it connected')
    links.clear()
    serving.set_level(device, 'edit')
    check(until(lambda: phone.welcome and phone.welcome['level'] == 'edit'), 'a new level reaches it by reconnecting')
    api.calls.clear()
    check(phone.call('edit', [11, 3])['ok'] and phone.call('set_settings', [{'standby': 1, 'eq': {'3': 1.0}}])['ok'],
          'edit: saving and settings')
    for args in ([{'usb_mode': 0}], [{'eq': {'-59': 0}}], [{'eq': {'31': 0}}], [{'eq': [[1, 2]]}], [{'nothing': 1}]):
        check(phone.call('set_settings', args)['code'] == 'remote.not_allowed', 'edit: settings %s refused' % args)
    check(phone.call('erase', [1])['code'] == 'remote.not_allowed', 'edit: deleting still refused')

    serving.stop('handover')
    check(until(lambda: not phone._up.is_set()), 'the service going away is noticed')
    r = phone.call('load', [9])
    check(not r['ok'] and r['code'] == 'remote.unreachable', 'a call meanwhile fails, and is not kept for later')
    serving.store.update(lambda d: d.update(port=port))
    api.calls.clear()
    check(serving.start() and phone.wait(10), 'served again: it comes back by itself (%s)' % serving.error)
    check(not [c for c in api.calls if c[0] == 'load'], 'nothing is repeated')

    links.clear()
    serving.remove(device)
    check(until(lambda: phone.state == 'stopped') and ('stopped', 'remote.auth') in links, 'a removed phone is cut off')
    reply, closed = raw(serving.server.port, dict(id=1, name='remote.hello', args=[dict(
        contract=1, device_id=creds['device_id'], token=creds['token'])]))
    check('remote.auth' in reply and closed, 'and its token is worth nothing')
    phone.close()
    serving.server._fails.clear()

    idle = [client.connect('127.0.0.1', serving.server.port)[0] for _ in range(server.MAX_CONNECTIONS)]
    try:
        client.connect('127.0.0.1', serving.server.port)[0].close()
        over = False
    except client.RemoteError:
        over = True
    check(over, 'no more than %d connections' % server.MAX_CONNECTIONS)
    for s in idle:
        s.close()

    serving.change(dict(enabled=False))
    try:
        socket.create_connection(('127.0.0.1', serving.store.load()['port']), 0.5).close()
        closed = False
    except OSError:
        closed = True
    check(closed and not serving.running, 'turned off: the port is closed')
    check(discovery.txt_record(dict(id='ab', v='1')) == b'\x05id=ab\x03v=1', 'the DNS-SD TXT record')
    plain()
    full()
    print('%d failed' % failed)
    return 1 if failed else 0


def full():
    """the full level: files by upload and download, firmware only after a yes at the computer"""
    folder = tempfile.mkdtemp()
    pairing.Store(folder).update(lambda d: d.update(enabled=True, port=0))
    api = FakeApi()
    serving = host.Host(api, folder=folder, announce=False)
    check(serving.start(), 'served (%s)' % serving.error)
    rec, token = serving.store.add_device('Mine', 'ios')
    creds = dict(host='127.0.0.1', port=serving.server.port, device_id=rec['id'], token=token,
                 fingerprint=serving.window.fingerprint.hex())
    phone = client.RemoteApi(creds)
    phone.start()
    check(phone.wait(5) and phone.welcome['level'] == 'play', 'connected')
    check(phone.call('remote.file_open', ['a', 1])['code'] == 'remote.not_allowed', 'play: no files')
    serving.set_level(rec['id'], 'full')
    check(until(lambda: phone.welcome and phone.welcome['level'] == 'full'), 'granted full at the computer')

    handle = phone.upload('../../My sound.wvp', b'x' * 700000)
    check(phone.call('pick_preset')['result'] is None, 'a dialog with nothing uploaded is a cancelled one')
    got = phone.call('pick_preset', files=[handle])['result']
    check(os.path.basename(got['path']) == 'My sound.wvp' and 'waveod-remote-' in got['path'],
          'the dialog gives the upload, its name kept and its folders dropped')
    check(phone.call('import_preset', [3, got['path']])['ok'] and api.calls[-1] == ('import', 3, b'x' * 700000),
          'imported whole')
    for path in ('/etc/hosts', got['path'] + '/../../x', serving.store.path):
        check(phone.call('import_preset', [3, path])['code'] == 'remote.not_allowed', 'not a file of its own: ' + path)
    check(phone.call('pick_preset', files=['99'])['code'] == 'error', 'an unknown handle')
    r = phone.call('backup')
    check(r['ok'] and r['files'][0]['name'] == 'waveod presets.wvbak', 'a saved file is named in the reply')
    check(phone.download(r['files'][0]['file']) == b'B' * 1300000, 'and downloaded in chunks')

    firmware = phone.upload('fw.bin', b'f' * 100)
    path = phone.call('pick_preset', files=[firmware])['result']['path']
    r = phone.call('update_firmware', [path])
    check(r['code'] == 'remote.no_window' and not [c for c in api.calls if c[0] == 'firmware'],
          'firmware: refused with no window to ask in')
    for answer in (False, True):
        serving.approvals.state()                       # the window reading
        out = []
        t = threading.Thread(target=lambda: out.append(phone.call('update_firmware', [path], 20)))
        t.start()
        check(until(lambda: serving.approvals.state() is not None), 'the computer is asked')
        ask = serving.approvals.state()
        check(ask['device'] == 'Mine' and ask['version'] == 'v9' and ask['size'] == 100, 'with what and who')
        check(not serving.approvals.answer('nonsense', True), 'only the question shown is answered')
        serving.approvals.answer(ask['id'], answer)
        t.join(10)
        wrote = ('firmware', 'fw.bin') in api.calls
        check(out and out[0]['ok'] == answer and wrote == answer,
              'allowed: written' if answer else 'refused: nothing written')

    folder_of_files = os.path.dirname(os.path.dirname(path))
    phone.close()
    check(until(lambda: not os.path.exists(folder_of_files)), 'its files are removed when it goes')
    serving.close('off')

    pairing.Store(folder).update(lambda d: d.update(secure=False))
    plain_rec, _ = serving.store.add_device('Plain', 'ios', secure=False)
    for device in (rec['id'], plain_rec['id']):
        try:
            serving.store.set_level(device, 'full')
            refused = False
        except RuntimeError:
            refused = True
        check(refused, 'no full access without the secure connection')


if __name__ == '__main__':
    sys.exit(main())
