"""The box's browser side, against the box built for a computer (plain HTTP here; TLS is the board's). No hardware.

    python esp32/tests/test_web.py BOX_HOST FIRMWARE
"""
import base64
import hashlib
import http.client
import json
import os
import socket
import struct
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_box                                                 # noqa: E402


class Socket:
    """a browser's WebSocket, as little of it as the test needs"""

    def __init__(self, port, cookie, origin=None, host=None):
        host = host or '127.0.0.1:%d' % port
        self.s = socket.create_connection(('127.0.0.1', port), timeout=10)
        key = base64.b64encode(os.urandom(16)).decode()
        self.s.sendall(('GET /api HTTP/1.1\r\nHost: %s\r\nOrigin: %s\r\nUpgrade: websocket\r\n'
                        'Connection: Upgrade\r\nSec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n%s\r\n'
                        % (host, origin or 'http://' + host, key,
                           'Cookie: %s\r\n' % cookie if cookie else '')).encode())
        self.buf = b''
        while b'\r\n\r\n' not in self.buf:
            self.buf += self._more()
        head, self.buf = self.buf.split(b'\r\n\r\n', 1)
        self.status = int(head.split()[1])
        if self.status == 101:
            want = base64.b64encode(hashlib.sha1((key + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').encode()).digest())
            assert b'Sec-WebSocket-Accept: ' + want in head, head
        self.id = 0

    def _more(self):
        chunk = self.s.recv(65536)
        if not chunk:
            raise EOFError
        return chunk

    def _need(self, n):
        while len(self.buf) < n:
            self.buf += self._more()
        out, self.buf = self.buf[:n], self.buf[n:]
        return out

    def send(self, data, opcode=1, fin=True, masked=True):
        head = bytes([(0x80 if fin else 0) | opcode])
        bit = 0x80 if masked else 0
        head += bytes([bit | len(data)]) if len(data) < 126 else bytes([bit | 126]) + struct.pack('>H', len(data))
        mask = os.urandom(4) if masked else b''
        self.s.sendall(head + mask + (bytes(b ^ mask[i % 4] for i, b in enumerate(data)) if masked else data))

    def read(self):
        a, b = self._need(2)
        n = b & 127
        if n == 126:
            n = struct.unpack('>H', self._need(2))[0]
        elif n == 127:
            n = struct.unpack('>Q', self._need(8))[0]
        return a & 15, self._need(n)

    def call(self, name, *args, pieces=1):
        self.id += 1
        data = json.dumps(dict(id=self.id, name=name, args=list(args))).encode()
        if pieces == 1:
            self.send(data)
        else:
            self.send(data[:7], fin=False)
            self.send(data[7:], opcode=0)
        while True:
            opcode, payload = self.read()
            if opcode == 1:
                m = json.loads(payload)
                if m.get('id') == self.id:
                    return m

    def closed(self):
        try:
            while True:
                if self.read()[0] == 8:
                    return True
        except (EOFError, OSError):
            return True


def request(port, method, path, body=None, headers=None, host=None):
    c = http.client.HTTPConnection('127.0.0.1', port, timeout=20)
    c.putrequest(method, path, skip_host=True)
    c.putheader('Host', host or '127.0.0.1:%d' % port)
    for k, v in (headers or {}).items():
        c.putheader(k, v)
    if body is not None:
        c.putheader('Content-Length', str(len(body)))
    c.endheaders(body)
    r = c.getresponse()
    out = r.status, dict((k.lower(), v) for k, v in r.getheaders()), r.read()
    c.close()
    return out


def post_pair(box, code, name='Test browser', origin=None):
    body = json.dumps(dict(code=code, name=name)).encode()
    return request(box.web, 'POST', '/pair', body, {'Origin': origin or 'http://127.0.0.1:%d' % box.web})


def main(box_host, firmware):
    if not os.path.exists(firmware):
        print('skipped: no firmware file')
        return 77
    test_box.BOX, test_box.FIRMWARE = box_host, firmware
    box = test_box.Box()
    try:
        status, headers, page = request(box.web, 'GET', '/')
        assert status == 200 and b'<title>waveod box</title>' in page and 'content-security-policy' in headers
        texts = json.loads(request(box.web, 'GET', '/strings')[2])
        assert texts['web_pair'] == 'PAIR' and texts['save'] == 'SAVE', texts
        assert texts['build'] == '0.1.0 (test0000)', texts
        assert request(box.web, 'GET', '/nothing')[0] == 404
        assert request(box.web, 'GET', '/', host='attacker.example')[0] == 403     # a name resolving here
        assert Socket(box.web, None).status == 401
        assert Socket(box.web, 'wv_box=%s.%s' % ('0' * 16, '0' * 64)).status == 401

        assert post_pair(box, '000000')[0] == 403                                   # no window open
        box.say('open')
        code = box.say('code')
        wrong = '%06d' % ((int(code) + 1) % 1000000)
        assert post_pair(box, code, origin='http://attacker.example')[0] == 403
        assert post_pair(box, wrong)[0] == 403

        # refused at the box
        got = {}
        t = threading.Thread(target=lambda: got.update(r=post_pair(box, code)))
        t.start()
        for _ in range(100):
            time.sleep(0.05)
            if box.say('deny') != 'waiting':
                break
        t.join(10)
        assert got['r'][0] == 403, got

        # allowed at the box
        box.say('open')
        code = box.say('code')
        t = threading.Thread(target=lambda: got.update(r=post_pair(box, code)))
        t.start()
        for _ in range(100):
            time.sleep(0.05)
            answer = box.say('allow')
            if answer != 'waiting':
                break
        t.join(10)
        status, headers, _ = got['r']
        assert status == 200 and 'Test browser' in answer, (got, answer)
        set_cookie = headers['set-cookie']
        assert 'HttpOnly' in set_cookie and 'SameSite=Strict' in set_cookie, set_cookie
        cookie = set_cookie.split(';')[0]

        assert Socket(box.web, cookie, origin='http://attacker.example').status == 403
        ws = Socket(box.web, cookie)
        assert ws.status == 101
        welcome = ws.call('remote.hello', dict(contract=1, app='web'))
        assert welcome['ok'] and welcome['result']['level'] == 'play', welcome
        assert ws.call('presets', pieces=2)['result'][0]['name']
        assert ws.call('set_settings', {})['code'] == 'remote.not_allowed'
        assert ws.call('edit', 11, 0)['code'] == 'remote.not_allowed'
        slot = welcome['result']['state']['blocks'][0]['slot']
        params = ws.call('block', slot)['result']
        assert ws.call('edit', 0, slot, params[0]['k'], 0, params[0]['max'])['ok']
        assert ws.call('block', slot)['result'][0]['value'] == params[0]['max']
        ws.send(b'hello', opcode=9)
        while True:
            opcode, payload = ws.read()
            if opcode == 10:
                assert payload == b'hello'
                break
        ws.send(b'{}', masked=False)                                                # not from a browser
        assert ws.closed()

        status, headers, _ = request(box.web, 'POST', '/forget', b'', {'Origin': 'http://127.0.0.1:%d' % box.web})
        assert status == 200 and 'Max-Age=0' in headers['set-cookie']

        # the setup page: nothing of it until the box's hotspot is open, then only for its own address and origin
        own = {'Origin': 'http://127.0.0.1:%d' % box.web}

        def do(name, origin=own):
            return request(box.web, 'POST', '/setup/do', json.dumps(dict(name=name, args=[])).encode(), origin)[0]
        assert request(box.web, 'GET', '/setup')[0] == 404
        assert request(box.web, 'GET', '/setup/state')[0] == 404
        assert do('pair_open') == 404
        box.say('setup 1')
        assert request(box.web, 'GET', '/setup')[2] == b'<title>setup</title>'
        assert json.loads(request(box.web, 'GET', '/setup/state')[2]) == dict(asked='none')
        assert request(box.web, 'GET', '/setup/state', host='attacker.example')[0] == 403
        assert do('pair_open', {'Origin': 'http://attacker.example'}) == 403
        assert do('pair_open', {}) == 403
        assert do('on') == 400                                                      # not one the page may ask
        assert do('pair_open') == 200
        assert json.loads(request(box.web, 'GET', '/setup/state')[2]) == dict(asked='pair_open')
        box.say('setup 0')
        assert request(box.web, 'GET', '/setup')[0] == 404

        # the box password: chosen on the hotspot, then good from the home network, for the pedal and the settings
        def post(path, body, cookie=None, origin=own):
            headers = dict(origin, Cookie=cookie) if cookie else origin
            status, headers_back, _ = request(box.web, 'POST', path, json.dumps(body).encode(), headers)
            return status, (headers_back.get('set-cookie') or '').split(';')[0]

        def who(cookie=None):
            said = json.loads(request(box.web, 'GET', '/login', headers={'Cookie': cookie} if cookie else {})[2])
            assert isinstance(said.pop('pairing'), bool), said
            return said

        def choose(password, cookie=None):
            return post('/setup/do', dict(name='password', args=[password]), cookie)[0]

        assert who() == dict(password=False, admin=False)
        assert post('/login', dict(password='anything1'))[0] == 403               # none set
        assert choose('correct horse') == 404                                     # not from the home network
        box.say('setup 1')
        assert choose('short') == 400
        assert choose('correct horse') == 200
        box.say('setup 0')
        assert who() == dict(password=True, admin=False)
        assert post('/login', dict(password='wrong horse'))[0] == 403
        assert post('/login', dict(password='correct horse'), origin={'Origin': 'http://attacker.example'})[0] == 403
        status, cookie = post('/login', dict(password='correct horse', name='Laptop'))
        assert status == 200 and cookie.startswith('wv_box='), (status, cookie)
        assert who(cookie) == dict(password=True, admin=True)
        assert request(box.web, 'GET', '/setup', headers={'Cookie': cookie})[2] == b'<title>setup</title>'
        assert request(box.web, 'GET', '/setup')[0] == 404
        assert post('/setup/do', dict(name='pair_open', args=[]), cookie)[0] == 200
        assert post('/setup/do', dict(name='pair_open', args=[]), cookie, {'Origin': 'http://attacker.example'})[0] == 403
        ws = Socket(box.web, cookie)
        assert ws.status == 101
        assert ws.call('remote.hello', dict(contract=1, app='web'))['result']['level'] == 'edit'
        status, other = post('/login', dict(password='correct horse', name='Phone'))
        assert status == 200 and who(other)['admin']
        assert choose('battery staple', cookie) == 200                            # signs the others out
        assert who(cookie)['admin'] and not who(other)['admin']
        assert post('/login', dict(password='correct horse'))[0] == 403
        for _ in range(5):
            post('/login', dict(password='wrong horse'))
        assert post('/login', dict(password='battery staple'))[0] == 429

        # new firmware: only while the box says so, from its own page, with its code
        def upload(code, image, origin=own):
            headers = dict(origin, **{'X-Code': code})
            try:
                return request(box.web, 'POST', '/update', image, headers)[0]
            except (ConnectionError, http.client.HTTPException):
                return 0                                        # refused before the whole of it was read
        image = bytes(range(256)) * 700                         # far more than any other request may carry
        assert upload('000000', image) in (0, 403)              # no window
        assert request(box.web, 'GET', '/update')[0] == 404
        code = box.say('update')
        assert request(box.web, 'GET', '/update')[2] == b'<title>update</title>'
        assert upload(code, b'abc', {'Origin': 'http://attacker.example'}) == 403
        assert upload('%06d' % ((int(code) + 1) % 1000000), b'abc') == 403
        assert upload(code, b'X' * 100) == 400                  # the board will not have it
        assert upload(code, image) == 200
        assert box.say('updated') == '1 1 %d' % sum(image)
        assert upload(code, image) in (0, 403)                  # installed: the window is closed
        code = box.say('update')
        for _ in range(3):
            assert upload('%06d' % ((int(code) + 1) % 1000000), b'abc') == 403
        assert upload(code, b'abc') == 403
        assert box.say('updated') == '1 1 %d' % sum(image)

        # three wrong codes close the window, even to the right one
        box.say('open')
        code = box.say('code')
        wrong = '%06d' % ((int(code) + 1) % 1000000)
        for _ in range(3):
            assert post_pair(box, wrong)[0] == 403
        assert post_pair(box, code)[0] == 403
    finally:
        box.close()
    print('browser side: ok')
    return 0


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
