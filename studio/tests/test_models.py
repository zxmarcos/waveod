"""Which pedal and which model (waveod_studio/models.py, webapp.Api): the model suggested by a port's name or by the
firmware, the user's correction kept per port, two pedals plugged in and the switch between them, and firmware files
refused for the other model; the QME-100's HTFW files read and checked. No pedal needed.

    python tests/test_models.py
"""
import os
import struct
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))

from waveod_studio import i18n, models as M, protocol as P, webapp      # noqa: E402
from waveod_studio.usb import qmeupdate as U                            # noqa: E402

i18n.set_language('en')
failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


# ---------------------------------------------------------------- the suggestion from a port's name
for name, want in (('Matribox II', M.QME100), ('Matribox II MIDI', M.QME100), ('2- Matribox II', M.QME100),
                   ('Matribox II PRO', M.QME200), ('Matribox II PRO MIDI', M.QME200), ('3- Matribox II PRO', M.QME200),
                   ('QME-200', M.QME200), ('QME-100 boot', M.QME100), ('Sonicake', None), ('IAC Driver Bus 1', None)):
    check(M.from_port(name) == want, 'port %r suggests %s' % (name, want))
check(M.resolve('Matribox II PRO', 'QME-100') == (M.QME100, M.SOURCE_FIRMWARE, M.QME100),
      'what the firmware reports wins over the port name')
check(M.resolve('Matribox II', None, M.QME200) == (M.QME200, M.SOURCE_USER, M.QME100),
      "the user's choice wins, the suggestion is kept beside it")
check(M.is_pedal_port('2- Matribox II') and not M.is_pedal_port('IAC Driver Bus 1'), 'pedal ports told from others')


# ---------------------------------------------------------------- HTFW files (QME-100)
def htfw(device=b'QME-100', break_section=False):
    """a small HTFW file with four sections, every CRC right (or the second section's wrong)"""
    bodies = [b'\x11' * 100, b'\x22' * 60, b'\x33' * 40, b'\x44' * 20]
    table, off = b'', 0
    for k, (kind, flash) in enumerate(((0x00, 0x20000), (0x01, 0x700000), (0x02, 0x4E0000), (0x10, 0x500000))):
        crc = U.crc16_modbus(bodies[k]) ^ (1 if break_section and k == 1 else 0)
        table += struct.pack('>H', crc) + struct.pack('<BBIII', 0, kind, flash, off, len(bodies[k]))
        off += len(bodies[k])
    body = b''.join(bodies)
    hdr = bytearray(0x78)
    hdr[:4] = b'HTFW'
    struct.pack_into('<H', hdr, 6, 1)
    struct.pack_into('<I', hdr, 8, 0x78 + len(body))
    hdr[0x0C:0x0C + len(device)] = device
    hdr[0x1C:0x20] = b'V\x01\x03\x00'
    struct.pack_into('<I', hdr, 0x24, len(body))
    hdr[0x38:0x78] = table
    data = bytes(hdr) + body
    return data[:4] + struct.pack('>H', U.crc16_modbus(data[6:])) + data[6:]


tmp = tempfile.mkdtemp()
path100 = os.path.join(tmp, 'QME-100_test.bin')
open(path100, 'wb').write(htfw())
img = U.load_any(path100)
check(isinstance(img, U.HtfwImage) and img.device == M.QME100 and img.version == 'V1.3.0' and
      img.flash[3] == 0x500000, 'HTFW read: %s %s, sections at %s' % (img.device, img.version,
                                                                     [hex(f) for f in img.flash.values()]))
for bad, what in ((htfw(break_section=True), 'a section CRC'), (htfw()[:-1] + b'\0', 'the header CRC')):
    p = os.path.join(tmp, 'bad.bin')
    open(p, 'wb').write(bad)
    try:
        U.load_any(p)
        check(False, 'a broken HTFW refused (%s)' % what)
    except U.FirmwareError as e:
        check(True, 'a broken HTFW refused (%s): %s' % (what, e))


# ---------------------------------------------------------------- the updater refuses another pedal's bootloader
class FakeImg:
    device = M.QME200
    version = 'V122'
    sections = {loc: b'\0' * 64 for loc in U.ORDER}


