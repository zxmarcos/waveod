"""The firmware update waveod writes itself (protocol 26: src/editor/wv_fw_msgs.c, src/fw/fw_update.h), several
times faster than the bootloader's (usb/qmeupdate.py), which stays the way back from anything that goes wrong here.

The pedal says which of the file's four sections its flash already holds; the others are sent into its RAM, checked
there, and written by the pedal on its own: only the sectors that differ, never the bootloader. Then it restarts.

  fastupdate.py FW.bin [--port P] [--dry]      update the pedal (--dry: send and check, give up before writing)
"""
import struct, sys, time, zlib

from waveod_studio.usb import htmidi
from waveod_studio.usb import qmeupdate as U

BEGIN, DATA, COMMIT, STATUS = range(0x1F000030, 0x1F000034)
MAGIC = 0x31555746                              # "FWU1"
IDLE, RECEIVING, WRITING, DONE, FAILED = range(5)
STATES = ('idle', 'receiving', 'writing', 'done', 'failed')
ERRORS = ('', 'not the moment for it', 'the bootloader is not locked in the flash chip',
          'a section does not fit its part of the flash', 'data out of order', 'a section is incomplete',
          'a section arrived damaged (CRC-32)', 'not an application the bootloader can start',
          'the mark could not be taken away', 'erase failed', 'program failed',
          'the flash does not read back what was written', 'the mark could not be written')
SECTIONS = U.FILE_ORDER                         # the pedal's section numbers are the file's order
CHECK_EVERY = 0x40000                           # bytes sent between two looks at how far they came
SILENT = 6.0                                    # s without an answer while the pedal writes
RESTART = 5.0                                   # s for the pedal to leave the port once it is done


class Unsupported(Exception):
    """the pedal does not do it (an older firmware, the original's) or refused this file: nothing was written"""


class Cancelled(Exception):
    """given up before the writing: nothing was written"""


class Failed(Exception):
    """it failed after the writing began: the pedal has no application the bootloader would start, and waits for
    an update (here again, or in the bootloader's update mode once turned off and on)"""


def _error(code):
    return ERRORS[code] if 0 <= code < len(ERRORS) else 'error %d' % code


def parse(payload):
    if len(payload) < 88 or struct.unpack_from('<I', payload, 0)[0] != MAGIC:
        raise Unsupported('not a firmware update status (%d bytes)' % len(payload))
    w = struct.unpack_from('<22I', payload, 0)
    return dict(error=w[1], state=w[2], failure=w[3], marked=bool(w[4]), have=w[5], section=w[6], offset=w[7],
                got=list(w[8:12]), done=w[12], total=w[13], sectors=w[14], block_erases=w[15], sector_erases=w[16],
                programs=w[17], retries=w[18], room=w[19], chunk=w[20], lock=w[21])


_NIBBLES = bytes.maketrans(b'0123456789abcdef', bytes(range(16)))


def packets(msg, flag=htmidi.FLAG_DATA):
    """htmidi.packets, fast enough for megabytes"""
    total, out = len(msg), []
    for off in range(0, total, htmidi.CHUNK):
        nib = msg[off:off + htmidi.CHUNK].hex().encode().translate(_NIBBLES)
        out.append(bytes([0xF0]) + htmidi.HDR + bytes([sum(nib) & 0x7F, flag, total & 0x7F, total >> 7,
                                                      off & 0x7F, off >> 7]) + nib + b'\xF7')
    return out


def ask(port, cmd, payload=b'', timeout=4.0, tries=1):
    for attempt in range(tries):
        try:
            return parse(htmidi.transact(port, cmd, payload, flag=htmidi.FLAG_REQ, want=cmd, timeout=timeout,
                                         gap=0.0, log=lambda *a: None))
        except TimeoutError:
            if attempt == tries - 1:
                raise


def supported(port):
    """the status of a pedal that has the fast update, None for one that has not"""
    try:
        return ask(port, STATUS, struct.pack('<I', 0), timeout=0.7, tries=2)
    except (TimeoutError, Unsupported, RuntimeError):
        return None


def sections(img):
    return [img.sections[loc] for loc in SECTIONS]


