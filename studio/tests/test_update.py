"""The new interface's firmware update (webapp.Api.update_firmware) against a simulated bootloader: the pedal in
its app is asked to reboot into the bootloader, the four sections arrive intact, a cancel stops it, and the
connection looks for the pedal again afterwards. Then against a simulated waveod that writes updates itself
(docs/update.md): only the sections it does not hold are sent, the same file writes nothing, a cancel leaves the
pedal playing, and a failed write goes on through the bootloader. No pedal needed.

    python tests/test_update.py [FW.bin]

FW.bin: the built out/QME-200_waveod.bin when there is one, else the stock update file in blobs/.
"""
import os
import struct
import sys
import threading
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))

from waveod_studio import i18n, webapp              # noqa: E402
from waveod_studio.usb import fastupdate as F       # noqa: E402
from waveod_studio.usb import htmidi                # noqa: E402
from waveod_studio.usb import qmeupdate as U        # noqa: E402

i18n.set_language('pt-BR')                          # the messages checked below are the Portuguese ones

BUILT = os.path.join(HERE, '..', '..', 'out', 'QME-200_waveod.bin')
STOCK = os.path.join(HERE, '..', '..', 'blobs', 'QME-200_FW_USB_V1.2.2.bin')
FW = sys.argv[1] if len(sys.argv) > 1 else BUILT if os.path.exists(BUILT) else STOCK
failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


class Boot:
    """the bootloader's side of the editor's sequence (after matribox-studio's tests/test_qmeupdate.py FakeBoot)"""
    PKT = 0xB4

    def __init__(self):
        self.sections, self.loc, self.buf, self.size, self.expect, self.jumped, self.armed = {}, None, None, 0, 0, False, False

    def handle(self, m):
        cmd = m[3]
        if cmd == 0x01:
            r = bytearray(0x27)
            r[0:4] = b'\xf0\x7e\x48\x01'
            r[4:11] = b'QME-200'
            r[0x14:0x1A] = b'V1.0.0'
            r[0x24], r[0x25] = self.PKT >> 4, self.PKT & 15
            r[0x26] = 0xF7
            return [bytes(r)]
        if cmd == 0x0B:
            self.armed = True
            return []
        if cmd == 0x7F:
            self.loc = m[4]
            return [U.MSG_ACK]
        if cmd == 0x02:
            nib = m[4:-1]
            self.size = int(''.join('%x' % x for x in nib[0:8]), 16)
            self.buf, self.expect = bytearray(), 0
            return [U.MSG_ACK]
        if cmd == 0x04:
            chunk = m[5:-3]
            self.buf += bytes(chunk[i] << 4 | chunk[i + 1] for i in range(0, len(chunk), 2))
            self.expect += 1
            return [U.MSG_ACK]
        if cmd == 0x05:
            self.sections[self.loc] = bytes(self.buf[:self.size])
            return [U.MSG_ACK]
        if cmd == 0x07:
            return [bytes([0xF0, 0x7E, 0x48, 0x07]) + U.nibbles(bytes(range(16))) + b'\xf7']
        if cmd == 0x09:
            self.jumped = True
            return []
        return []


class World:
    mode = 'app'                                    # 'app': waveod running; 'boot': the bootloader; 'fast': a waveod
    boot = None                                     # that writes updates itself
    fast = None
    jumps = 0
    opened = []
    asked = staticmethod(lambda: None)              # run() records the page's progress here


class AppPort:
    """the pedal running waveod: silent to the bootloader's query, a jump request reboots it"""
    name = 'Matribox II Pro'

    def __init__(self):
        self.rx = []

    def send(self, m):
        # the editor's packets carry the command nibble by nibble: 0x0500000E is a jump into the bootloader
        if World.mode == 'app' and bytes(m[:5]) == b'\xf0\x21\x25\x4d\x50' and \
                U.CMD_SYS_JUMP.to_bytes(4, 'little') in self._unnibble(m):
            World.jumps += 1
            World.mode = 'boot'

    @staticmethod
    def _unnibble(m):
        body = bytes(m[13:-1])
        return bytes(body[i] << 4 | body[i + 1] & 15 for i in range(0, len(body) - 1, 2))

    def receive(self):
        return []

    def close(self):
        pass


class BootPort:
    name = 'Matribox II Pro'

    def __init__(self):
        self.rx = []

    def send(self, m):
        m = bytes(m)
        if m[:3] == b'\xf0\x7e\x48':
            self.rx += World.boot.handle(m)

    def receive(self):
        out, self.rx = self.rx, []
        return out

    def close(self):
        pass


