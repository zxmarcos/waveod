"""The pedal's USB-MIDI ports on macOS and iOS (CoreMIDI through ctypes, no packages): list_ports() and Port, the same as
htmidi's winmm ones (htmidi picks this module on macOS).

Port opens a CoreMIDI client with an output port to the pedal's destination and an input port connected to its
source. CoreMIDI calls the read callback on its own thread with packet lists; the bytes go into a buffer that
receive() cuts into complete SysEx messages, as the Windows port does with its input buffers. send() hands a
whole message to MIDISend.

CoreMIDI refreshes a process's list of devices only through a run loop: the one of the thread that made the process's
first MIDI client. A thread of our own makes that client and runs its loop (_watch_devices); without it a pedal that
restarts (into update mode, for a firmware write) is never seen again by this process.
"""
import ctypes
import platform
import struct
import sys
import threading
import time

from waveod_studio.i18n import tr

from .htmidi import PORT_HINTS, PortError, _pick          # noqa: F401  (PORT_HINTS: htmidi's, re-exported)

_UTF8 = 0x08000100                              # kCFStringEncodingUTF8


def _arm():
    """MIDIPacketNext aligns packets to 4 bytes on Arm. On an iPhone or iPad platform.machine() may name the device's
    model, so the build's own target is asked there"""
    if sys.platform == 'ios':
        return sys.implementation._multiarch.startswith('arm')
    return platform.machine().startswith('arm')


_ARM = _arm()
GAP = 0.002                                     # the least time between two messages (Port.send)

_cm = _cf = None
_init = threading.Lock()


def _libs():
    global _cm, _cf
    if _cm is None:
        cm = ctypes.CDLL('/System/Library/Frameworks/CoreMIDI.framework/CoreMIDI')
        cf = ctypes.CDLL('/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation')
        u32, i32, vp = ctypes.c_uint32, ctypes.c_int32, ctypes.c_void_p
        cm.MIDIGetNumberOfSources.restype = ctypes.c_ulong
        cm.MIDIGetNumberOfDestinations.restype = ctypes.c_ulong
        cm.MIDIGetSource.argtypes = cm.MIDIGetDestination.argtypes = [ctypes.c_ulong]
        cm.MIDIGetSource.restype = cm.MIDIGetDestination.restype = u32
        cm.MIDIObjectGetStringProperty.argtypes = [u32, vp, ctypes.POINTER(vp)]
        cm.MIDIObjectGetStringProperty.restype = i32
        cm.MIDIClientCreate.argtypes = [vp, vp, vp, ctypes.POINTER(u32)]
        cm.MIDIClientCreate.restype = i32
        cm.MIDIOutputPortCreate.argtypes = [u32, vp, ctypes.POINTER(u32)]
        cm.MIDIOutputPortCreate.restype = i32
        cm.MIDIInputPortCreate.argtypes = [u32, vp, vp, vp, ctypes.POINTER(u32)]
        cm.MIDIInputPortCreate.restype = i32
        cm.MIDIPortConnectSource.argtypes = [u32, u32, vp]
        cm.MIDIPortConnectSource.restype = i32
        cm.MIDIPortDisconnectSource.argtypes = [u32, u32]
        cm.MIDIPortDispose.argtypes = [u32]
        cm.MIDIClientDispose.argtypes = [u32]
        cm.MIDISend.argtypes = [u32, u32, ctypes.c_char_p]
        cm.MIDISend.restype = i32
        cf.CFStringCreateWithCString.argtypes = [vp, ctypes.c_char_p, u32]
        cf.CFStringCreateWithCString.restype = vp
        cf.CFStringGetCString.argtypes = [vp, ctypes.c_char_p, ctypes.c_long, u32]
        cf.CFStringGetCString.restype = ctypes.c_bool
        cf.CFRelease.argtypes = [vp]
        cf.CFRunLoopRun.argtypes = []
        with _init:
            if _cm is None:
                _watch_devices(cm, cf)              # before any other CoreMIDI call
                _cm, _cf = cm, cf
    return _cm, _cf


def _watch_devices(cm, cf):
    """the process's first MIDI client, on a thread that runs its loop for as long as the app does"""
    ready = threading.Event()

    def run():
        name = cf.CFStringCreateWithCString(None, b'waveod devices', _UTF8)
        client = ctypes.c_uint32()
        r = cm.MIDIClientCreate(name, None, None, ctypes.byref(client))
        cf.CFRelease(name)
        ready.set()
        if not r:
            cf.CFRunLoopRun()

    threading.Thread(target=run, name='coremidi-devices', daemon=True).start()
    ready.wait(5)


def _cfstr(text):
    _, cf = _libs()
    return cf.CFStringCreateWithCString(None, text.encode('utf-8'), _UTF8)


def _name(obj):
    cm, cf = _libs()
    prop = ctypes.c_void_p.in_dll(cm, 'kMIDIPropertyDisplayName')
    s = ctypes.c_void_p()
    if cm.MIDIObjectGetStringProperty(obj, prop.value, ctypes.byref(s)) or not s.value:
        return '?'
    buf = ctypes.create_string_buffer(256)
    ok = cf.CFStringGetCString(s, buf, len(buf), _UTF8)
    cf.CFRelease(s)
    return buf.value.decode('utf-8', 'replace') if ok else '?'


