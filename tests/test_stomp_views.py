"""The STOMP tab's views (src/ui/screens/scr_stomp.c, GLOBAL › DISPLAY › STOMP SCREEN) and the chain's map they share
with the SCENES tab (src/ui/widgets/chain_map.c), in the PC simulator.

    python tests/test_stomp_views.py [--sim build/host/waveod-sim.exe] [--fw blobs/QME-200_FW_USB_V1.2.2.bin]

What it checks:
  - every view builds and draws with each routing (series, a third row with a split and a merge, a row with its own
    RTN / SND ends, a row taken out again) and in each language: the host build traps on undefined behaviour and on
    out of bounds reads (-fsanitize-trap), so a run that ends badly is a failure;
  - the views as the manual shows them (docs/manual/images/02_stomp*.png) and the SCENES tab's chain views' map
    as before the map became a widget (its pixels in docs/manual/images/02_scenes_chain*.png);
  - the GLOBAL row: three values that wrap round (turning past CHAIN is CARDS again, and back);
  - the chain only shows on CHAIN (a tap or a hold on it changes nothing) while the badges take touches (a tap = the
    block's screen), and the grid follows a footswitch that switches its block;
  - the views built again and again (each time the setting changes) leave the UI heap as they found it.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import wvbuild                                      # noqa: E402

W, H = 480, 272
TOP = 44                                            # the top bar (UI_TOPBAR_H): its meters move, left out
IMAGES = os.path.join(ROOT, 'docs', 'manual', 'images')
SHOTS = os.path.join(ROOT, 'docs', 'manual', 'shots', '02-playing-live.txt')

# GLOBAL › page 2 › DISPLAY › its third row of settings: knob 1 is STOMP SCREEN
NAV = 'wait:3000 press:GLOBAL wait:500 tap:437,22 wait:500 tap:87,170 wait:400 press:MENU wait:400 press:MENU wait:400'
STOMP = 'hold:EXIT wait:800 cc:29:127 wait:800'
VIEWS = {0: 'cards', 1: 'cards + badges', 2: 'chain'}
ROUTES = {
    'series': '',
    'row 3 split / merge': 'rin:2:SPLIT,0,2 rout:2:MERGE,0,5',
    'row 2 RTN / SND': 'rin:1:RTN rout:1:SND',
    'row 3 on and off': 'rin:2:SPLIT,0,1 rout:2:MERGE,1,4 wait:300 rin:2:SPLIT,1,3 wait:300 rin:2:LINK',
}
# the CHAIN view's places (scr_stomp.c P_*, chain_map.c's named geometry): the second block (the factory preset 01A's
# AC-Boost, footswitch A's in stomp mode), card A
MAP_CELL1 = (112, 49, 171, 85)
CARD_A = (12, 152, 120, 264)
BADGE0 = (12, 49, 40, 73)

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def png(path):
    """8-bit RGB or RGBA, any filter: rows of (r, g, b)"""
    data = open(path, 'rb').read()
    assert data[:8] == b'\x89PNG\r\n\x1a\n', path
    i, idat, w = 8, b'', 0
    while i < len(data):
        n = int.from_bytes(data[i:i + 4], 'big')
        kind, body = data[i + 4:i + 8], data[i + 8:i + 8 + n]
        if kind == b'IHDR':
            w, h, depth, ctype = int.from_bytes(body[:4], 'big'), int.from_bytes(body[4:8], 'big'), body[8], body[9]
            assert depth == 8 and ctype in (2, 6), '%s: depth %d, colour type %d' % (path, depth, ctype)
            bpp = 3 if ctype == 2 else 4
        elif kind == b'IDAT':
            idat += body
        i += 12 + n
    raw, stride, rows, prev = zlib.decompress(idat), w * bpp, [], bytearray(w * bpp)
    for y in range(h):
        f, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for x in range(stride):
            a = line[x - bpp] if x >= bpp else 0
            b, c = prev[x], prev[x - bpp] if x >= bpp else 0
            if f == 1:
                line[x] = (line[x] + a) & 255
            elif f == 2:
                line[x] = (line[x] + b) & 255
            elif f == 3:
                line[x] = (line[x] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append([tuple(line[x:x + 3]) for x in range(0, stride, bpp)])
        prev = line
    return rows


def region(img, box):
    x0, y0, x1, y1 = box
    return [row[x0:x1] for row in img[y0:y1]]


def differs(a, b, box=(0, TOP, W, H)):
    """how many pixels of box differ"""
    return sum(p != q for ra, rb in zip(region(a, box), region(b, box)) for p, q in zip(ra, rb))


class Sim:
    def __init__(self, sim, fw, out):
        self.sim, self.fw, self.out = sim, fw, out

    def run(self, script, lang=0):
        """one run from the factory state; (exit code, stdout, {shot name: pixels})"""
        names = re.findall(r'shot:(\S+)', script)
        for n in names:
            p = os.path.join(self.out, n + '.png')
            if os.path.exists(p):
                os.remove(p)
        r = subprocess.run([self.sim, '--fw', self.fw, '--lang', str(lang), '--out', self.out] + script.split(),
                           capture_output=True, text=True)
        shots = {n: png(os.path.join(self.out, n + '.png')) for n in names
                 if os.path.exists(os.path.join(self.out, n + '.png'))}
        return r.returncode, r.stdout, shots

    def view(self, v, then='', lang=0):
        """the stomp tab on view v (GLOBAL's knob 1 turned v times), then `then`"""
        return self.run('%s turn:K1:%d wait:300 %s %s' % (NAV, v, STOMP, then), lang)


def manual_line(name):
    for line in open(SHOTS, encoding='utf-8-sig'):
        if 'shot:' + name in line.split():
            return line.strip()
    raise SystemExit('no shot %s in %s' % (name, SHOTS))


def test_every_view_draws(s):
    for v, vname in VIEWS.items():
        for rname, route in ROUTES.items():
            code, _, shots = s.view(v, '%s wait:600 shot:r' % route)
            check(code == 0 and 'r' in shots, '%s, %s: drawn (exit %d)' % (vname, rname, code))
    for lang, lname in ((1, 'pt-BR'), (2, 'es'), (3, 'de'), (4, 'it')):
        for v, vname in VIEWS.items():
            code, _, shots = s.view(v, 'wait:300 shot:l', lang)
            check(code == 0 and 'l' in shots, '%s in %s: drawn (exit %d)' % (vname, lname, code))


def test_as_the_manual(s):
    for name in ('02_stomp', '02_stomp_badges', '02_stomp_chain'):
        code, _, shots = s.run(manual_line(name))
        ref = png(os.path.join(IMAGES, name + '.png'))
        n = differs(shots[name], ref) if code == 0 and name in shots else -1
        check(n == 0, '%s as the manual shows it (%d pixels differ)' % (name, n))
    # the SCENES tab's map, now chain_map.c's small style (its pictures taken again: before, the IN pill came out
    # as wide as OUT L, the length test reading past the end of "IN")
    for name in ('02_scenes_chain', '02_scenes_chain_bank'):
        code, _, shots = s.run(manual_line(name))
        ref = png(os.path.join(IMAGES, name + '.png'))
        n = differs(shots[name], ref, (0, TOP, W, TOP + 4 + 88)) if code == 0 and name in shots else -1
        check(n == 0, '%s: the map as the manual shows it (%d pixels differ)' % (name, n))


def test_global_row(s):
    code, _, sh = s.run('%s shot:g0 turn:K1:2 wait:300 shot:g2 turn:K1:1 wait:300 shot:g3 turn:K1:-1 wait:300 '
                        'shot:gb' % NAV)
    ok = code == 0 and len(sh) == 4
    check(ok and differs(sh['g0'], sh['g2'], (0, 200, W, H)) > 0, 'GLOBAL: CHAIN shows another value than CARDS')
    check(ok and differs(sh['g0'], sh['g3'], (0, 200, W, H)) == 0, 'GLOBAL: past CHAIN is CARDS again (three views)')
    check(ok and differs(sh['g2'], sh['gb'], (0, 200, W, H)) == 0, 'GLOBAL: back from CARDS is CHAIN')
    _, _, a = s.view(3, 'shot:w')                   # turned three times: the cards
    _, _, b = s.view(0, 'shot:w')
    check('w' in a and 'w' in b and differs(a['w'], b['w']) == 0, 'the stomp tab after three turns: the cards')


def test_touch(s):
    # CHAIN: a tap and a hold on the grid change nothing; a footswitch lights its block on it
    code, _, sh = s.view(2, 'shot:t0 tap:75,67 wait:600 shot:t1 long:270,67 wait:600 shot:t2 press:A wait:500 shot:t3')
    ok = code == 0 and len(sh) == 4
    check(ok and differs(sh['t0'], sh['t1']) == 0, 'chain: a tap on the grid does nothing')
    check(ok and differs(sh['t0'], sh['t2']) == 0, 'chain: a hold on the grid does nothing')
    check(ok and differs(sh['t0'], sh['t3'], MAP_CELL1) > 0 and differs(sh['t0'], sh['t3'], CARD_A) > 0,
          'chain: footswitch A lights its block on the grid and its card')
    # CARDS + BADGES: a tap on a badge = the block's screen; a hold = on / off
    code, _, sh = s.view(1, 'shot:b0 tap:26,61 wait:800 shot:b1')
    check(code == 0 and differs(sh['b0'], sh['b1']) > 20000, 'badges: a tap opens the block')
    code, _, sh = s.view(1, 'shot:b0 long:26,61 wait:800 shot:b1')
    check(code == 0 and 0 < differs(sh['b0'], sh['b1'], BADGE0), 'badges: a hold switches the block')
    # the cards take touches on every view: a tap on A = stepping on it
    for v, vname in VIEWS.items():
        code, _, sh = s.view(v, 'shot:c0 tap:60,%d wait:500 shot:c1' % (240 if v != 1 else 230))
        check(code == 0 and differs(sh['c0'], sh['c1']) > 0, '%s: a tap on A switches it' % vname)


def test_heap(s):
    turns = ' '.join('%s turn:K1:1 wait:300 %s mem' % (NAV.replace('wait:3000 ', ''), STOMP) for _ in range(9))
    code, out, _ = s.run('wait:3000 cc:29:127 wait:500 mem ' + turns)
    used = [int(m) for m in re.findall(r'ui heap: (\d+) of', out)]
    ok = code == 0 and len(used) == 10
    check(ok, 'the views built ten times (exit %d, %d readings)' % (code, len(used)))
    if ok:
        # readings 0, 3, 6, 9 on CARDS, 1, 4, 7 on BADGES, 2, 5, 8 on CHAIN: once settled, the same each time
        same = all(used[i] == used[i + 3] for i in range(3, 7))
        check(same, 'the UI heap the same each time a view comes back: %s' % used)
        check(abs(used[9] - used[0]) < 1024, 'the UI heap back where it started: %d -> %d' % (used[0], used[9]))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--sim', default=wvbuild.SIM)
    ap.add_argument('--fw', default=os.path.join(ROOT, 'blobs', 'QME-200_FW_USB_V1.2.2.bin'))
    a = ap.parse_args()
    with tempfile.TemporaryDirectory() as out:
        s = Sim(a.sim, a.fw, out)
        test_every_view_draws(s)
        test_as_the_manual(s)
        test_global_row(s)
        test_touch(s)
        test_heap(s)
    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