class NakBoot(Boot):
    """a bootloader that NAKs some data packets (packet 5 twice, packet 40 once, in every section)"""
    NAK = bytes([0xF0, 0x7E, 0x48, 0x03, 0x7E, 0xF7])

    def __init__(self):
        super().__init__()
        self.naks = {}

    def handle(self, m):
        if m[3] == 0x04:
            key = (self.loc, self.expect)
            if self.naks.get(key, 0) < {5: 2, 40: 1}.get(self.expect, 0):
                self.naks[key] = self.naks.get(key, 0) + 1
                return [self.NAK]
        return super().handle(m)


def nak_check(img):
    """a NAKed packet goes again on the next tick, not at once; the sections still arrive intact"""
    boot, queue, events = NakBoot(), [], []

    def send(m):
        if m[3] == 0x04:
            events.append('data')
        queue.extend(boot.handle(bytes(m)))

    up = U.Updater(img, send, sleep=lambda s: None)
    up.start()
    ticks = 0
    while not (up.finished or up.failed) and ticks < 1000:
        if queue:
            m = queue.pop(0)
            if m == NakBoot.NAK:
                events.append('nak')
            up.on_message(m)
        else:
            events.append('tick')
            up.tick()
            ticks += 1
    after = [events[i + 1] for i, e in enumerate(events[:-1]) if e == 'nak']
    nak_count = sum(boot.naks.values())
    intact = all(boot.sections.get(loc) == img.sections[loc] for loc in U.ORDER)
    check(up.finished and intact and nak_count == 3 * len([l for l in U.ORDER if up.count[l] > 40]),
          'NAKed packets resent, the sections intact (%d NAKs, %d ticks)' % (nak_count, ticks))
    check(after and all(e == 'tick' for e in after), 'every NAK waits for the next tick before the resend')


class FastApp:
    """the pedal's side of the update a waveod writes itself (src/editor/wv_fw_msgs.c): held = the four sections in
    its flash, by the file's order; fail: the writing ends in a failure"""

    def __init__(self, held, fail=False):
        self.held, self.fail = list(held), fail
        self.state, self.failure, self.sizes, self.crcs = F.IDLE, 0, [0] * 4, [0] * 4
        self.ram, self.got, self.done, self.total, self.after = [b''] * 4, [0] * 4, 0, 0, 0
        self.received, self.on_data = 0, None

    def have(self):
        return [len(self.held[s]) == self.sizes[s] and zlib.crc32(self.held[s]) == self.crcs[s] for s in range(4)]

    def status(self, error=0):
        return struct.pack('<22I', F.MAGIC, error, self.state, self.failure, self.state != F.FAILED,
                           sum(h << s for s, h in enumerate(self.have())), 0, 0, *self.got, self.done, self.total,
                           sum(len(r) + 4095 >> 12 for r in self.ram), 0, 0, 0, 0, 1 << 24, 0x2000, 1)

    def handle(self, cmd, payload):
        """the answer's payload, None for none"""
        World.asked()
        if cmd == F.BEGIN:
            w = struct.unpack('<8I', payload)
            self.sizes, self.crcs, self.state = list(w[:4]), list(w[4:]), F.RECEIVING
            self.ram, self.got = [b''] * 4, [0] * 4
            return self.status()
        if cmd == F.DATA:
            s, off = struct.unpack_from('<II', payload, 0)
            if self.state == F.RECEIVING and off == self.got[s]:
                self.ram[s] += payload[8:]
                self.got[s] += len(payload) - 8
                self.received += len(payload) - 8
            if self.on_data:
                self.on_data()
            return None
        if cmd == F.COMMIT:
            want = [s for s, h in enumerate(self.have()) if not h]
            if any(zlib.crc32(self.ram[s]) != self.crcs[s] for s in want):
                return self.status(6)
            self.state, self.done, self.total = (F.WRITING, 0, 1000) if want else (F.DONE, 0, 0)
            return self.status()
        if cmd == F.STATUS:
            if payload and struct.unpack_from('<I', payload, 0)[0] == 1 and self.state == F.RECEIVING:
                self.state = F.IDLE
            elif self.state == F.WRITING:
                self.done += 250
                if self.done >= self.total and self.fail:
                    self.state, self.failure = F.FAILED, 11
                elif self.done >= self.total:
                    self.state = F.DONE
                    self.held = [self.ram[s] or self.held[s] for s in range(4)]
            elif self.state == F.DONE and self.total:
                self.after += 1
                if self.after > 2:                  # restarted: nobody answers
                    return None
            return self.status()
        if cmd == U.CMD_SYS_JUMP and self.state != F.WRITING:
            World.jumps += 1
            World.mode = 'boot'
        return None


