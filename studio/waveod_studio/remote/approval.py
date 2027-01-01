# Author: Matt Lalumiere
"""What a device may only start with a yes at the computer (firmware). The Studio's window reads state() every
second or so; with nobody reading it (the headless service) the answer is no."""
import secrets
import threading
import time

from waveod_studio.i18n import tr

WAIT_S = 60.0
SEEN_S = 10.0       # a minimised window's timers run slowly


class Refused(RuntimeError):
    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


class Approvals:
    def __init__(self):
        self._lock = threading.Lock()
        self._seen = None
        self._ask = None            # dict(owner, info, answer, event, until)

    def state(self):
        """what waits for an answer, or None; reading it says that a person can be asked"""
        with self._lock:
            self._seen = time.monotonic()
            a = self._ask
            if a is None or a['answer'] is not None:
                return None
            return dict(a['info'], seconds=max(0, int(a['until'] - time.monotonic())))

    def answer(self, ident, allow):
        with self._lock:
            a = self._ask
            if a is None or a['info']['id'] != ident or a['answer'] is not None:
                return False
            a['answer'] = allow is True
            a['event'].set()
            return True

    def ask(self, owner, info, wait=WAIT_S):
        """waits for the person at the computer; returns when allowed, raises Refused when not"""
        with self._lock:
            if self._seen is None or time.monotonic() - self._seen > SEEN_S:
                raise Refused('remote.no_window', tr('py.remote_no_window'))
            if self._ask is not None:
                raise Refused('remote.busy', tr('py.remote_busy'))
            a = self._ask = dict(owner=owner, info=dict(info, id=secrets.token_hex(8)), answer=None,
                                 event=threading.Event(), until=time.monotonic() + wait)
        a['event'].wait(wait)
        with self._lock:
            self._ask = None
            ok = a['answer'] is True
        if not ok:
            raise Refused('remote.refused', tr('py.remote_refused_here'))

    def cancel(self, owner=None):
        """the asker is gone (owner None: whoever it is)"""
        with self._lock:
            a = self._ask
            if a is not None and (owner is None or a['owner'] is owner):
                a['answer'] = False
                a['event'].set()
