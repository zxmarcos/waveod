"""Pack waveod for the QME-100 (Sonicake Matribox II) into its update file format, HTFW (docs/qme100.md).

    python tools/mkfw_qme100.py QME100_BASE.bin OUT.bin [--elf build/fw-qme100/waveod.elf]
                                [--library PORTED.bin] [--qme200 blobs/QME-200_FW_USB_V1.2.2.bin]

QME100_BASE.bin is the QME-100's own update file (QME-100_FW_USB_V1.3.0.bin, from Sonicake: it is not in this
repository). The result keeps its header and its cabinet IRs and factory presets as they are, and replaces:
  - section 0 (flash 0x20000): waveod built for the QME-100 (cmake --preset fw-qme100), its drum pack, and at
    0x260000 the factory presets waveod plays (the QME-200's 120, fw/flash_map.h FLASH_FACTORY_BANK);
  - section 3 (flash 0x500000): the effect library, the stock effects on waveod's ports plus waveod's own effects,
    taken from section 1 of a QME-200 file made by tools/portfw.py (--library; default: made here from --qme200);
    the QME-100's original library is a set of fixed-linked blobs waveod cannot load.

HTFW (all CRCs are CRC-16/MODBUS, stored big-endian):
    0x00 "HTFW"   0x04 CRC of everything from 0x06   0x08 u32 file size   0x0C device "QME-100"
    0x1C 'V' major minor patch   0x24 u32 size after the header   0x38 4 x {CRC, u8, u8 type, u32 flash address,
    u32 offset, u32 size}   0x78 the sections (offsets count from 0x78)
The sections keep their flash addresses, order and types: the QME-100's bootloader is not known, so nothing it
might check is changed. Nothing here talks to a pedal; installing the file is the QME-100 updater's job, and only
after a recovery path is known (docs/qme100.md).
"""
import argparse
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import mkfw                                         # noqa: E402

FLASH_APP = 0x20000
FACTORY_BANK = 0x260000                             # src/fw/flash_map.h (WAVEOD_QME100)
FACTORY_SIZE = 0x28000                              # 120 presets, 3 per 4 KB sector
WV_LIBRARY = 0x2A0000                               # the app section must end below waveod's library
LIBRARY_AT, LIBRARY_MAX = 0x500000, 0x200000        # up to the cabinet IRs at 0x700000
SECTIONS = 4
APP, IRS, BANK, DSP = 0x00, 0x01, 0x02, 0x10        # the section types (the QME-200 updater's locations)


def crc16(data):
    c = 0xFFFF
    for b in data:
        c ^= b
        for _ in range(8):
            c = (c >> 1) ^ 0xA001 if c & 1 else c >> 1
    return c


def read_htfw(data):
    """(header bytes, [(type, flash, body)]) of a QME-100 update file, every CRC checked"""
    if data[:4] != b'HTFW' or len(data) < 0x78:
        sys.exit('não é um arquivo de atualização da QME-100 (HTFW)')
    if data[0x0C:0x13] != b'QME-100':
        sys.exit('o arquivo base não é da QME-100: %r' % data[0x0C:0x1C].split(b'\0')[0])
    if struct.unpack_from('>H', data, 4)[0] != crc16(data[6:]):
        sys.exit('CRC do cabeçalho não confere')
    secs = []
    for k in range(SECTIONS):
        crc, x, kind, flash, off, size = struct.unpack_from('>H', data, 0x38 + 16 * k) + \
            struct.unpack_from('<BBIII', data, 0x38 + 16 * k + 2)
        body = data[0x78 + off:0x78 + off + size]
        if crc != crc16(body):
            sys.exit('CRC da seção %d não confere' % k)
        secs.append([x, kind, flash, body])
    return bytearray(data[:0x78]), secs


def pack_htfw(header, secs):
    table, off = bytearray(), 0
    for x, kind, flash, body in secs:
        table += struct.pack('>H', crc16(body)) + struct.pack('<BBIII', x, kind, flash, off, len(body))
        off += len(body)
    body = b''.join(s[3] for s in secs)
    hdr = bytearray(header)
    struct.pack_into('<I', hdr, 0x24, len(body))
    struct.pack_into('<I', hdr, 0x08, 0x78 + len(body))
    hdr[0x38:0x78] = table
    out = bytes(hdr) + body
    return out[:4] + struct.pack('>H', crc16(out[6:])) + out[6:]


