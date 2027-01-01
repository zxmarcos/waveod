"""The pedal's USB-MIDI ports on Android (specs/007-android-app/contracts/midi-port.md).

The bytes come from the app's Kotlin MidiBridge; splitting them into SysEx messages happens here, so that it is
tested on any computer with a pretend bridge (tests/test_androidmidi.py).
"""
from .htmidi import PortError

REALTIME = bytes(range(0xF8, 0x100))                # may sit inside a SysEx message: not part of it
_context = None


def set_context(context):
    """the app's Android context, needed before a port can be opened"""
    global _context
    _context = context


def _new_bridge():
    from java import jclass                          # Chaquopy's: exists only inside the app
    return jclass('io.github.mattlalumiere.waveod.MidiBridge')(_context)


def list_ports(bridge=None):
    """(input names, output names): every MIDI device Android sees, listed on both sides"""
    names = [str(n) for n in (bridge or _new_bridge()).devices()]
    return names, list(names)


class Port:
    """SysEx in/out on the pedal's USB-MIDI ports (android.media.midi). `want` is ignored: the bridge picks the
    pedal by its USB ids"""

    def __init__(self, want=None, bridge=None):
        self.bridge = bridge or _new_bridge()
        self.partial = bytearray()
        why = str(self.bridge.open())
        if why:
            raise PortError(why)
        try:
            self.name = str(self.bridge.name())
        except Exception:                           # never leave the pedal held: Android would refuse the next try
            self.bridge.close()
            raise

    def _check(self, why=''):
        why = why or str(self.bridge.failure())
        if why:
            raise PortError(why)

    def send(self, sysex):
        self._check(str(self.bridge.send(bytes(sysex))))

    def receive(self):
        """complete SysEx messages received so far; never blocks"""
        self._check()
        self.partial += bytes(self.bridge.read()).translate(None, REALTIME)
        out = []
        while 0xF7 in self.partial:
            e = self.partial.index(0xF7)
            s = self.partial.rfind(0xF0, 0, e)
            if s >= 0:
                out.append(bytes(self.partial[s:e + 1]))
            del self.partial[:e + 1]
        return out

    def close(self):
        self.bridge.close()

    def __enter__(self):
        return self

    def __exit__(self, *a):
        self.close()