class FastPort:
    name = 'Matribox II Pro'

    def __init__(self):
        self.rx, self.asm = [], htmidi.Reassembler()

    def send(self, m):
        r = self.asm.feed(bytes(m))
        if r and r[1] is not None and World.mode == 'fast':
            answer = World.fast.handle(r[1], r[2])
            if answer is not None:
                self.rx += htmidi.packets(htmidi.message(r[1], answer))

    def receive(self):
        out, self.rx = self.rx, []
        return out

    def close(self):
        pass


def run(api):
    """one update_firmware with what the page would have seen: (result or None, error or None, progress dicts)"""
    out, err, seen = [], [], []

    def record():                                   # polling alone can miss a step: the fake pedal answers at once
        p = api.progress()
        if p and p not in seen:
            seen.append(p)
    World.asked = record

    def go():
        try:
            out.append(api.update_firmware(FW))
        except RuntimeError as e:
            err.append(str(e))
    t = threading.Thread(target=go)
    t.start()
    while t.is_alive():
        record()
        time.sleep(0.002)
    World.asked = lambda: None
    return (out[0] if out else None), (err[0] if err else None), seen


def fast_checks(api, img):
    """a pedal whose waveod writes updates itself"""
    secs = F.sections(img)
    other = bytes(secs[0][:-1]) + bytes([secs[0][-1] ^ 1])

    # the usual release: the application differs, the rest is in the flash already
    World.mode, World.jumps, World.opened[:] = 'fast', 0, []
    World.fast = FastApp([other] + secs[1:])
    r, err, seen = run(api)
    check(r and r.get('fast') and r.get('written') and World.fast.held == secs and World.jumps == 0
          and World.opened == ['FastPort'],
          'own update: written by the pedal, no bootloader (%s)' % (err or World.opened))
    check(World.fast.received == len(secs[0]), 'own update: only the application was sent (%d of %d bytes)' % (
        World.fast.received, sum(len(s) for s in secs)))
    sending = [p for p in seen if p['label'].startswith('Enviando: MCU')]
    writing = [p for p in seen if p['label'] == 'O pedal está gravando o firmware']
    check(sending and all(p['unit'] == 'KB' and p['cancel'] for p in sending) and sending[-1]['done'] == sending[-1]['total'],
          'own update: the sending in KB, cancellable (%s)' % ('%d of %d KB' % (sending[-1]['done'], sending[-1]['total'])
                                                             if sending else seen))
    check(writing and all(p['unit'] == '%' and not p['cancel'] and p['total'] == 100 for p in writing),
          'own update: the writing in %, no cancel')
    check(api.status()['phase'] == 'searching' and 'firmware novo' in api.status()['message'],
          'own update: then looking for the pedal again (%s)' % api.status()['message'])

    # the file the pedal has: nothing sent, nothing written
    World.fast = FastApp(secs)
    r, err, seen = run(api)
    check(r and r.get('fast') and r.get('written') is False and World.fast.received == 0 and World.jumps == 0,
          'own update, the same file: nothing sent or written (%s)' % (err or api.status()['message']))
    check('já tem este firmware' in api.status()['message'], 'own update, the same file: %s' % api.status()['message'])

    # a cancel while it sends: the pedal gives up and plays on, nothing about update mode
    World.fast = FastApp([other] + secs[1:])
    World.fast.on_data = api.cancel_update
    r, err, seen = run(api)
    check(r and r.get('cancelled') and r.get('written') is False and not err and World.fast.state == F.IDLE
          and World.fast.held[0] == other and World.jumps == 0,
          'own update, cancelled while sending: no error, nothing written, the pedal left the update (%s)' % (err or r))
    check(any(p.get('task') == 'send' for p in seen), 'own update: the sending says a cancel costs nothing')
    check('modo de atualização' not in api.status()['message'] and api.status()['phase'] == 'searching',
          'own update, cancelled: the pedal is looked for as usual (%s)' % api.status()['message'])

    # the writing fails: the bootloader's way, without asking
    World.boot, World.opened[:] = Boot(), []
    World.fast = FastApp([other] + secs[1:], fail=True)
    r, err, seen = run(api)
    intact = all(World.boot.sections.get(loc) == img.sections[loc] for loc in U.ORDER)
    check(r and not r.get('fast') and World.jumps == 1 and intact and World.boot.jumped
          and World.opened[:2] == ['FastPort', 'BootPort'],
          'own update failed while writing: one jump request, the four sections through the bootloader (%s)' % (
              err or World.opened[:3]))