sent = []
up = U.Updater(FakeImg(), sent.append)
reply = bytearray(0x27)
reply[:4] = b'\xf0\x7e\x48\x01'
reply[4:11] = b'QME-100'
reply[0x24], reply[0x25] = 0x0B, 0x04
reply[-1] = 0xF7
up.start()
up.on_message(bytes(reply))
check(up.failed and 'QME-100' in up.error and not any(m[3] == 0x04 for m in sent),
      "a QME-100 bootloader answering a QME-200 file: stopped before any data (%s)" % up.error)


# ---------------------------------------------------------------- two pedals, the switch, the model menu
class World:
    ports = ['Matribox II PRO', 'Matribox II']
    answers = {'Matribox II PRO': 'QME-200'}          # the QME-100 runs its original firmware: silent


class FakePedal:
    def __init__(self, port=None):
        if port not in World.ports:
            raise RuntimeError('MIDI port not found')
        self.name = port

    def __enter__(self):
        return self

    def close(self):
        pass

    def info(self):
        if self.name not in World.answers:
            raise P.NotWaveod('no answer')
        return dict(protocol=16, version='test', presets=240, active=0, modified=False, board=World.answers[self.name])


webapp.P.Pedal = FakePedal
webapp.htmidi.list_ports = lambda: (list(World.ports), list(World.ports))
prefs = {}
webapp.Api.prefs = lambda self: dict(prefs)
webapp.Api.set_prefs = lambda self, changes: prefs.update(changes)
webapp.SEARCH_S = webapp.RETRY_S = webapp.WATCH_S = 0.05


def wait(api, cond, s=3.0):
    t0 = time.time()
    while time.time() - t0 < s:
        st = api.status()
        if cond(st):
            return st
        time.sleep(0.02)
    return api.status()


api = webapp.Api()
st = wait(api, lambda s: s['phase'] == 'connected')
check(st['phase'] == 'connected' and st['device'] == 'Matribox II PRO' and len(st['devices']) == 2,
      'two pedals plugged in: the first connected, both listed (%s)' % [d['name'] for d in st.get('devices', [])])
check(st['model'] == M.QME200 and st['model_source'] == M.SOURCE_FIRMWARE, 'its model from the firmware: %s (%s)' % (
    st['model'], st['model_source']))
other = [d for d in st['devices'] if d['name'] == 'Matribox II'][0]
check(other['model'] == M.QME100 and other['source'] == M.SOURCE_PORT, 'the other one suggested by its port: %s' % other)

api.select_device('Matribox II')
st = wait(api, lambda s: s['device'] == 'Matribox II' and s['phase'] == 'silent')
check(st['phase'] == 'silent' and st['model'] == M.QME100, 'switched: the Matribox II, silent (original firmware), %s'
      % st['model'])
check(prefs.get('device') == 'Matribox II', 'the pick is kept for the next start')

info = api.firmware_info(path100)
check(info['device'] == M.QME100 and 'does not write updates' in info['problem'],
      'a QME-100 file for the QME-100: shown, not written by the Studio (%s)' % info['problem'][:60])
fw200 = os.path.join(HERE, '..', '..', 'blobs', 'QME-200_FW_USB_V1.2.2.bin')
if os.path.exists(fw200):
    info = api.firmware_info(fw200)
    check('is for the QME-200' in info['problem'], 'a QME-200 file for the QME-100: refused (%s)' % info['problem'][:70])
    try:
        api.update_firmware(fw200)
        check(False, 'update_firmware refuses it too')
    except RuntimeError as e:
        check('QME-200' in str(e), 'update_firmware refuses it too')

api.set_model('Matribox II', M.QME200)
st = api.status()
check(st['model'] == M.QME200 and st['model_source'] == M.SOURCE_USER and st['model_suggested'] == M.QME100,
      'the user corrects the model: %s (suggested %s)' % (st['model'], st['model_suggested']))
check(prefs.get('models') == {'Matribox II': M.QME200}, 'the correction is kept per port')
api.set_model('Matribox II', None)
check(api.status()['model'] == M.QME100, 'back to the suggestion')

World.ports = ['Matribox II PRO']
api.select_device('Matribox II PRO')
st = wait(api, lambda s: s['phase'] == 'connected' and len(s['devices']) == 1)
check(st['phase'] == 'connected' and len(st['devices']) == 1, 'one pedal unplugged: the list follows')
api._closing = True

print('\n%s' % ('all ok' if not failed else '%d FAILED' % failed))
sys.exit(1 if failed else 0)
