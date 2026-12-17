"""Tone captures in waveod Studio (waveod_studio/tcap.py, the Pedal's protocol 25 calls, the page's calls): the
1184-byte record, the .tcap file, the CRC and magic checks, the protocol's 19-byte list entries and 1184-byte
records, the IR .wav export and the import through the webapp with a fake pedal.

    python tests/test_tcap.py
"""
import math
import os
import struct
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import i18n, irs, protocol as P, tcap, webapp     # noqa: E402
from waveod_studio.usb import htmidi                                 # noqa: E402

i18n.set_language('pt-BR')                          # the messages checked below are the Portuguese ones

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def taps(n=tcap.TAPS, peak=0.99):
    """a plausible capture: a fast decay, symmetric, scaled to a 0.99 peak in Q15 as the analysis writes it"""
    x = [math.exp(-k / 40.0) * math.cos(k * 0.35) for k in range(n)]
    top = max(abs(v) for v in x)
    return [int(round(v / top * peak * 32767)) for v in x]


def fields(name='MEU AMP', mode=tcap.STOMP, **kw):
    f = dict(magic=tcap.MAGIC, version=tcap.VERSION, mode=mode, taps_log2=tcap.TAPS_LOG2, reserved=0,
             source_id=0x00012345, source_name='Plexi 1987', name=name, reserved2=b'\0\0\0',
             level_db=-2.5, max_boost_db=6.25, max_cut_db=-4.5, sample_rate=44100, crc32=0, source_on=1,
             reserved3=b'\0\0\0', source_knobs=[float(k) for k in range(15)], reserved4=b'\0' * 28,
             taps=taps())
    f.update(kw)
    return f


# ---------------------------------------------------------------- the wire, faked (usb/htmidi.py's framing)

class FakePedalWire:
    """a transport that answers protocol 25 the way src/editor/wv_tcap_msgs.c does, and records what it was asked
    for: send(sysex) / receive(), like usb/htmidi.Port"""

    name = 'fake'

    def __init__(self, reply):
        self.make = reply
        self.rx = []
        self.pending = []
        self.sent = []                              # (cmd, payload) of every request, decoded
        self.r = htmidi.Reassembler()

    def send(self, sysex):
        m = self.r.feed(sysex)
        if not m:
            return
        _, cmd, payload = m
        self.sent.append((cmd, payload))
        body = self.make(cmd, payload)
        if body is not None:
            self.pending += htmidi.packets(htmidi.message(cmd, body), htmidi.FLAG_DATA)

    def receive(self):
        out, self.pending = self.pending, []
        return out

    def close(self):
        pass


class Bank:
    """the 50 slots as the firmware keeps them: 1184-byte records, the ones passing magic, version and CRC"""

    def __init__(self, records=None):
        self.slots = list(records or [None] * tcap.SLOTS)
        self.writes = []
        self.deletes = []
        self.fail_delete = False                    # a pedal whose flash refuses the tombstone (-11)

    def list_reply(self):
        out = bytearray()
        for rec in self.slots:
            e = bytearray(tcap.ENTRY)
            if rec:
                e[0], e[1] = 1, rec[tcap.OFF_MODE]
                e[2:2 + tcap.NAME_LEN] = rec[tcap.OFF_NAME:tcap.OFF_NAME + tcap.NAME_LEN]
            out += e
        return bytes(out)

    def answer(self, cmd, payload):
        if cmd == P.TCAP_LIST:
            return self.list_reply()
        if cmd == P.TCAP_READ:
            slot, = struct.unpack_from('<I', payload)
            rec = self.slots[slot] if slot < tcap.SLOTS else None
            return struct.pack('<II', slot, len(rec) if rec else 0) + (rec or b'')
        if cmd == P.TCAP_WRITE:
            slot, n = struct.unpack_from('<II', payload)
            rec, err = payload[8:8 + n], 0
            if slot >= tcap.SLOTS:
                err = -10
            elif n != tcap.RECORD or not tcap.valid(rec)[0]:
                err = -12
            else:
                self.slots[slot] = rec
                self.writes.append((slot, rec))
            return struct.pack('<Ii', slot, err)
        if cmd == P.TCAP_DELETE:                        # as wv_tcap_msgs.c's tcap_forget: -10, -11 or 0
            slot, = struct.unpack_from('<I', payload)
            err = 0
            if slot >= tcap.SLOTS:
                err = -10
            elif self.fail_delete:
                err = -11                               # the flash refused the tombstone
            else:
                self.slots[slot] = None
                self.deletes.append(slot)
            return struct.pack('<Ii', slot, err)
        return None


