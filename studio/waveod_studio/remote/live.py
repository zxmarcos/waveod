# Author: Matt Lalumiere
"""The pedal tells nothing by itself: while someone listens, read its state (as the Studio's page does) and send it
when it changed."""
import threading

STATE_S, METERS_S = 0.3, 0.1


class Poller:
    def __init__(self, api, server):
        self.api, self.server = api, server
        self._wake = threading.Event()
        self._closed = False
        self._last = None
        self._thread = threading.Thread(target=self._run, daemon=True)
        self._thread.start()

    def poke(self):
        """something was changed: read now"""
        self._wake.set()

    def _run(self):
        ticks = 0
        while not self._closed:
            poked = self._wake.is_set()
            self._wake.clear()
            wanted = self.server.wanted()
            meters = 'meters' in wanted
            try:
                if meters:
                    m = self.api.meters()
                    if m is not None:
                        self.server.publish('meters', m)
                if 'state' in wanted and (poked or not meters or ticks % 3 == 0):
                    state = self.api.live_state()
                    if state != self._last:
                        self._last = state
                        self.server.publish('state', state)
                elif 'state' not in wanted:
                    self._last = None
            except Exception:               # noqa: BLE001 - the pedal away or busy: the next round
                pass
            ticks += 1
            self._wake.wait(METERS_S if meters else STATE_S)

    def close(self):
        self._closed = True
        self._wake.set()
        self._thread.join(2)
