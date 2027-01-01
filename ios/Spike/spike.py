"""Phase 1 trial (specs/008-ios-app): does Studio's Python core work on iOS? Writes its findings to
$WAVEOD_REPORT. It opens only two virtual MIDI ports of its own, never a device's, and never makes a
webapp.Api (which would look for a pedal)."""
import ctypes
import os
import platform
import random
import sys
import time
import traceback

report = open(os.environ['WAVEOD_REPORT'], 'w', buffering=1)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
LOOP = 'waveod-loop'


def say(text):
    report.write(text + '\n')
    print(text)


def step(name, fn):
    try:
        say('ok    %s: %s' % (name, fn()))
    except BaseException as e:                              # noqa: B036 - everything goes into the report
        say('FAIL  %s: %s' % (name, ''.join(traceback.format_exception(e))))


def facts():
    return 'Python %s, platform %s, system %s, machine %s, built for %s' % (
        platform.python_version(), sys.platform, platform.system(), platform.machine(),
        sys.implementation._multiarch)


def modules():
    from waveod_studio.usb import htmidi            # first: it imports coremidi
    from waveod_studio.usb import coremidi
    assert htmidi.Port is coremidi.Port, 'htmidi did not pick CoreMIDI'
    import waveod_studio.webapp                             # noqa: F401  (imported only)
    return 'htmidi uses CoreMIDI, 4-byte alignment %s, webapp imports' % coremidi._ARM


def loopback():
    """a virtual destination that hands everything back on a virtual source: Port sends to the one and receives
    from the other, through CoreMIDI and ctypes callbacks, with Studio's own packets"""
    from waveod_studio.usb import htmidi            # first: it imports coremidi
    from waveod_studio.usb import coremidi
    cm, cf = coremidi._libs()
    u32 = ctypes.c_uint32
    cm.MIDISourceCreate.argtypes = [u32, ctypes.c_void_p, ctypes.POINTER(u32)]
    cm.MIDIDestinationCreate.argtypes = [u32, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(u32)]
    cm.MIDIReceived.argtypes = [u32, ctypes.c_void_p]
    client, source, destination = u32(), u32(), u32()
    name = coremidi._cfstr(LOOP)

    echo = coremidi._READ_PROC(lambda packets, _ref, _src: cm.MIDIReceived(source, packets))
    for call, result in (
            ('MIDIClientCreate', cm.MIDIClientCreate(name, None, None, ctypes.byref(client))),
            ('MIDISourceCreate', cm.MIDISourceCreate(client, name, ctypes.byref(source))),
            ('MIDIDestinationCreate', cm.MIDIDestinationCreate(
                client, name, ctypes.cast(echo, ctypes.c_void_p), None, ctypes.byref(destination)))):
        assert not result, '%s returned %d' % (call, result)
    time.sleep(0.5)

    ins, outs = coremidi.list_ports()
    say('      MIDI ports seen: %d in, %d out, %d of them named like the pedal' % (
        len(ins), len(outs), sum(any(h in n.lower() for h in htmidi.PORT_HINTS) for n in ins + outs)))

    rng = random.Random(1)
    port = coremidi.Port(LOOP)
    messages = packets = 0
    start = time.monotonic()
    try:
        # Not more: CoreMIDI stops delivering from a virtual source after a few hundred packets, with or without
        # Python (spike.md). What a real device does is measured with the pedal (tasks.md T009).
        for messages in range(1, 61):
            payload = rng.randbytes(rng.choice((0, 8, 150, 700, 4000)))
            sent = htmidi.packets(htmidi.message(0x1F000000 + messages, payload))
            rx, got = htmidi.Reassembler(), None
            port.receive()
            for packet in sent:
                port.send(packet)
                packets += 1
            until = time.monotonic() + 2
            while got is None and time.monotonic() < until:
                for packet in port.receive():
                    got = rx.feed(packet) or got
                time.sleep(0.001)
            assert got and got[1] == 0x1F000000 + messages and got[2] == payload, \
                'message %d (%d bytes) came back wrong: %s' % (messages, len(payload), got and got[1])
    finally:
        port.close()
        cm.MIDIClientDispose(client)
        cf.CFRelease(name)
    return '%d messages (%d packets) came back intact in %.1f s' % (messages, packets, time.monotonic() - start)


step('interpreter', facts)
step('ctypes', lambda: (ctypes.CDLL('/System/Library/Frameworks/CoreMIDI.framework/CoreMIDI'), 'CoreMIDI loads')[1])
step('studio', modules)
step('loopback', loopback)
say('done')