def list_ports():
    """(input names, output names): the MIDI sources and destinations, by their display names"""
    cm, _ = _libs()
    ins = [_name(cm.MIDIGetSource(i)) for i in range(cm.MIDIGetNumberOfSources())]
    outs = [_name(cm.MIDIGetDestination(i)) for i in range(cm.MIDIGetNumberOfDestinations())]
    return ins, outs


_READ_PROC = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p)


def _packet_list(data):
    """a MIDIPacketList holding one packet: u32 count, then u64 timestamp (0: now), u16 length, the bytes"""
    return struct.pack('<IQH', 1, 0, len(data)) + data


class Port:
    """SysEx in/out on the pedal's USB-MIDI ports (CoreMIDI)"""

    gap = GAP                                        # between messages; 0 while the fast update sends its data

    def __init__(self, want=None):
        cm, cf = _libs()
        ins, outs = list_ports()
        self.in_id, self.out_id = _pick(ins, want), _pick(outs, want)
        self.name = outs[self.out_id]
        self.src, self.dst = cm.MIDIGetSource(self.in_id), cm.MIDIGetDestination(self.out_id)
        self.lock = threading.Lock()
        self.sent = 0.0                              # time.monotonic() of the last message
        self.stream = bytearray()
        self.partial = bytearray()
        self.client, self.outp, self.inp = ctypes.c_uint32(), ctypes.c_uint32(), ctypes.c_uint32()
        self._read = _READ_PROC(self._on_packets)    # kept: CoreMIDI holds only the pointer
        names = [_cfstr(n) for n in ('waveod Studio', 'waveod out', 'waveod in')]
        try:
            r = cm.MIDIClientCreate(names[0], None, None, ctypes.byref(self.client))
            if r:
                raise PortError(tr('py.midi_call_failed', call='MIDIClientCreate', code=r))
            r = cm.MIDIOutputPortCreate(self.client, names[1], ctypes.byref(self.outp))
            if r:
                raise PortError(tr('py.midi_call_failed', call='MIDIOutputPortCreate', code=r))
            r = cm.MIDIInputPortCreate(self.client, names[2], ctypes.cast(self._read, ctypes.c_void_p), None,
                                       ctypes.byref(self.inp))
            if r:
                raise PortError(tr('py.midi_call_failed', call='MIDIInputPortCreate', code=r))
            r = cm.MIDIPortConnectSource(self.inp, self.src, None)
            if r:
                raise PortError(tr('py.midi_call_failed', call='MIDIPortConnectSource', code=r))
        except Exception:
            if self.client.value:
                cm.MIDIClientDispose(self.client)
            raise
        finally:
            for n in names:
                cf.CFRelease(n)

    def _on_packets(self, pktlist, _ref, _src):
        """CoreMIDI's thread: the bytes of a MIDIPacketList (packed to 4 bytes: u64 time, u16 length, data)"""
        n = ctypes.c_uint32.from_address(pktlist).value
        at = pktlist + 4
        got = bytearray()
        for _ in range(n):
            length = ctypes.c_uint16.from_address(at + 8).value
            got += ctypes.string_at(at + 10, length)
            at += 10 + length
            if _ARM:
                at = (at + 3) & ~3
        with self.lock:
            self.stream += got

    def send(self, sysex):
        """the whole message in one MIDISend, as Sonicake's editor and Windows do. Not MIDISendSysex: it paces a
        message at a serial cable's speed, and the pedal's bootloader then drops every other long one (a firmware
        write stopped at its first data packet).

        Messages are GAP apart: the bootloader drops one that arrives on the heels of another (measured on a
        pedal: 0 of 40 queries answered with no pause after a request, 40 of 40 with 1 ms). waveod itself takes them
        back to back: the fast update sets `gap` to 0 for its data"""
        cm, _ = _libs()
        self._settle()
        r = cm.MIDISend(self.outp, self.dst, _packet_list(bytes(sysex)))
        if r:
            raise PortError(tr('py.midi_call_failed', call='MIDISend', code=r))
        self.sent = time.monotonic()

    def _settle(self):
        """wait until `gap` has passed since the last message"""
        wait = self.sent + self.gap - time.monotonic()
        if wait > 0:
            time.sleep(wait)

    def receive(self):
        """complete SysEx messages received so far"""
        with self.lock:
            self.partial += self.stream
            self.stream.clear()
        out = []
        while 0xF7 in self.partial:
            e = self.partial.index(0xF7)
            s = self.partial.rfind(0xF0, 0, e)
            if s >= 0:
                out.append(bytes(self.partial[s:e + 1]))
            del self.partial[:e + 1]
        return out

    def close(self):
        cm, _ = _libs()
        if self.client.value:
            self._settle()                          # a last message (the restart request) leaves before the port goes
            cm.MIDIPortDisconnectSource(self.inp, self.src)
            cm.MIDIClientDispose(self.client)        # disposes its ports too
            self.client = ctypes.c_uint32()

    def __enter__(self):
        return self

    def __exit__(self, *a):
        self.close()
