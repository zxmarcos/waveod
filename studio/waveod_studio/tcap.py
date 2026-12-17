"""Tone captures (src/fw/tcap_format.h, docs/tone_capture.md): the 1184-byte record the pedal's 50-slot bank keeps,
the .tcap file (that record as it is) and the FIR as an IR .wav the IRs screen can import.

    from waveod_studio import tcap
    data = tcap.load('capture.tcap')            # the record, its magic, version, tap count and CRC checked
    f = tcap.unpack(data)                       # its fields and its 512 taps
    tcap.write_wav('capture.wav', data)         # the taps as an IR .wav

The record is the header (160 bytes, packed: no padding) followed by TCAP_TAPS int16 little-endian taps:

  +0x000 char magic[4] "TCAP"             +0x030 f32 level_db
  +0x004 u8 version 1                     +0x034 f32 max_boost_db
  +0x005 u8 mode (0 GUIT, 1 STOMP, 2 AMP) +0x038 f32 max_cut_db
  +0x006 u8 taps_log2 9                   +0x03C u32 sample_rate
  +0x007 u8 reserved                      +0x040 u32 crc32
  +0x008 u32 source_id                    +0x044 u8 source_on
  +0x00C char source_name[16]             +0x045 u8 reserved3[3]
  +0x01C char name[17]                    +0x048 f32 source_knobs[15]
  +0x02D u8 reserved2[3]                  +0x084 u8 reserved4[28]

The CRC-32 (zlib's, as fw/crc32.h) covers the header without its crc32 field, then the taps. The taps are the
minimum-phase FIR the capture measured at a 0.99 peak and the scale 2^-15 (engine/tonecap_block.c): the Clone block
convolves them as they are, tap 0 first, so the .wav carries them unshifted, unnormalised and with the same polarity.

A capture whose mode is Guitar (0) has no source model: source_id 0, source_on 0, its 15 knobs zero, and its
source_name is the instrument's label (the target that was measured).
"""
import math
import os
import struct
import zlib

from waveod_studio.i18n import tr

MAGIC = b'TCAP'
VERSION = 1
GUIT, STOMP, AMP = range(3)             # enum tcap_mode
TAPS, TAPS_LOG2 = 512, 9
RATE = 44100
HEADER = 160
TAP_BYTES = TAPS * 2
RECORD = HEADER + TAP_BYTES             # 1184: what the bank stores and the protocol moves
NAME_LEN, SOURCE_NAME_LEN, KNOBS = 17, 16, 15
EXT = '.tcap'                            # the file: the record as it is
SLOTS, ENTRY = 50, 2 + NAME_LEN          # the bank (fw/tcap_store.h) and one list entry (protocol 25)

# the header's offsets where code reads a record in place (the tests and a list entry)
OFF_MODE, OFF_NAME, OFF_CRC, OFF_KNOBS = 0x05, 0x1C, 0x40, 0x48

# the header up to the knobs, then the 15 floats and the tail: the C struct packed (no padding), 160 bytes in all
FORMAT = '<4sBBBB I 16s 17s 3s fff I I B 3s'
FIELDS = ('magic', 'version', 'mode', 'taps_log2', 'reserved', 'source_id', 'source_name', 'name', 'reserved2',
          'level_db', 'max_boost_db', 'max_cut_db', 'sample_rate', 'crc32', 'source_on', 'reserved3')
assert struct.calcsize(FORMAT) == OFF_KNOBS

MODES = (GUIT, STOMP, AMP)


def _text(raw):
    """a char[] of the header as text: latin-1 (the pedal's own), cut at the first NUL"""
    return raw.split(b'\0')[0].decode('latin-1')


def _bytes(text, n):
    """a name as the 17 or 16 bytes the header holds (latin-1, cut, NUL-padded)"""
    return str(text).encode('latin-1', 'replace')[:n].ljust(n, b'\0')


def _crc(header, taps):
    """tcap_crc: the header without its crc32 field, then the taps"""
    return zlib.crc32(header[:OFF_CRC] + header[OFF_CRC + 4:HEADER] + taps) & 0xffffffff


def unpack(data):
    """a record's fields and its taps (a dict: the fields above, `taps` a list of 512 ints); ValueError when it is
    not a capture this Studio writes (the file's own reason, in the language of the moment)"""
    ok, why = valid(data)
    if not ok:
        raise ValueError(why)
    f = dict(zip(FIELDS, struct.unpack_from(FORMAT, data)))
    f['source_knobs'] = list(struct.unpack_from('<%df' % KNOBS, data, OFF_KNOBS))
    f['magic'], f['source_name'], f['name'] = _text(f['magic']), _text(f['source_name']), _text(f['name'])
    f['taps'] = list(struct.unpack_from('<%dh' % TAPS, data, HEADER))
    f['bytes'] = RECORD
    return f


