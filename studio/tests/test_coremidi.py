"""macOS (usb/coremidi.py): the thread that keeps CoreMIDI's device list current, the packet list a message is
sent in, the packet lists received, and the alignment chosen on iOS. Lists ports, opens none. A restart of the pedal and a firmware write cannot be simulated: check those with
a real one (specs/001-macos-support/tasks.md, T013, T014).
    python tests/test_coremidi.py
"""
import ctypes
import os
import platform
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


def received(arm):
    """two packets of a MIDIPacketList as CoreMIDI lays them out, read back by Port"""
    one, two = b'\xf0\x01\x02', b'\x03\x04\xf7'          # 3 bytes each: the second header needs padding on Arm
    first = bytes(8) + len(one).to_bytes(2, 'little') + one
    if arm:
        first += bytes(-(4 + len(first)) % 4)
    data = (2).to_bytes(4, 'little') + first + bytes(8) + len(two).to_bytes(2, 'little') + two
    buf = ctypes.create_string_buffer(data, len(data) + 8)
    p = coremidi.Port.__new__(coremidi.Port)
    p.lock, p.stream, p.partial = threading.Lock(), bytearray(), bytearray()
    was, coremidi._ARM = coremidi._ARM, arm
    p._on_packets(ctypes.addressof(buf), None, None)
    coremidi._ARM = was
    return p.receive() == [one + two]


parsed = received(True) and received(False)
print('%s  received packets are read with and without 4-byte alignment' % ('ok  ' if parsed else 'FAIL'))


def chosen(plat, multiarch, machine):
    was = sys.platform, sys.implementation._multiarch, platform.machine
    sys.platform, sys.implementation._multiarch, platform.machine = plat, multiarch, lambda: machine
    try:
        return coremidi._arm()
    finally:
        sys.platform, sys.implementation._multiarch, platform.machine = was


aligned = (chosen('ios', 'arm64-iphoneos', 'iPhone15,4') and chosen('ios', 'arm64-iphonesimulator', 'arm64')
           and not chosen('ios', 'x86_64-iphonesimulator', 'x86_64') and chosen('darwin', 'darwin', 'arm64')
           and not chosen('darwin', 'darwin', 'x86_64'))
print('%s  alignment follows the processor on iOS and macOS' % ('ok  ' if aligned else 'FAIL'))
sys.exit(0 if ok and whole and spaced and parsed and aligned else 1)
