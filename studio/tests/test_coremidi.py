"""macOS (usb/coremidi.py): the thread that keeps CoreMIDI's device list current, and the packet list a message is
sent in. Lists ports, opens none. A restart of the pedal and a firmware write cannot be simulated: check those with
a real one (specs/001-macos-support/tasks.md, T013, T014).
    python tests/test_coremidi.py
"""
import os
import sys
import threading
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

if sys.platform != 'darwin':
    print('skipped: CoreMIDI is macOS only')
    sys.exit(0)

from waveod_studio.usb import htmidi  # noqa: E402,F401  (first: it imports coremidi)
from waveod_studio.usb import coremidi  # noqa: E402

coremidi.list_ports()
coremidi.list_ports()
time.sleep(0.5)                                     # a loop with nothing to wait for would have returned by now
alive = [t for t in threading.enumerate() if t.name == 'coremidi-devices' and t.is_alive()]
ok = len(alive) == 1
print('%s  one device thread, its run loop still running' % ('ok  ' if ok else 'FAIL'))

msg = b'\xf0' + bytes(366) + b'\xf7'               # a firmware data packet's size
got = coremidi._packet_list(msg)
whole = got == b'\x01\0\0\0' + bytes(8) + (368).to_bytes(2, 'little') + msg
print('%s  a long message goes as one packet' % ('ok  ' if whole else 'FAIL'))


class Fake:                                         # stands for CoreMIDI: notes when each message is handed over
    def __init__(self):
        self.at = []

    def MIDISend(self, *_):
        self.at.append(time.monotonic())
        return 0


real, coremidi._cm = coremidi._cm, Fake()
port = coremidi.Port.__new__(coremidi.Port)         # no pedal: the port is not opened
port.outp, port.dst, port.sent = 0, 0, 0.0
for _ in range(20):
    port.send(msg)
at, coremidi._cm = coremidi._cm.at, real
apart = min(b - a for a, b in zip(at, at[1:]))
spaced = apart >= coremidi.GAP
print('%s  messages are at least %d ms apart (%.1f ms)' % ('ok  ' if spaced else 'FAIL', coremidi.GAP * 1000, apart * 1000))
sys.exit(0 if ok and whole and spaced else 1)
