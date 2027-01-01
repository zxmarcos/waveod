# Author: Matt Lalumiere
"""What both ends of the connection share (specs/010-remote-service/contracts/remote-api.md): the contract's numbers,
the pairing code and Channel, one connection (TLS, unless the person at the computer turned that off) carrying a JSON
object per line."""
import hashlib
import json
import select
import socket
import ssl
import threading
import time

CONTRACT, CONTRACT_MIN = 1, 1
PORT = 47815
SERVICE_TYPE = '_waveod._tcp'
MAX_FROM_CLIENT, MAX_FROM_SERVICE = 1 << 20, 4 << 20
MAX_FROM_FULL = 4 << 20       # an authenticated `full` device: file chunks and re-amp audio
IDLE_S, PING_S = 30.0, 10.0
BACKLOG = 16 << 20                  # unsent bytes before a connection that does not read is dropped


def pair_code(fingerprint, nc, ns):
    """the six digits both sides show; the arguments are the 32 raw bytes of each (the fingerprint is empty without
    TLS)"""
    d = hashlib.sha256(b'waveod-pair-1' + fingerprint + nc + ns).digest()
    return '%06d' % (int.from_bytes(d[:8], 'big') % 1000000)


def encode(obj):
    return json.dumps(obj, ensure_ascii=False, separators=(',', ':'), allow_nan=False).encode('utf-8') + b'\n'


def _no_constant(name):
    raise ValueError(name)             # NaN and Infinity are not JSON


class Channel:
    """a connected socket, usually TLS, owned by one thread, which reads and writes (an SSL object must not be used by two
    threads at once). send() and close() may be called from anywhere. on_message and on_close run on the
    channel's thread and must not block."""

    def __init__(self, sock, on_message, on_close, max_in, idle=IDLE_S):
        self.sock, self.max_in, self.idle = sock, max_in, idle
        self._buffered = getattr(sock, 'pending', lambda: 0)       # only TLS holds back what it has read
        self.deadline = None            # close at this time.monotonic() whatever is read (before authentication)
        self._on_message, self._on_close = on_message, on_close
        self._out = bytearray()
        self._lock = threading.Lock()
        self._closing = False
        self._wake_r, self._wake_w = socket.socketpair()
        self._wake_r.setblocking(False)
        self._wake_w.setblocking(False)             # send() never blocks its caller
        self._thread = threading.Thread(target=self._run, daemon=True)

    @property
    def closing(self):
        return self._closing

    def start(self):
        self.sock.setblocking(False)
        self._thread.start()

    def _wake(self):
        try:
            self._wake_w.send(b'x')
        except OSError:
            pass

    def send(self, obj):
        data = encode(obj)
        with self._lock:
            if self._closing:
                return False
            if len(self._out) + len(data) > BACKLOG:
                self._closing = True
                self._out.clear()
            else:
                self._out += data
        self._wake()
        return True

    def close(self):
        """after what was already sent has gone out (a second at most)"""
        with self._lock:
            self._closing = True
        self._wake()

    def join(self, timeout=2.0):
        if self._thread is not threading.current_thread() and self._thread.is_alive():
            self._thread.join(timeout)

    def _run(self):
        buf = bytearray()
        last = time.monotonic()
        closing_at = None
        try:
            while True:
                now = time.monotonic()
                with self._lock:
                    closing, pending = self._closing, len(self._out)
                if closing:
                    closing_at = closing_at or now + 1.0
                    if not pending or now > closing_at:
                        break
                if now - last > self.idle or (self.deadline is not None and now > self.deadline):
                    break
                wait = 0 if self._buffered() else 0.5
                r, w, _ = select.select([self.sock, self._wake_r], [self.sock] if pending else [], [], wait)
                if self._wake_r in r:
                    try:
                        self._wake_r.recv(4096)
                    except BlockingIOError:
                        pass
                if self.sock in r or self._buffered():
                    try:
                        chunk = self.sock.recv(65536)
                        if not chunk:
                            break
                        last = time.monotonic()
                        start = len(buf)
                        buf += chunk
                        while not self._closing:
                            at = buf.find(b'\n', start)
                            if at < 0:
                                break
                            line = bytes(buf[:at])
                            del buf[:at + 1]
                            start = 0
                            if len(line) > self.max_in:
                                raise ValueError('line too long')
                            msg = json.loads(line.decode('utf-8'), parse_constant=_no_constant)
                            if not isinstance(msg, dict):
                                raise ValueError('not an object')
                            self._on_message(msg)
                        if len(buf) > self.max_in:
                            raise ValueError('line too long')
                    except (ssl.SSLWantReadError, ssl.SSLWantWriteError, BlockingIOError):
                        pass
                if w:
                    with self._lock:
                        part = bytes(self._out[:65536])
                    if part:
                        try:
                            n = self.sock.send(part)
                            with self._lock:
                                del self._out[:n]
                        except (ssl.SSLWantReadError, ssl.SSLWantWriteError, BlockingIOError):
                            pass
        except (OSError, ValueError, UnicodeError, RecursionError):
            pass
        finally:
            with self._lock:
                self._closing = True
            for s in (self.sock, self._wake_r, self._wake_w):
                try:
                    s.close()
                except OSError:
                    pass
            self._on_close()
