# Author: Matt Lalumiere
"""The phone's Python (waveod_studio/mobile/host.py) against the remote service, with a stand-in for the API: pairing,
the state, calls, and what the page may not reach. No pedal, and a plain connection, so no `cryptography`. python tests/test_mobile.py"""
import os
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
from waveod_studio.remote import host as computer                      # noqa: E402
from waveod_studio.mobile import host as phone                         # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def until(cond, seconds=8.0):
    end = time.monotonic() + seconds
    while time.monotonic() < end and not cond():
        time.sleep(0.02)
    return bool(cond())


class FakeApi:
    def __init__(self):
        self.calls, self.gen = [], 1
        self._updating, self._progress = False, None

    def live_state(self):
        return dict(pedal=dict(phase='connected'), gen=self.gen)

    def status(self):
        return dict(phase='connected')

    def load(self, index):
        self.calls.append(('load', index))
        self.gen += 1


def main():
    with tempfile.TemporaryDirectory() as folder:
        api = FakeApi()
        serving = computer.Host(api, folder=folder, announce=False)
        serving.store.update(lambda d: d.update(enabled=True, port=0, secure=False))
        check(serving.start(), 'served (%s)' % serving.error)
        sent = []
        app = phone.Host(sent.append)
        serving.pair_start()
        out = {}
        t = threading.Thread(target=lambda: out.update(r=app.handle(
            dict(id=1, name='pair', args=['127.0.0.1', serving.server.port, serving.server.secure, 'Test']))))
        t.start()
        until(lambda: serving.pair_state()['code'])
        until(lambda: any(m.get('event') == 'code' for m in sent))
        code = [m['data'] for m in sent if m.get('event') == 'code']
        check(code == [serving.pair_state()['code']], 'both show the same six digits')
        serving.pair_answer(True, serving.pair_state()['code'])
        t.join(10)
        creds = out['r'].get('result')
        check(out['r']['ok'] and creds['token'], 'paired')

        app.handle(dict(id=2, name='connect', args=[creds]))
        check(until(lambda: app.link['state'] == 'connected' and app.state), 'connected, with a state')
        status = app.handle(dict(id=3, name='status'))['result']
        check('token' not in str(status), 'status gives no token')
        check(app.handle(dict(id=4, name='load', args=[5])) == dict(id=4, ok=True, result=None), 'a preset is loaded')
        check(api.calls == [('load', 5)], 'on the computer')
        check(until(lambda: app.state and app.state['gen'] == api.gen), 'the state follows')
        check(not app.handle(dict(id=5, name='erase', args=[1]))['ok'], 'erase is not the page\'s')
        r = app.handle(dict(id=8, name='call', args=['status', []]))
        check(r['ok'] and r['result']['phase'] == 'connected', 'Studio\'s page calls through')
        check(app.handle(dict(id=9, name='call', args=['erase', [1]]))['code'] == 'remote.not_allowed',
              'the service still refuses erase')
        # files, for a device with full access (over TLS only, so here the level is checked, not the transfer)
        sent_up = []

        class Full:
            def upload(self, name, data):
                sent_up.append((name, data))
                return 'h1'

            def call(self, op, args, timeout=30.0, files=()):
                self.last = (op, args, timeout, list(files))
                made = [dict(file='h2', name='all.wvbak', size=3)] if op == 'backup' else None
                return dict(id=1, ok=True, result=None, **(dict(files=made) if made else {}))

            def download(self, handle):
                return b'abc'

            def close(self):
                pass

        real, app.api = app.api, Full()
        picked = os.path.join(folder, 'My sound.wvp')
        with open(picked, 'wb') as f:
            f.write(b'xyz')
        app.handle(dict(id=10, name='call_files', args=['pick_preset', [], [picked]]))
        check(sent_up == [('My sound.wvp', b'xyz')] and app.api.last[3] == ['h1'], 'a picked file is uploaded')
        r = app.handle(dict(id=11, name='call', args=['backup', []]))
        check('files' not in r and open(r['saved'][0], 'rb').read() == b'abc', 'a saved file comes back to the device')
        check(app.api.last[2] == 900.0, 'with the long timeout')
        app.api, app.busy = real, 1
        app.handle(dict(id=12, name='connect', args=[creds]))
        check(app.api is real, 'a reconnect leaves a long call its connection')
        app.busy = 0
        app.handle(dict(id=6, name='disconnect'))
        check(not app.handle(dict(id=7, name='load', args=[1]))['ok'], 'nothing runs once disconnected')
        serving.stop()


main()
sys.exit(1 if failed else 0)
