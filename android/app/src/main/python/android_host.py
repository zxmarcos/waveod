"""What the Android app's Python runs: the phone side of the connection (studio/waveod_studio/mobile/host.py, shared
with iOS), and the server scan that iOS does in Swift. Tested on a computer: studio/tests/test_android_host.py."""
import ipaddress
import json
import socket
import ssl
import threading
from concurrent.futures import ThreadPoolExecutor

from waveod_studio.mobile import host

_host = None
_lock = threading.Lock()


def start(events):
    """`events.event(json)` is what the page hears of: state, link and the pairing code"""
    global _host
    with _lock:
        if _host is None:
            _host = host.Host(lambda obj: events.event(json.dumps(obj, ensure_ascii=False)), platform='android')


def handle(line):
    """one {id, name, args} in, its reply out, both as JSON"""
    return json.dumps(_host.handle(json.loads(line)), ensure_ascii=False)


def answers(address, port, secure, timeout=2.0):
    """whether something answers there, with TLS unless the user turned it off. Nothing is sent. The certificate is
    self-signed, so it is not checked here: pairing pins its fingerprint"""
    try:
        with socket.create_connection((address, port), timeout=timeout) as raw:
            if not secure:
                return True
            context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
            context.check_hostname = False
            context.verify_mode = ssl.CERT_NONE
            with context.wrap_socket(raw):
                return True
    except (OSError, ValueError):
        return False


def neighbours(own):
    """the 254 addresses around `own`; none unless it is a private one, so nothing outside the local network is
    ever tried"""
    try:
        address = ipaddress.IPv4Address(own)
    except ValueError:
        return []
    if not address.is_private or address.is_loopback or address.is_link_local:
        return []
    base = own.rsplit('.', 1)[0]
    return ['%s.%d' % (base, n) for n in range(1, 255)]


def scan(own, port, secure, typed=None):
    """JSON list of the addresses that answer: the typed one, or those around this device's address `own`"""
    port = int(port)
    if not 0 < port < 65536:
        raise ValueError('bad port')
    if typed:
        return json.dumps([typed] if answers(typed, port, secure) else [])
    targets = neighbours(own or '')
    with ThreadPoolExecutor(48) as pool:
        up = pool.map(lambda a: answers(a, port, secure), targets)
        return json.dumps([a for a, yes in zip(targets, up) if yes])
