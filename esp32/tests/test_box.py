"""The box against waveod Studio's own code: its remote client pairs and calls over TCP, and every answer is compared
with what Studio's protocol code reads from an identical virtual pedal. No hardware, nothing written to disk.

    python esp32/tests/test_box.py BOX_HOST FIRMWARE
"""
import hashlib
import json
import os
import struct
import subprocess
import sys
import threading
import time
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'studio'))

from waveod_studio import protocol as P                     # noqa: E402
from waveod_studio.api.layouts import check_layout          # noqa: E402
from waveod_studio.remote import client, policy, wire       # noqa: E402

BOX, FIRMWARE = None, None


class Wire:
    """protocol.Pedal's transport: a virtual pedal in a child process"""
    name = 'virtual'

    def __init__(self):
        self.p = subprocess.Popen([BOX, FIRMWARE, '--wire'], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def send(self, data):
        self.p.stdin.write(b'S' + struct.pack('<H', len(data)) + bytes(data))

    def receive(self):
        self.p.stdin.write(b'R')
        self.p.stdin.flush()
        n, = struct.unpack('<H', self.p.stdout.read(2))
        return [self.p.stdout.read(struct.unpack('<H', self.p.stdout.read(2))[0]) for _ in range(n)]

    def close(self):
        self.p.stdin.close()
        self.p.wait(10)
        self.p.stdout.close()


class Box:
    def __init__(self):
        self.p = subprocess.Popen([BOX, FIRMWARE], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self.port, self.web = map(int, self.p.stdout.readline().split()[1:3])

    def say(self, line):
        self.p.stdin.write(line + '\n')
        self.p.stdin.flush()
        return self.p.stdout.readline().strip()

    def answer(self, what):
        for _ in range(200):
            r = self.say(what)
            if r != 'waiting':
                return r
            time.sleep(0.02)
        raise AssertionError('no code to answer')

    def close(self):
        self.p.stdin.write('quit\n')
        self.p.stdin.close()
        self.p.wait(10)
        self.p.stdout.close()


def pair(box, what='allow'):
    """(credentials or the RemoteError, the code the device showed, what the box showed)"""
    box.say('open')
    seen, out = [], []

    def go():
        try:
            out.append(client.pair('127.0.0.1', box.port, dict(name='test phone', platform='ios'), seen.append,
                                   timeout=10, secure=False))
        except client.RemoteError as e:
            out.append(e)
    t = threading.Thread(target=go)
    t.start()
    shown = box.answer(what)
    t.join(10)
    return out[0], seen[0], shown


def near(a, b, at='$'):
    """equal, floats as the float32 they came from"""
    if isinstance(a, float) or isinstance(b, float):
        if struct.pack('<f', a) != struct.pack('<f', b) and abs(a - b) > 1e-6 * max(1, abs(b)):
            raise AssertionError('%s: %r != %r' % (at, a, b))
    elif isinstance(b, dict):
        if not isinstance(a, dict) or set(a) != set(b):
            raise AssertionError('%s: keys %r != %r' % (at, sorted(a or {}), sorted(b)))
        for k in b:
            near(a[k], b[k], at + '.' + str(k))
    elif isinstance(b, (list, tuple)):
        if not isinstance(a, list) or len(a) != len(b):
            raise AssertionError('%s: %r != %r' % (at, a, b))
        for i, (x, y) in enumerate(zip(a, b)):
            near(x, y, '%s[%d]' % (at, i))
    elif a != b:
        raise AssertionError('%s: %r != %r' % (at, a, b))


class Contract(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.box = Box()
        cls.creds, cls.code, cls.shown = pair(cls.box)
        cls.api = client.RemoteApi(cls.creds, app='test', on_event=lambda *a: cls.events.append(a))
        cls.events = []
        cls.api.start()
        assert cls.api.wait(10)
        cls.wire = Wire()
        cls.pedal = P.Pedal(transport=cls.wire, timeout=5)

    @classmethod
    def tearDownClass(cls):
        cls.api.close()
        cls.box.close()
        cls.wire.close()

    def ok(self, name, *args):
        r = self.api.call(name, list(args), timeout=10)
        self.assertTrue(r['ok'], (name, args, r))
        return r['result']

    def no(self, code, name, *args):
        r = self.api.call(name, list(args), timeout=10)
        self.assertEqual((r['ok'], r.get('code')), (False, code), (name, args, r))
        return r['message']

    def level(self, level):
        self.assertEqual(self.box.say('level %s %s' % (self.creds['device_id'], level)), 'ok')

    def test_1_pairing(self):
        self.assertEqual(self.shown, '%s test phone' % self.code)
        devices = json.loads(self.box.say('devices'))
        self.assertEqual([(d['name'], d['level']) for d in devices], [('test phone', 'play')])
        self.assertNotIn('token_sha256', devices[0])

    def test_2_hello(self):
        w = self.api.welcome
        self.assertEqual((w['contract'], w['level']), (1, 'play'))
        self.assertEqual(w['operations'], sorted(w['operations']))
        self.assertLessEqual(set(w['operations']), policy.PLAY)
        self.assertEqual(w['state']['pedal']['phase'], 'connected')
        self.assertEqual(w['service']['id'], self.creds['id'])

    def test_3_reads_match_studio(self):
        rig = self.pedal.rig()
        near(self.ok('rig'), rig)
        block = rig['blocks'][0]
        near(self.ok('block', block['slot']), self.pedal.block(block['slot']))
        for menu in sorted({b['menu'] for b in rig['blocks']}):
            near(self.ok('catalog', menu), self.pedal.catalog(menu))
        near(self.ok('presets'), self.pedal.presets())
        near(self.ok('settings'), self.pedal.settings())
        near(self.ok('drums'), self.pedal.drums())
        status = self.ok('status')
        self.assertEqual((status['phase'], status['version']), ('connected', self.pedal.info()['version']))
        m = self.ok('meters')
        self.assertEqual(set(m), set(self.pedal.meters()))

    def test_4_levels(self):
        for name, args in (('set_settings', [dict(tempo=100)]), ('move', [1, 2]), ('edit', [P.EDIT_SAVE]),
                           ('edit', [11.5]), ('edit', []), ('erase', [1]), ('update_firmware', ['x']),
                           ('_call', []), ('get', [0])):
            self.no('remote.not_allowed', name, *args)
        self.level('edit')
        self.assertEqual(self.ok('set_settings', dict(tempo=133))['tempo']['value'], 133)
        for bad in (dict(usb_mode=1), dict(nope=1), dict(eq={'-59': 1}), dict(eq={'31': 1})):
            self.assertFalse(self.api.call('set_settings', [bad])['ok'], bad)
        self.level('play')

    def test_5_changes(self):
        self.ok('load', 7)
        self.assertEqual(self.ok('rig')['index'], 7)
        state = self.ok('live_state')
        self.assertEqual(state['preset']['index'], 7)
        first = state['blocks'][0]
        self.ok('run_action', dict(type='block', position=1))
        self.assertEqual(self.ok('live_state')['blocks'][0]['on'], not first['on'])
        self.ok('run_action', dict(type='preset_step', by=1))
        self.assertEqual(self.ok('live_state')['preset']['index'], 8)
        self.ok('run_action', dict(type='preset', index=3))
        self.ok('run_action', dict(type='volume', value=42))
        self.assertEqual(self.ok('live_state')['volume'], 42)
        self.ok('run_action', dict(type='bpm', value=99))
        self.ok('run_action', dict(type='footswitch', keys=['B']))
        self.assertEqual(self.ok('live_state')['preset']['label'], '01B')
        for bad in (dict(type='volume', value=101), dict(type='footswitch', keys=['MENU']),
                    dict(type='midi_cc', cc=0, value=1), dict(type='preset', index=1.5), dict(type='nope'), 4):
            self.no('py.action_bad', 'run_action', bad)
        self.no('py.action_no_block', 'run_action', dict(type='block', block='NOTHING'))

    def test_6_layouts(self):
        rows = self.ok('layouts')['layouts']
        self.assertEqual([r['id'] for r in rows], ['presets', 'stomp', 'scenes'])
        for d in (dict(id='mine', name='Gig é', columns=3, buttons=[
                      dict(id='a', label='One', colour=2, action=dict(type='preset', index=1)),
                      dict(id='b', action=dict(type='footswitch', keys=['A', 'B'], long=True)),
                      dict(id='c', action=dict(type='parameter', block='X', k=1)),
                      dict(id='d', action=dict(type='midi_cc', cc=5, value=1, value2=2, channel=3))]),
                  dict(id='stomp', options=dict(hidden=['OD'], ctrl=True, style=dict(OD=dict(label='Drive')))),
                  dict(id='presets', options=dict(setlist=[3, 1, 2]))):
            self.assertEqual(self.ok('layout_save', d), check_layout(d))
        rows = self.ok('layouts')['layouts']
        self.assertEqual([r['id'] for r in rows], ['presets', 'stomp', 'scenes', 'mine'])
        self.ok('layout_delete', 'mine')
        self.ok('layout_delete', 'stomp')
        rows = self.ok('layouts')['layouts']
        self.assertEqual((len(rows), rows[1]['options']), (3, {}))
        for bad in (dict(id='a b'), dict(id='x', kind='stomp'), dict(id='x', columns=9),
                    dict(id='x', buttons=[dict(id='a', action=dict(type='tap'))] * 2)):
            self.no('py.action_bad', 'layout_save', bad)

    def test_8_full_of_layouts(self):
        """as many as there can be, as large as they get: all are still there afterwards"""
        buttons = [dict(id='b%d' % i, label='Button %d' % i, action=dict(type='preset', index=i)) for i in range(48)]
        for i in range(29):
            self.ok('layout_save', dict(id='own%d' % i, buttons=buttons))
        self.no('py.layouts_full', 'layout_save', dict(id='more'))
        rows = self.ok('layouts')['layouts']
        self.assertEqual(len(rows), 32)
        self.assertEqual(len(rows[-1]['buttons']), 48)
        for i in range(29):
            self.ok('layout_delete', 'own%d' % i)

    def test_7_events(self):
        del self.events[:]
        self.api.subscribe(['state', 'meters', 'layouts'])
        time.sleep(0.3)
        self.ok('load', 11)
        self.ok('layout_save', dict(id='z'))
        for _ in range(100):
            kinds = {e[0] for e in self.events}
            states = [e[1] for e in self.events if e[0] == 'state']
            if kinds >= {'state', 'meters', 'layouts'} and states[-1]['preset']['index'] == 11:
                break
            time.sleep(0.05)
        self.assertEqual(states[-1]['preset']['index'], 11, kinds)
        self.assertLessEqual({'meters', 'layouts'}, kinds)
        self.api.subscribe([])
        self.ok('layout_delete', 'z')


class Refusals(unittest.TestCase):
    """each in its own box: failures count against the address"""

    def setUp(self):
        self.box = Box()
        self.addCleanup(self.box.close)

    def test_pairing_closed(self):
        with self.assertRaises(client.RemoteError) as c:
            client.pair('127.0.0.1', self.box.port, {}, lambda code: None, timeout=5, secure=False)
        self.assertEqual(c.exception.code, 'remote.pair_closed')

    def test_denied_and_one_try(self):
        got, _, _ = pair(self.box, 'deny')
        self.assertEqual(got.code, 'remote.pair_refused')
        with self.assertRaises(client.RemoteError) as c:
            client.pair('127.0.0.1', self.box.port, {}, lambda code: None, timeout=5, secure=False)
        self.assertEqual(c.exception.code, 'remote.pair_closed')

    def test_wrong_token_and_removed(self):
        creds, _, _ = pair(self.box)
        states = []
        api = client.RemoteApi(dict(creds, token='0' * 64), on_link=lambda *a: states.append(a))
        api.start()
        self.addCleanup(api.close)
        for _ in range(100):
            if api.state == 'stopped':
                break
            time.sleep(0.02)
        self.assertEqual(states[-1][:2], ('stopped', 'remote.auth'))
        good = client.RemoteApi(creds, on_link=lambda *a: states.append(a))
        good.start()
        self.addCleanup(good.close)
        self.assertTrue(good.wait(10))
        self.assertEqual(self.box.say('remove ' + creds['device_id']), 'ok')
        for _ in range(100):
            if good.state == 'stopped':
                break
            time.sleep(0.02)
        self.assertEqual(good.state, 'stopped')

    def test_garbage_closes(self):
        import socket
        for line in (b'nonsense\n', b'[1]\n', b'{"id":1,"name":"load","args":[1]}\n', b'x' * 40000):
            s = socket.create_connection(('127.0.0.1', self.box.port), timeout=5)
            try:
                s.sendall(line)
                self.assertEqual(s.recv(100), b'', line[:40])
            except ConnectionResetError:
                pass
            finally:
                s.close()

    def test_pair_code_vector(self):
        self.assertEqual(wire.pair_code(b'\1' * 32, b'\2' * 32, b'\3' * 32), '652415')


if __name__ == '__main__':
    BOX, FIRMWARE = sys.argv[1], sys.argv[2]
    if not os.path.exists(FIRMWARE):
        print('skipped: no firmware file')
        sys.exit(77)
    unittest.main(argv=sys.argv[:1])
