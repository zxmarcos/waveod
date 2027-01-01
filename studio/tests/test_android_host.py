"""The Android app's Python (android/app/src/main/python/android_host.py): the server scan against listeners on this
computer, and the shared host answering as an Android device. No pedal, no phone.

    python tests/test_android_host.py
"""
import json
import os
import socket
import sys
import threading

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, '..'), os.path.join(HERE, '..', '..', 'android', 'app', 'src', 'main', 'python')]

import android_host                                         # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def listener():
    """a plain TCP listener that keeps what it is sent; returns (port, the bytes received, the socket)"""
    server = socket.create_server(('127.0.0.1', 0))
    got = []

    def serve():
        while True:
            try:
                conn, _ = server.accept()
            except OSError:
                return
            conn.settimeout(1)
            try:
                got.append(conn.recv(100))
            except OSError:
                pass
            conn.close()

    threading.Thread(target=serve, daemon=True).start()
    return server.getsockname()[1], got, server


port, got, server = listener()
check(android_host.answers('127.0.0.1', port, False), 'a server with TLS off answers a plain scan')
check(not android_host.answers('127.0.0.1', port, True), 'and is not taken for one with TLS')
check(all(not b or b[0] == 0x16 for b in got), 'the scan sends nothing but a TLS hello')
server.close()
check(not android_host.answers('127.0.0.1', port, False, timeout=0.5), 'nothing there: no answer')
check(json.loads(android_host.scan('', port, False, typed='127.0.0.1')) == [], 'a typed address that does not answer')

near = android_host.neighbours('192.168.1.7')
check(len(near) == 254 and near[0] == '192.168.1.1' and near[-1] == '192.168.1.254', 'the 254 around the address')
check([android_host.neighbours(a) for a in ('8.8.8.8', '127.0.0.1', '169.254.3.4', '', 'x')] == [[]] * 5,
      'nothing outside a private network is scanned')
try:
    android_host.scan('192.168.1.7', 0, True)
    check(False, 'port 0 refused')
except ValueError:
    check(True, 'port 0 refused')


class Events:
    def __init__(self):
        self.seen = []

    def event(self, text):
        self.seen.append(json.loads(text))


android_host.start(Events())


def ask(name, *args):
    return json.loads(android_host.handle(json.dumps(dict(id=1, name=name, args=list(args)))))


status = ask('status')
check(status['ok'] and status['result']['saved'] is None, 'status with nothing paired')
check(android_host._host.platform == 'android', 'it pairs as an Android device')
check(ask('presets')['ok'] is False, 'a call with no computer is refused, not lost')
check(ask('rm')['code'] == 'remote.not_allowed', 'a name it does not know is refused')

sys.exit(1 if failed else 0)