def update(port, img, progress=None, log=None, cancel=None, dry=False):
    """the whole update on an open port to a pedal running waveod. progress(phase, done, total, section): phase
    'send' (bytes, section = a qmeupdate LOC_x) or 'write' (the pedal's estimate, ms). Returns dict(written,
    sent, sectors, seconds_send, seconds_write, status); raises Unsupported, Cancelled (both: nothing written) or
    Failed."""
    log = log or (lambda text: None)
    progress = progress or (lambda *a: None)
    cancel = cancel or (lambda: False)
    if supported(port) is None:
        raise Unsupported('the pedal\'s firmware has no fast update')
    secs = sections(img)
    sizes = [len(s) for s in secs]
    t0 = time.time()
    st = ask(port, BEGIN, struct.pack('<8I', *sizes, *[zlib.crc32(s) for s in secs]), timeout=8.0)
    if st['error'] or st['state'] != RECEIVING:
        raise Unsupported('the pedal refused the file: %s' % _error(st['error']))
    want = [s for s in range(4) if not st['have'] >> s & 1]
    total = sum(sizes[s] for s in want)
    log('fast update: the pedal holds sections %s, wants %s (%d bytes), RAM for %d' %
        ([s for s in range(4) if s not in want], want, total, st['room']))
    chunk, sent = min(st['chunk'], 0x2000), 0

    def give_up(why):
        try:
            ask(port, STATUS, struct.pack('<I', 1), timeout=2.0)
        except (TimeoutError, Unsupported, RuntimeError):
            pass
        return why

    try:
        for s in want:
            data, at, stuck = secs[s], st['got'][s], 0
            progress('send', sent, total, SECTIONS[s])         # shown at once: a cancel costs nothing
            while at < sizes[s]:
                if cancel():
                    raise give_up(Cancelled())
                end = min(at + CHECK_EVERY, sizes[s])
                for off in range(at, end, chunk):
                    part = data[off:min(off + chunk, end)]
                    for p in packets(htmidi.message(DATA, struct.pack('<II', s, off) + part)):
                        port.send(p)
                st = ask(port, STATUS, struct.pack('<I', 0), timeout=8.0, tries=2)
                if st['state'] != RECEIVING:
                    raise Unsupported('the pedal left the update (%s)' % STATES[st['state']])
                stuck = stuck + 1 if st['got'][s] <= at else 0
                if stuck > 3:
                    raise give_up(Unsupported('section %d does not get past %d' % (s, at)))
                if st['got'][s] != end:
                    log('fast update: section %d at %d, not %d: sent again from there' % (s, st['got'][s], end))
                sent += max(st['got'][s] - at, 0)
                at = st['got'][s]
                progress('send', sent, total, SECTIONS[s])
    except (TimeoutError, RuntimeError) as e:       # the link: nothing was written
        raise give_up(Unsupported('sending failed: %s' % e)) from None
    t_send = time.time() - t0
    log('fast update: %d bytes sent in %.2f s' % (total, t_send))
    if dry:
        st = ask(port, STATUS, struct.pack('<I', 1), timeout=4.0)
        return dict(written=False, sent=total, sectors=0, seconds_send=t_send, seconds_write=0.0, status=st)

    t1 = time.time()
    try:
        st = ask(port, COMMIT, timeout=15.0)
    except (TimeoutError, RuntimeError) as e:
        raise Failed('no answer to the commit: %s' % e) from None
    if st['state'] == DONE and not st['total']:
        log('fast update: the flash already holds this file')
        return dict(written=False, sent=total, sectors=0, seconds_send=t_send, seconds_write=0.0, status=st)
    if st['state'] not in (WRITING, DONE):
        raise Unsupported('the pedal did not take the file: %s' % _error(st['failure'] or st['error']))
    log('fast update: writing %d sectors' % st['sectors'])
    heard = time.time()
    while st['state'] == WRITING:
        if st['done']:                      # keep the completed send readable until the pedal reports writing
            progress('write', st['done'], st['total'], None)
        time.sleep(0.1)
        try:
            st = ask(port, STATUS, struct.pack('<I', 0), timeout=1.5)
            heard = time.time()
        except (TimeoutError, Unsupported, RuntimeError) as e:
            if time.time() - heard > SILENT:
                raise Failed('the pedal stopped answering while it wrote: %s' % e) from None
    t_write = time.time() - t1
    if st['state'] != DONE:
        raise Failed('%s at %#x (section %d)' % (_error(st['failure']), st['offset'], st['section']))
    progress('write', st['total'], st['total'], None)
    log('fast update: written in %.2f s: %d block + %d sector erases, %d sectors programmed, %d retries' %
        (t_write, st['block_erases'], st['sector_erases'], st['programs'], st['retries']))
    gone = time.time() + RESTART                    # it restarts by itself: off the port before anyone looks for it again
    while time.time() < gone:
        time.sleep(0.2)
        try:
            ask(port, STATUS, struct.pack('<I', 0), timeout=0.5)
        except Exception:                           # noqa: BLE001 - no answer, or the port went with the pedal
            break
    return dict(written=True, sent=total, sectors=st['sectors'], seconds_send=t_send, seconds_write=t_write, status=st)


def main():
    import argparse
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('fw')
    ap.add_argument('--port')
    ap.add_argument('--dry', action='store_true', help='send and check, give up before writing')
    a = ap.parse_args()
    img = U.Image.load(a.fw)
    print(img.describe())

    def progress(phase, done, total, section):
        sys.stdout.write('\r%-5s %5.1f%% ' % (phase, 100.0 * done / max(total, 1)))
        sys.stdout.flush()

    with htmidi.Port(a.port) as port:
        try:
            r = update(port, img, progress, log=lambda text: print('\n' + text), dry=a.dry)
        except Unsupported as e:
            raise SystemExit('\nnot done (nothing was written): %s\nuse qmeupdate.py flash' % e)
        except Failed as e:
            raise SystemExit('\nFAILED: %s\nthe pedal waits for an update: run it again, or qmeupdate.py flash' % e)
    print('\n%s: %.1f s sending, %.1f s writing' % ('written, the pedal restarts' if r['written'] else 'nothing to write',
                                                  r['seconds_send'], r['seconds_write']))


if __name__ == '__main__':
    main()