def ported_library(qme200, elf):
    """section 1 of a QME-200 file whose library runs waveod's ports (tools/portfw.py, built here)"""
    work = os.path.join(ROOT, 'work')
    os.makedirs(work, exist_ok=True)
    out = os.path.join(work, 'qme100_ports.bin')
    subprocess.run([sys.executable, os.path.join(HERE, 'portfw.py'), qme200, out, '--elf', elf], check=True)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('base', help="the QME-100's own update file (HTFW)")
    ap.add_argument('out')
    ap.add_argument('--elf', default=os.path.join(ROOT, 'build', 'fw-qme100', 'waveod.elf'))
    ap.add_argument('--qme200', default=os.path.join(ROOT, 'blobs', 'QME-200_FW_USB_V1.2.2.bin'),
                    help='the QME-200 file the factory presets and drum sounds come from')
    ap.add_argument('--library', help='a QME-200 file made by tools/portfw.py (default: made here)')
    a = ap.parse_args()

    header, secs = read_htfw(open(a.base, 'rb').read())
    kinds = [s[1] for s in secs]
    if kinds != [APP, IRS, BANK, DSP] or secs[0][2] != FLASH_APP or secs[3][2] != LIBRARY_AT:
        sys.exit('seções inesperadas no arquivo base: %s' % [(hex(s[1]), hex(s[2])) for s in secs])

    itcm, sdram, e = mkfw.elf_images(a.elf)
    syms = mkfw.symbols(e)
    if b'QME-100' not in e:
        sys.exit('%s não foi compilado para a QME-100 (cmake --preset fw-qme100)' % a.elf)
    _, q200 = mkfw.read_frmw(open(a.qme200, 'rb').read())
    sdram, drums = mkfw.add_drum_pack(sdram, syms, q200[0])
    app = bytearray(mkfw.mcu_section(itcm, sdram))
    if FLASH_APP + len(app) > FACTORY_BANK:
        sys.exit('a aplicação (%d bytes) passa de %#x, onde ficam os presets de fábrica' % (len(app), FACTORY_BANK))
    app += b'\xff' * (FACTORY_BANK - FLASH_APP - len(app))
    bank = q200[3][:FACTORY_SIZE]
    app += bank
    reach = (FLASH_APP + len(app) + mkfw.MAX_PACKET + 0xfff) & ~0xfff
    if reach > WV_LIBRARY:
        sys.exit('a seção da aplicação chegaria a %#x: apagaria a biblioteca do waveod em %#x' % (reach, WV_LIBRARY))
    secs[0][3] = bytes(app)

    ported = a.library or ported_library(a.qme200, mkfw_elf_qme200())
    _, psecs = mkfw.read_frmw(open(ported, 'rb').read())
    library = psecs[1]
    if len(library) > LIBRARY_MAX:
        sys.exit('a biblioteca de efeitos (%d bytes) não cabe nos %d bytes até os IRs' % (len(library), LIBRARY_MAX))
    secs[3][3] = library

    out = pack_htfw(header, secs)
    os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
    open(a.out, 'wb').write(out)
    check, _ = read_htfw(out)                       # read back: every CRC
    print('ITCM image  %7d bytes, SDRAM image %d bytes, drum pack %d bytes' % (len(itcm), len(sdram), drums))
    print('app section %7d bytes (factory presets at %#x), erases up to %#x' % (len(app), FACTORY_BANK, reach))
    print('library     %7d bytes at %#x (%d free before the IRs)' % (len(library), LIBRARY_AT,
                                                                   LIBRARY_MAX - len(library)))
    print('%s: %d bytes, HTFW for the QME-100, CRCs checked' % (a.out, len(out)))


def mkfw_elf_qme200():
    """portfw needs an application ELF only for its section 0, which is not used here: the QME-200 build if there
    is one, else this QME-100 build (the library does not depend on it)"""
    for p in (os.path.join(ROOT, 'build', 'fw', 'waveod.elf'), os.path.join(ROOT, 'build', 'fw-qme100', 'waveod.elf')):
        if os.path.exists(p):
            return p
    sys.exit('nenhum waveod.elf compilado')


if __name__ == '__main__':
    main()