def valid(data, file=''):
    """(True, '') or (False, why): the record's size, magic, version, tap count and CRC, as tcap_get checks them.
    `file`: the name the message starts with (a file the user picked)"""
    data = bytes(data or b'')
    lead = '%s: ' % file if file else ''
    if len(data) < RECORD:
        return False, lead + tr('py.tcap_short', size=len(data), need=RECORD)
    magic, version, taps_log2 = data[:4], data[4], data[6]
    if magic != MAGIC:
        return False, lead + tr('py.tcap_magic')
    if version != VERSION:
        return False, lead + tr('py.tcap_version', version=version)
    if taps_log2 != TAPS_LOG2:
        return False, lead + tr('py.tcap_taps', taps=1 << taps_log2 if taps_log2 < 24 else 0, log=taps_log2)
    if data[5] not in MODES:                    # 0 GUIT, 1 STOMP, 2 AMP: the block runs nothing else
        return False, lead + tr('py.tcap_mode', mode=data[5])
    crc, = struct.unpack_from('<I', data, OFF_CRC)
    if crc != _crc(data[:HEADER], data[HEADER:RECORD]):
        return False, lead + tr('py.tcap_crc')
    return True, ''


def pack(f):
    """the bytes tcap_put would store for `f` (unpack's dict, or one built by hand): the magic, version, tap count
    and the reserved bytes as the firmware forces them, the name and source_name in their characters, and the CRC
    computed over the result. The mode of a dict built by hand folds to the three the format has: unread records are
    refused by valid(), and a record comes here already checked"""
    taps = f.get('taps') or []
    if isinstance(taps, (bytes, bytearray)):
        taps_b = bytes(taps)[:TAP_BYTES].ljust(TAP_BYTES, b'\0')
    else:
        if len(taps) != TAPS:
            raise ValueError(tr('py.tcap_taps_need', n=len(taps), need=TAPS))
        taps_b = struct.pack('<%dh' % TAPS, *(max(-32768, min(32767, int(round(v)))) for v in taps))
    knobs = f.get('source_knobs') or [0.0] * KNOBS
    head = struct.pack(FORMAT, MAGIC, VERSION, int(f.get('mode', 0)) % 3, TAPS_LOG2, 0,
                       int(f.get('source_id', 0)) & 0xffffffff, _bytes(f.get('source_name', ''), SOURCE_NAME_LEN),
                       _bytes(f.get('name', ''), NAME_LEN), b'\0\0\0',
                       float(f.get('level_db', 0.0)), float(f.get('max_boost_db', 0.0)),
                       float(f.get('max_cut_db', 0.0)), int(f.get('sample_rate') or RATE), 0,
                       1 if f.get('source_on') else 0, b'\0\0\0') + \
           struct.pack('<%df' % KNOBS, *[float(v) for v in list(knobs)[:KNOBS]] + [0.0] * max(0, KNOBS - len(knobs))) + \
           b'\0' * 28
    return head[:OFF_CRC] + struct.pack('<I', _crc(head, taps_b)) + head[OFF_CRC + 4:] + taps_b


def load(path):
    """a .tcap file's record, checked (ValueError with the file's name and why it is not a capture)"""
    with open(path, 'rb') as f:
        data = f.read()
    ok, why = valid(data, os.path.basename(path))
    if not ok:
        raise ValueError(why)
    return bytes(data[:RECORD])


def taps_ms():
    """the FIR's length in ms (11.6). Always the pedal's 44.1 kHz: the Clone block does not resample, whatever the
    header's sample_rate says."""
    return TAPS * 1000.0 / RATE


def default_name(path):
    """the name a .tcap or a slot suggests: its file's, in the 17 characters the record keeps"""
    return os.path.splitext(os.path.basename(path))[0].encode('latin-1', 'replace').decode('latin-1')[:NAME_LEN]


# ---------------------------------------------------------------------- the FIR as an IR .wav
def write_wav(path, record):
    """the record's 512 taps as an IR .wav for the IRs screen: 44.1 kHz, mono, 16-bit PCM, the taps as they are
    (Q15, no shift, no normalisation, the same polarity). The IR screen zero-pads them to its 1024-sample slot,
    which is the same filter: a FIR with a shorter tail. The record's level_db is not applied here (the Clone
    block's Volume knob carries it), so the .wav is the curve, not the loudness.
    dict(samples, ms, peak, peak_db)"""
    f = unpack(record)                       # the record's own rate is 44.1 kHz: the IR slot's
    pcm = struct.pack('<%dh' % TAPS, *f['taps'])
    head = struct.pack('<4sI4s4sIHHIIHH4sI', b'RIFF', 36 + len(pcm), b'WAVE', b'fmt ', 16, 1, 1, RATE,
                       RATE * 2, 2, 16, b'data', len(pcm))
    with open(path, 'wb') as fh:
        fh.write(head + pcm)
    peak = max((abs(v) for v in f['taps']), default=0) / 32768.0
    return dict(samples=TAPS, ms=taps_ms(), peak=peak,
                peak_db=20 * math.log10(peak) if peak > 0 else -999.0)
