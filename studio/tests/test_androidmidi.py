"""The Android MIDI port (usb/androidmidi.py) against a pretend bridge: no phone, no pedal.

    python tests/test_androidmidi.py
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))

from waveod_studio import protocol as P                     # noqa: E402
from waveod_studio.usb import androidmidi, htmidi           # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


class Bridge:
    """a pretend MidiBridge: hands out `chunks` one per read, and answers requests from `answers`"""
    NAME = 'Matribox II Pro (84ef:0282)'

    def __init__(self, refuse='', answers=None):
        self.refuse, self.answers = refuse, answers or {}
        self.broken, self.chunks, self.sent, self.closed = '', [], [], 0
        self.rx = htmidi.Reassembler()

    def name(self):                                 # methods, as Python sees the Kotlin class
        return self.NAME

    def failure(self):
        return self.broken

    def devices(self):
        return [self.NAME]

    def open(self):
        return self.refuse

    def send(self, data):
        self.sent.append(data)
        got = self.rx.feed(data)
        if got and got[1] in self.answers:
            stream = b''.join(htmidi.packets(htmidi.message(got[1], self.answers[got[1]])))
            self.chunks += [stream[i:i + 7] for i in range(0, len(stream), 7)]     # split anywhere
        return ''

    def read(self):
        out, self.chunks = b''.join(self.chunks), []
        return out

    def close(self):
        self.closed += 1


def refused(call):
    try:
        call()
    except htmidi.PortError as e:
        return str(e)
    return ''


one, two = htmidi.packets(htmidi.message(1, b'abc'))[0], htmidi.packets(htmidi.message(2))[0]

bridge = Bridge()
port = androidmidi.Port(bridge=bridge)
check(port.name == Bridge.NAME, 'the port takes the device\'s name')
check(androidmidi.list_ports(bridge) == ([Bridge.NAME], [Bridge.NAME]), 'the devices are listed on both sides')

bridge.chunks = [one[:5]]
check(port.receive() == [], 'half a message is kept, not given out')
bridge.chunks = [one[5:] + two]
check(port.receive() == [one, two], 'it is joined with the rest, and the next one follows in order')

bridge.chunks = [b'\x90\x40\x7f' + one[:9] + b'\xf8\xfe' + one[9:] + b'\xf8' + two]
check(port.receive() == [one, two], 'clock bytes inside and other bytes outside a message are dropped')

bridge.chunks = [b'\xf0\x01\x02' + one]
check(port.receive() == [one], 'a message cut short by the next one is dropped')

port.send(one)
check(bridge.sent[-1] == one, 'one whole packet per send')

bridge.broken = 'the pedal was unplugged'
check(refused(port.receive) == 'the pedal was unplugged', 'a failed bridge raises PortError on receive')
check(refused(lambda: androidmidi.Port(bridge=Bridge(refuse='no pedal'))) == 'no pedal',
      'a pedal that does not open raises PortError')
port.close()
port.close()
check(bridge.closed == 2, 'closing again is safe')



class Nameless(Bridge):
    def name(self):
        raise AttributeError('name')


nameless = Nameless()
try:
    androidmidi.Port(bridge=nameless)
except AttributeError:
    pass
check(nameless.closed == 1, 'a port that fails after opening is closed again, not left held')

# Studio's own client over this port: a list of two presets, answered in pieces
entry = struct.pack('<BB', 0, 0) + b'CLEAN'.ljust(17, b'\0')
bridge = Bridge(answers={P.LIST: struct.pack('<HH', 2, 1) + entry * 2})
with androidmidi.Port(bridge=bridge) as port:
    listed = P.Pedal(transport=port, timeout=1.0).presets()
check([p['name'] for p in listed] == ['CLEAN', 'CLEAN'] and listed[1]['active'], 'Pedal.presets() reads through it')
check(bridge.sent[-1][8] == htmidi.FLAG_REQ, 'it was sent as a request, which changes nothing')

sys.exit(1 if failed else 0)