def wire(bank):
    return FakePedalWire(bank.answer)


def main():
    tmp = tempfile.mkdtemp(prefix='wvtcap_')

    # ---------------------------------------------------------------- the record
    rec = tcap.pack(fields())
    check(len(rec) == tcap.RECORD == P.TCAP_RECORD == 1184, 'a record is %d bytes' % len(rec))
    check(rec[:4] == b'TCAP' and rec[4:8] == bytes([1, tcap.STOMP, 9, 0]), 'magic, version, mode, taps_log2 at +0')
    f = tcap.unpack(rec)
    check(f['name'] == 'MEU AMP' and f['source_name'] == 'Plexi 1987' and f['source_id'] == 0x12345 and
          f['mode'] == tcap.STOMP and f['sample_rate'] == 44100 and f['source_on'] == 1 and
          abs(f['level_db'] + 2.5) < 1e-6 and abs(f['max_boost_db'] - 6.25) < 1e-6 and
          abs(f['max_cut_db'] + 4.5) < 1e-6 and f['source_knobs'] == [float(k) for k in range(15)],
          'the header reads back: %s' % {k: f[k] for k in ('name', 'source_name', 'level_db', 'max_cut_db')})
    check(f['taps'] == taps(), 'the 512 taps read back exactly')
    check(tcap.pack(f) == rec, 'packing the fields it gave: the same 1184 bytes (CRC included)')
    check(rec == tcap.pack(dict(f, name='MEU AMP')), 'the .tcap is the record byte for byte')
    check(tcap.taps_ms() == 512 * 1000.0 / 44100, 'the FIR is %.1f ms' % tcap.taps_ms())
    check(tcap.default_name('a/b/Meu Plexi.tcap') == 'Meu Plexi' and tcap.default_name('x') == 'x',
          'the name a .tcap suggests: its file name')
    check(tcap.default_name('nome muito comprido para o pedal.tcap') == 'nome muito compri',
          'cut to the 17 characters the record keeps')

    # 17 characters fit with no NUL; a longer name is cut, not refused
    f17 = tcap.pack(dict(fields(), name='ABCDEFGHIJKLMNOPQ'))
    check(len(tcap.unpack(f17)['name']) == 17, 'a full 17-character name is kept, no NUL')

    # ---------------------------------------------------------------- the refusals
    def refused(data, why):
        try:
            tcap.unpack(data)
            return check(False, 'refused: %s' % why)
        except ValueError as e:
            check(True, 'refused: %s (%s)' % (why, e))

    bad = bytearray(rec)
    bad[tcap.HEADER + 100] ^= 0x01                              # one tap
    refused(bytes(bad), 'a flipped tap fails the CRC')
    bad = bytearray(rec)
    bad[tcap.OFF_NAME] ^= 0x20                                  # a byte the CRC covers
    refused(bytes(bad), 'a changed name fails the CRC')
    refused(b'TCAD' + rec[4:], 'a bad magic')
    refused(rec[:4] + bytes([2]) + rec[5:], 'a version this Studio does not know')
    refused(rec[:6] + bytes([8]) + rec[7:], 'another tap count')
    refused(rec[:5] + bytes([3]) + rec[6:], 'a mode the format does not have')
    refused(rec[:tcap.RECORD - 1], 'a short file')
    bad = bytearray(rec)
    bad[4:8] = bytes([1, 0, 9, 0])
    refused(bytes(bad), 'the CRC covers the mode too')
    ok, why = tcap.valid(rec)
    check(ok and why == '' and tcap.valid(rec[:10])[0] is False, 'valid(): True, or why not')

    # a record the pedal would store: its reserved bytes zeroed and its own magic, version and tap count
    odd = tcap.pack(dict(fields(), reserved=9, reserved2=b'\1\2\3', reserved4=b'\7' * 28, taps_log2=7))
    check(odd[6] == tcap.TAPS_LOG2 and odd[7] == 0 and odd[0x2d:0x30] == b'\0\0\0' and odd[0x84:0xa0] == b'\0' * 28,
          'pack() writes the record tcap_put would store (reserved zeroed, tap count forced)')
    check(tcap.valid(odd)[0], 'and its CRC covers that')

    # ---------------------------------------------------------------- the protocol (protocol 25)
    bank = Bank()
    bank.slots[3] = rec
    port = wire(bank)
    pedal = P.Pedal(transport=port)
    slots = pedal.tcap_list()
    check(len(slots) == 50 and slots[3] == dict(slot=3, used=True, mode=tcap.STOMP, name='MEU AMP') and
          not slots[0]['used'] and slots[0]['name'] == '' and slots[0]['mode'] == 0,
          'the list: 50 entries, slot 4 used with its mode and name')
    check(port.sent[-1] == (P.TCAP_LIST, b''), 'the list is asked with no payload')
    check(len(bank.list_reply()) == P.TCAP_ENTRY * 50 == 950, 'the answer is 950 bytes (%d per entry)' % P.TCAP_ENTRY)
    got = pedal.tcap_read(3)
    check(got == rec, 'a read returns the 1184-byte record, byte for byte')
    check(port.sent[-1] == (P.TCAP_READ, struct.pack('<I', 3)), 'a read sends the slot as one word')
    check(pedal.tcap_read(4) is None, 'an empty slot: None (the pedal sends n = 0)')
    for reply, why in ((struct.pack('<II', 9, tcap.RECORD) + rec, 'an answer for another slot'),
                       (b'\0\0\0\0', 'a four-byte answer'),
                       (struct.pack('<II', 3, tcap.RECORD) + rec[:100], 'a short record')):
        other = P.Pedal(transport=FakePedalWire(lambda cmd, payload, body=reply: body if cmd == P.TCAP_READ else None))
        check(other.tcap_read(3) is None, '%s: None' % why)
    try:
        pedal.tcap_read(70)
        check(False, 'a slot past the bank is refused here, not asked for')
    except P.PedalError as e:
        check('50' in str(e), 'a slot past the bank is refused here, not asked for: %s' % e)
    pedal.tcap_write(5, rec)
    check(bank.slots[5] == rec and port.sent[-1][0] == P.TCAP_WRITE and
          port.sent[-1][1] == struct.pack('<II', 5, tcap.RECORD) + rec,
          'a write carries the slot, n = 1184 and the record')
    try:
        pedal.tcap_write(3, rec[:100])
        check(False, 'a write of a short record is refused here')
    except P.PedalError as e:
        check('1184' in str(e), 'a write of a short record is refused here: %s' % e)
    try:
        pedal.tcap_write(60, rec)
        check(False, 'a write past the bank is refused here')
    except P.PedalError as e:
        check('50' in str(e), 'a write past the bank is refused here: %s' % e)

    # deleting a slot: one word asked, the slot and its error answered, the record gone from the bank (the pedal
    # writes a tombstone: after its next start-up the slot is still empty)
    bank.slots[6] = rec
    before = len(port.sent)
    pedal.tcap_delete(6)
    check(port.sent[before:] == [(P.TCAP_DELETE, struct.pack('<I', 6))],
          'a delete asks for the slot in one 4-byte word (a 4-byte payload, an 8-byte answer)')
    check(bank.deletes == [6] and bank.slots[6] is None, 'the fake pedal dropped the record, as tcap_delete does')
    check(pedal.tcap_list()[6]['used'] is False, 'the list says the slot is empty afterwards')
    check(pedal.tcap_read(6) is None, 'and a read gives nothing')
    try:
        pedal.tcap_delete(60)
        check(False, 'a delete past the bank is refused here')
    except P.PedalError as e:
        check('50' in str(e), 'a delete past the bank is refused here, never asked for: %s' % e)
    # the pedal's own -10 (a slot it does not have) and -11 (its flash refused) come back as its message
    bad_bank = Bank()
    bad_bank.slots[2] = rec
    p3 = P.Pedal(transport=wire(bad_bank))
    bad_bank.fail_delete = True
    try:
        p3.tcap_delete(2)
        check(False, 'a pedal whose flash refuses the delete: its message comes back')
    except P.PedalError as e:
        check('flash' in str(e).lower() or 'grava' in str(e).lower(),
              'a pedal whose flash refuses the delete: its message comes back (%s)' % e)
    check(bad_bank.slots[2] == rec and not bad_bank.deletes, 'and the record is still there')
    # an answer about another slot says so (it is not a "-0" error and not a silent success)
    other = P.Pedal(transport=FakePedalWire(lambda cmd, payload: struct.pack('<Ii', 9, 0)
                                            if cmd == P.TCAP_DELETE else None))
    try:
        other.tcap_delete(2)
        check(False, 'an answer about another slot is refused')
    except P.PedalError as e:
        check('9' in str(e) and '-0' not in str(e), 'an answer about another slot is refused: %s' % e)
    # a short answer (a pedal that is not waveod) is refused, not unpacked off the end
    short = P.Pedal(transport=FakePedalWire(lambda cmd, payload: b'\0\0' if cmd == P.TCAP_DELETE else None))
    try:
        short.tcap_delete(2)
        check(False, 'a two-byte answer is refused')
    except P.PedalError as e:
        check(True, 'a two-byte answer is refused: %s' % str(e).splitlines()[0])

    # the pedal's own refusals come back as its message
    bad_bank = Bank()
    bad_bank.slots[2] = rec
    p2 = P.Pedal(transport=wire(bad_bank))
    bad_rec = bytearray(rec)
    bad_rec[tcap.HEADER] ^= 0xff
    try:
        p2.tcap_write(2, bytes(bad_rec))                 # the Studio checks it first: no round trip
        check(False, 'a damaged record never reaches the pedal')
    except (P.PedalError, ValueError) as e:
        check(True, 'a damaged record never reaches the pedal (%s)' % str(e).splitlines()[0])
    check(not bad_bank.writes, 'nothing written')

    # ---------------------------------------------------------------- the IR .wav export
    path = os.path.join(tmp, 'capture.wav')
    info = tcap.write_wav(path, rec)
    w = irs.read_wav(path)
    check((w['rate'], w['channels'], w['bits'], w['fmt'], w['frames']) == (44100, 1, 16, 'PCM', 512),
          'the .wav: 44.1 kHz mono 16-bit PCM, %d samples' % w['frames'])
    check(all(abs(v - t / 32768.0) < 1e-9 for v, t in zip(w['samples'], tcap.unpack(rec)['taps'])),
          'its samples are the record\'s taps at the record\'s scale (Q15), to the last bit')
    check(abs(info['peak_db'] - 20 * math.log10(max(abs(t) for t in tcap.unpack(rec)['taps']) / 32768)) < 1e-6 and
          info['samples'] == 512 and info['ms'] == tcap.taps_ms(), 'what it says of itself: peak, samples, ms')
    # the .wav is always 44.1 kHz, whatever the header claims: the Clone block does not resample
    odd_rate = tcap.pack(dict(tcap.unpack(rec), sample_rate=48000))
    info = tcap.write_wav(path, odd_rate)
    w = irs.read_wav(path)
    check(w['rate'] == 44100 and info['ms'] == tcap.taps_ms() and abs(info['ms'] - 11.61) < 0.01,
          'a record that says 48 kHz: the .wav and its ms are the pedal\'s 44.1 kHz (%s Hz, %.2f ms)'
          % (w['rate'], info['ms']))
    info = tcap.write_wav(path, rec)

    x, conv = irs.convert(path)                            # what the IR screen makes of it
    check(len(x) == irs.SAMPLES and not conv['cut'] and not conv['resampled'] and
          abs(x[0] * irs.FULL - tcap.unpack(rec)['taps'][0] * 256) < 2,
          'the IR screen imports it: 1024 samples (zero-padded), the same scale (tap x 256 of 2^23)')
    empty = os.path.join(tmp, 'empty.tcap')
    open(empty, 'wb').close()

    # ---------------------------------------------------------------- the webapp's calls (a fake pedal)
    webapp.Api._watch = lambda self: None
    api = webapp.Api()
    api._pedal = P.Pedal(transport=port)                         # the real Pedal on the fake wire
    api._ask_path = lambda save, types, kind, name='', many=False: where.get('path')
    where = {}

    lst = api.tcaps()
    check(len(lst) == 50 and lst[3]['used'] and lst[3]['name'] == 'MEU AMP' and lst[3]['mode_text'] and
          not lst[0]['used'], 'tcaps(): 50 slots with the mode in words (%s)' % lst[3]['mode_text'])
    detail = api.tcap_slot(3)
    check(detail['name'] == 'MEU AMP' and detail['source_name'] == 'Plexi 1987' and detail['taps'] == 512 and
          len(detail['samples']) == 512 and detail['mode_text'], 'tcap_slot(): the record\'s fields and its FIR')
    check(api.tcap_slot(0) is None, 'tcap_slot(): None for an empty slot')

    where['path'] = os.path.join(tmp, 'exported.tcap')
    r = api.tcap_export(3)
    check(open(where['path'], 'rb').read() == rec and r['file'] == 'exported.tcap',
          'tcap_export(): the record as it is, 1184 bytes')
    where['path'] = os.path.join(tmp, 'exported.wav')
    r = api.tcap_export_wav(3)
    check(os.path.getsize(where['path']) == 44 + 1024 and r['file'] == 'exported.wav' and r['samples'] == 512,
          'tcap_export_wav(): a 512-sample IR .wav')
    # the name the dialog suggests is one Windows takes (the record's own 17 characters may not be)
    bank.slots[11] = tcap.pack(dict(tcap.unpack(rec), name='A/B\\C:D*E'))
    where['asked'] = ''
    ask = api._ask_path = lambda save, types, kind, name='', many=False: where.update(asked=name) or where['path']
    where['path'] = os.path.join(tmp, 'asked.tcap')
    r = api.tcap_export(11)
    check(not any(c in where['asked'] for c in '/\\:*?"<>|') and where['asked'].endswith('.tcap'),
          'the suggested file name is one Windows takes: %s' % where['asked'])
    api._ask_path = ask
    named = os.path.join(tmp, 'named.wav')                  # the path given: no dialog
    r = api.tcap_export_wav(3, named)
    check(os.path.exists(named) and r['file'] == 'named.wav', 'tcap_export_wav(path): the file the caller named')
    try:
        api.tcap_export(4)
        check(False, 'exporting an empty slot is refused')
    except RuntimeError as e:
        check('vazio' in str(e) or 'empty' in str(e), 'exporting an empty slot is refused: %s' % e)

    # a .tcap picked: validated and shown, nothing written
    where['path'] = os.path.join(tmp, 'exported.tcap')
    writes = len(bank.writes)
    f = api.pick_tcap()
    check(f['file'] == 'exported.tcap' and f['name'] == 'MEU AMP' and f['mode_text'] and
          len(f['samples']) == 512 and len(bank.writes) == writes, 'pick_tcap(): the file checked, nothing written')
    where['path'] = os.path.join(tmp, 'exported.tcap')
    lst = api.tcap_import(9, where['path'], 'NOVO NOME')
    check(bank.slots[9] is not None and tcap.unpack(bank.slots[9])['name'] == 'NOVO NOME' and
          tcap.unpack(bank.slots[9])['taps'] == taps() and lst[9]['name'] == 'NOVO NOME',
          'tcap_import(): written under the name the sheet chose, the taps kept, the list back')
    check(tcap.valid(bank.slots[9])[0], 'the record it wrote passes the pedal\'s own check (CRC recomputed)')

    # what the pedal would refuse, refused before it is written
    bad = os.path.join(tmp, 'bad.tcap')
    open(bad, 'wb').write(bytes(bad_rec))
    where['path'] = bad
    try:
        api.tcap_import(10, bad, 'X')
        check(False, 'an invalid .tcap is refused')
    except RuntimeError as e:
        check('CRC' in str(e) or 'crc' in str(e).lower(), 'an invalid .tcap is refused: %s' % e)
    check(bank.slots[10] is None, 'and nothing was written')
    where['path'] = os.path.join(tmp, 'nope.tcap')
    try:
        api.pick_tcap()
        check(False, 'a file that is not there is refused')
    except RuntimeError as e:
        check(True, 'a file that is not there is refused: %s' % e)

    print('%d failed' % failed)
    return 1 if failed else 0


def test_tcap():
    """pytest's way in (the repo's tests are scripts: python tests/test_tcap.py)"""
    assert main() == 0


if __name__ == '__main__':
    sys.exit(main())