def fake_port(want=None):
    p = {'app': AppPort, 'boot': BootPort, 'fast': FastPort}[World.mode]()
    World.opened.append(type(p).__name__)
    return p


def install():
    """the fakes, when this script runs: not at import, where a test runner collecting the files would carry them
    into the other tests (htmidi and qmeupdate are shared modules)"""
    webapp.htmidi.Port = fake_port
    webapp.htmidi.list_ports = lambda: ([], [])     # the watcher sees no pedal: it never takes the port
    U.VERSION_SLEEP = 0.01


def main():
    install()
    img = U.Image.load(FW)
    api = webapp.Api()
    info = api.firmware_info(FW)
    check(info['version'] == img.name and len(info['sections']) == 4,
          'firmware_info: %s %s, %s' % (info['file'], info['version'], ', '.join(
              '%s %d KB' % (s['name'], s['size'] // 1024) for s in info['sections'])))
    try:
        api.firmware_info(__file__)
        check(False, 'a file that is not a firmware is refused')
    except RuntimeError as e:
        check('não serve' in str(e), 'a file that is not a firmware is refused: %s' % e)
    nak_check(img)

    # the pedal in its app: asked to reboot into the bootloader, then flashed
    World.boot, World.mode = Boot(), 'app'
    seen, phases = [], set()
    out = []
    t = threading.Thread(target=lambda: out.append(api.update_firmware(FW)))
    t0 = time.time()
    t.start()
    while t.is_alive():
        p, s = api.progress(), api.status()
        if p:
            seen.append(p)
        phases.add(s['phase'])
        time.sleep(0.02)
    r = out[0] if out else None
    check(r and World.jumps == 1 and World.opened[:2] == ['AppPort', 'BootPort'],
          'app first: one jump request, then the bootloader (%s)' % World.opened[:3])
    intact = all(World.boot.sections.get(loc) == img.sections[loc] for loc in U.ORDER)
    check(intact and World.boot.jumped, 'the four sections arrived intact, the pedal told to start (%.1f s)' % (time.time() - t0))
    labels = {p['label'] for p in seen}
    check(any(p['unit'] == 'pacotes' and p['total'] > 0 for p in seen) and any('Gravando: MCU' in x for x in labels),
          'progress in packets, by section: %s' % sorted(labels)[:4])
    check('updating' in phases and api.status()['phase'] == 'searching' and 'firmware novo' in api.status()['message'],
          'connection: updating while it runs, then looking for the pedal again (%s)' % api.status()['message'])
    check(os.path.exists(r['log']) and os.path.getsize(r['log']) > 0, 'a log of the update: %s' % r['log'])

    fast_checks(api, img)

    # in the bootloader already (a failed update, the recovery combo): no jump; a cancel stops it
    World.boot, World.mode, World.jumps = Boot(), 'boot', 0
    err = []

    def go():
        try:
            api.update_firmware(FW)
        except RuntimeError as e:
            err.append(str(e))
    t = threading.Thread(target=go)
    t.start()
    while not (api.progress() or {}).get('total'):
        time.sleep(0.005)
    api.cancel_update()
    t.join(10)
    check(World.jumps == 0 and err and 'cancelado' in err[0], 'from the bootloader, cancelled: %s' % (err or '?'))
    check('modo de atualização' in api.status()['message'], 'after a failure: %s' % api.status()['message'])
    check(api.progress() is None, 'no progress left behind')
    try:
        webapp.Api(emu='x').update_firmware(FW)
        check(False, 'the emulator refuses')
    except RuntimeError as e:
        check('emulador' in str(e), 'the emulator refuses: %s' % e)
    api._close()

    # every file dialog's filter as pywebview reads it (a '-' in the description once made it refuse the dialog)
    try:
        from webview.util import parse_file_type
    except ImportError:
        print('  (pywebview not installed: file filters not checked)')
    else:
        from waveod_studio.api.files import FILES, file_types
        bad, seen = [], 0
        for lang in i18n.STRINGS:                   # every language's labels
            i18n.set_language(lang)
            for kind in FILES:
                for t in file_types(kind):
                    seen += 1
                    try:
                        parse_file_type(t)
                    except ValueError:
                        bad.append(t)
        i18n.set_language('pt-BR')
        check(seen and not bad, 'file dialog filters accepted by pywebview (%d, every language)%s' % (
            seen, ': refused %s' % bad if bad else ''))
    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
