"""A module that carries its block's screen (src/sdk/wvui_image.h, tools/wvfx.py --pedal-editor) in the ARM emulator, with
tests/screen_block.c and tests/screen_editor.c.

    python tools/check_module_editor.py out/FW.bin --elf FW.elf [--part sound|screen|library|built|before|broken1..3]
                                                   [--built FW2.bin FW2.elf] [--shots DIR]

sound: the module gives the output of the same one without the screen, bit for bit, and is heard in a preset. Any firmware
with the library's bench (protocol 11) takes this part: one from before protocol 33 plays the block all the same.

screen (protocol 33): its button on the edit screen opens it; a drag, a knob and a tap set the block's parameters;
another block's screen, copied over the first, and the first again.

library (protocol 33): the library written again under it, with the module as it was and without its screen; another
preset and back.

built (protocol 33): the same pictures as with --built, a firmware with tests/screen_editor.c in it
(cmake --preset fw -B DIR -DWAVEOD_EDITORS=<this tree>/tests/screen_editor.c).

before (protocol 33, with --built): of two for the same block, the module's is the one shown.

broken (protocol 33): a screen that stops the pedal in three ways: it starts again on the same preset, says whose screen
failed, does not offer that screen again, also after a second start, and offers it when the library was written again.

The emulator has no caches: that the pedal runs the code it was just given is only known on the pedal."""
import argparse
import os
import struct
import subprocess
import sys
import tempfile
from functools import partial

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'studio'))
import check_blocks as cb                                   # noqa: E402
import check_editor as ce                                   # noqa: E402
import check_overclock as co                                # noqa: E402
import emu                                                  # noqa: E402
from waveod_studio import bench, wvlib, wvpreset as WP      # noqa: E402
from waveod_studio.protocol import EDITED, Pedal            # noqa: E402

ROOT = os.path.dirname(HERE)
BLOCK, SCREEN = (os.path.join(ROOT, 'tests', n) for n in ('screen_block.c', 'screen_editor.c'))
PRESET = 21
check = cb.check
WV_LIBRARY = 0x2A0000                           # src/fw/flash_map.h
PILL = (352, 94)                                # the screen's button on the edit screen
PLACES = ((75, 68), (240, 92))                  # the two blocks on the chain
BAR = (120, 150)                                # on the screen's own bar


def build(tmp, n=0, screen=True, broken=0, other=False):
    out = os.path.join(tmp, 's%d%d%d%d.elf' % (n, screen, broken, other))
    r = subprocess.run([sys.executable, os.path.join(HERE, 'wvfx.py'), 'build', BLOCK, '-o', out, '-D',
                        'SCREEN_BLOCK_N=%d' % n, '-D', 'BROKEN=%d' % broken] + (['-D', 'OTHER'] if other else []) +
                       (['--pedal-editor', SCREEN] if screen else []), capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stdout + r.stderr)
    with open(out, 'rb') as f:
        return f.read()


class Bench:
    """an emulated pedal, its USB and a finger"""

    def __init__(self, fw, elf, w=None, library=()):
        self.fw, self.elf = fw, elf
        self.w = w or ce.Waveod(fw, elf, {WV_LIBRARY: self.packed(library)} if library else None)
        self.b = self.w.b
        self.p = Pedal(transport=cb.Transport(self.w), timeout=60)
        if library:
            self.b.run_ms(4000)                 # the start-up's message goes

    @staticmethod
    def packed(elfs):
        lib = wvlib.Library()
        for e in elfs:
            lib.add(e)
        return lib.pack()

    def install(self, elfs):
        self.p.write_library(self.packed(elfs))
        self.b.run_ms(200)

    def at(self):
        return self.p.info()['active']

    def chain(self, base, elfs, index=PRESET):
        """a preset with these blocks, stored and loaded"""
        pr = WP.Preset.decode(base)
        for i, m in enumerate(wvlib.describe(e) for e in elfs):
            words = [q['default'] for q in m.params]
            pr.chunks.append((WP.SLOT, struct.pack('<BBbhIB%df' % len(words), i, 1, m.menu, 0, m.id, len(words), *words)))
        main_ = bytearray(pr.chunk(WP.MAIN))
        main_[6] = len(elfs)
        main_[7:7 + len(elfs)] = bytes(range(len(elfs)))
        pr.set_chunk(WP.MAIN, main_)
        pr.name = 'SCREENS'
        self.p.put(index, pr.encode())
        self.p.load(index)
        self.b.run_ms(300)

    def knob(self, slot, k=0):
        return next(s for s in WP.Preset.decode(self.p.get(EDITED)[1]).slots() if s.slot == slot).knobs[k]

    def press(self, name):
        self.b.buttons &= ~(1 << emu.BUTTONS[name])
        self.b.run_ms(60)
        self.b.buttons |= 1 << emu.BUTTONS[name]
        self.b.run_ms(150)

    def turn(self, name, n):
        self.b.enc[emu.ENCODERS[name]] += 4 * n
        self.b.run_ms(200)

    def finger(self, *points):
        for x, y in points:
            self.b.touch_report(True, x, y)
            self.b.run_ms(10)
        self.b.touch_report(False, *points[-1])
        self.b.run_ms(250)

    def tap(self, at):
        self.finger(*[at] * 8)

    def drag(self, at, dy):
        self.finger(*[at] * 2, *[(at[0], at[1] + dy * i // 10) for i in range(1, 11)], *[(at[0], at[1] + dy)] * 4)

    def shot(self, name=None):
        self.b.run_ms(100)
        s = self.b.screen()
        if name and SHOTS:
            emu.png(os.path.join(SHOTS, name + '.png'), s)
        return s

    def edit(self, slot, name=None):
        """the edit screen of the chain's block `slot`, from anywhere"""
        for _ in range(3):
            self.press('EXIT')
        self.press('MENU')                      # the chain
        self.turn('MENU', -12)                  # its input
        self.tap(PLACES[slot])
        self.press('MENU')
        return self.shot(name)

    def restart(self):
        """after the reset it asked for"""
        print('     ', end='')
        return Bench(self.fw, self.elf, co.Attached(emu.warm_reset(self.b, self.fw, self.elf, 2600 + 4000)))


SHOTS = None
CHUNK = emu.CHUNK
SLOW_CPU = 30000                                # instructions in 0.5 ms (emu.CHUNK): nothing but the screens to run


def sound(a, tmp):
    plain, whole = build(tmp, screen=False), build(tmp)
    x = Bench(a.fw, a.elf)
    p = x.p
    play = cb.Player(x.w)
    print('     %s, protocol %d; %d bytes, %d with the screen' % (p.info().get('version'), p.info()['protocol'], len(plain),
                                                                  len(whole)))
    base = cb.empty(p.get(0)[1])
    p.put(cb.EMPTY, base)
    ref = play.run(p, cb.EMPTY)[:2]
    got = []
    for e in (plain, whole):
        x.install([e])
        m = wvlib.describe(e)
        at = next(i['index'] for i in p.catalog(m.menu) if i['id'] == m.id)
        r = bench.measure(p, bench.SOURCE_CATALOG, m.menu, at, blocks=200, skip=0, timeout=600)
        got.append((r['status'], r['crc']))
    check(got[0][0] == 0 and got[0] == got[1], 'the output of the module without the screen, bit for bit (%s, %s)' % tuple(got))
    x.chain(base, [whole])
    l, r, _ = play.run(p, PRESET)
    gain = max(map(abs, l)) / max(map(abs, ref[0]))
    check(abs(gain - 10 ** (-6 / 20)) < 0.002, 'heard in a preset: %.4f of the input (-6 dB)' % gain)
    check(not x.b.faults, 'no faults %s' % x.b.faults)


def shown(x, name=None):
    """the block's screen, opened from its edit screen"""
    x.tap(PILL)
    return x.shot(name)


def screen(a, tmp):
    one, two = build(tmp, 0), build(tmp, 1)
    x = Bench(a.fw, a.elf, library=[one, two])
    p = x.p
    check(p.info()['protocol'] >= 33, 'protocol %d' % p.info()['protocol'])
    x.chain(cb.empty(p.get(0)[1]), [one, two])
    rows = x.edit(0, 'rows')
    first = shown(x, 'first')
    check(first != rows, 'the button opens it')
    x.drag(BAR, -40)
    check(x.knob(0) == 4.0, 'a drag of 40 pixels: Gain -6 -> %g dB (4)' % x.knob(0))
    dragged = x.shot('dragged')
    x.turn('K2', 5)
    check(x.knob(0, 1) > 0, 'knob 2 turns Pan: %g' % x.knob(0, 1))
    x.tap(BAR)
    check(x.knob(0) == 0.0, 'a tap: Gain %g dB (0)' % x.knob(0))
    after = x.shot('tapped')

    x.edit(1)
    second = shown(x, 'second')
    x.drag(BAR, -40)
    check(second != first and x.knob(1) == 4.0 and x.knob(0) == 0.0, "another block's, copied over the first: it sets its "
          'own block (%g, %g dB)' % (x.knob(1), x.knob(0)))
    x.edit(0)
    check(shown(x, 'again') == after, 'the first again, as it was left')
    check(not x.b.faults and not x.b.reset_req, 'no faults %s' % x.b.faults)


def library(a, tmp):
    one, two, plain = build(tmp, 0), build(tmp, 1), build(tmp, 0, screen=False)
    x = Bench(a.fw, a.elf, library=[one, two])
    p = x.p
    x.chain(cb.empty(p.get(0)[1]), [one])
    rows = x.edit(0)
    first = shown(x, 'lib_first')
    x.install([one, two])
    if x.shot('rewritten') != first:            # (a larger library takes longer: the screen closes meanwhile)
        shown(x)
    check(x.shot() == first, 'the library written again, the same, under it: it is there as it was')
    x.install([plain, two])
    check(x.shot() != first, 'its module without a screen in its place: it closes')
    check(x.edit(0, 'without') != rows, '... and its button is gone')
    x.install([one, two])
    x.edit(0)
    shown(x)
    p.load(0)
    x.b.run_ms(300)
    other = x.shot('other')
    p.load(PRESET)
    x.b.run_ms(300)
    x.edit(0)
    check(other != first and shown(x) == first, 'another preset closes it; back, it is as at the start')
    check(not x.b.faults and not x.b.reset_req, 'no faults %s' % x.b.faults)


def built(a, tmp):
    if not a.built:
        print('     (no --built: not compared with the screen built into a firmware)')
        return
    one, plain = build(tmp, 0), build(tmp, 0, screen=False)
    y, z = Bench(*a.built, library=[plain]), Bench(a.fw, a.elf, library=[one])
    for b in (y, z):
        b.chain(cb.empty(b.p.get(0)[1]), [one])
    for what, act in (('the rows', lambda b: b.edit(0)), ('open', shown), ('dragged', lambda b: b.drag(BAR, -40)),
                      ('a knob', lambda b: b.turn('K1', -3)), ('tapped', lambda b: b.tap(BAR))):
        act(y)
        act(z)
        check(y.shot() == z.shot(), 'the same picture as with the screen built into the firmware: ' + what)


def before(a, tmp):
    if not a.built:
        print('     (no --built: not seen which of two goes first)')
        return
    plain, other = build(tmp, 0, screen=False), build(tmp, 0, other=True)
    y = Bench(*a.built, library=[plain])
    y.chain(cb.empty(y.p.get(0)[1]), [plain])
    y.edit(0)
    own = shown(y, 'firmwares')
    y.install([other])
    y.edit(0)
    mine = shown(y, 'modules')
    check(mine != own, "the module's goes before the one built into the firmware for the same block")
    y.drag(BAR, -40)
    check(y.knob(0) == 4.0, '... and works: Gain %g dB (4)' % y.knob(0))
    y.tap(BAR)
    y.turn('K1', -6)
    y.install([plain])
    y.edit(0)
    check(shown(y) == own, "without it, the firmware's again")
    check(not y.b.faults and not y.b.reset_req, 'no faults %s' % y.b.faults)


def broken(a, tmp, kind):
    bad, plain = build(tmp, 0, broken=kind), build(tmp, 0, screen=False)
    x = Bench(a.fw, a.elf, library=[bad])
    x.chain(cb.empty(x.p.get(0)[1]), [bad])
    x.b.run_ms(6000)                            # the pedal starts on the preset it was left on: stored by now
    rows = x.edit(0)
    shown(x)
    x.tap(BAR)
    x.b.run_ms(2000)
    check(x.b.reset_req == 'AIRCR', '%s: the pedal starts again (%s)' % (HOW[kind], x.b.reset_req))
    x = x.restart()
    x.shot('told_%d' % kind)
    check(x.at() == PRESET, 'on the same preset (%s)' % x.at())
    off = x.edit(0, 'off_%d' % kind)
    check(off != rows, 'its screen is not offered')
    if kind != 1:                               # (the rest is the same for each)
        check(not x.b.faults, 'no faults %s' % x.b.faults)
        return
    x.b.run_ms(3000)                            # the settings are stored after a pause
    x.b.reset_req = 'power'
    x = x.restart()
    check(x.edit(0) == off, 'nor after another start')
    x.install([plain])
    check(x.edit(0) == off, 'the rows are those of the module without a screen')
    x.install([bad])
    check(x.edit(0) == rows, 'the library written again: offered')
    x.b.run_ms(3000)
    x.b.reset_req = 'power'
    x = x.restart()
    x.shot('told_no_more')
    check(x.edit(0) == rows, '... also after another start, which tells of no crash')
    check(not x.b.faults, 'no faults %s' % x.b.faults)


HOW = {1: 'an instruction that is none', 2: 'a tap that never ends', 3: 'a fault while drawing'}


def main():
    global SHOTS
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('fw')
    ap.add_argument('--elf', required=True)
    ap.add_argument('--part', choices=('sound', 'screen', 'library', 'built', 'before', 'broken1', 'broken2', 'broken3'),
                    help='one of them (they can run at the same time)')
    ap.add_argument('--built', nargs=2, metavar=('FW2.bin', 'FW2.elf'))
    ap.add_argument('--shots', help='a folder for the pictures')
    a = ap.parse_args()
    SHOTS = a.shots
    if SHOTS:
        os.makedirs(SHOTS, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        for name, part in (('sound', sound), ('screen', screen), ('library', library), ('built', built), ('before', before),
                           *(('broken%d' % k, partial(broken, kind=k)) for k in HOW)):
            if a.part in (None, name):
                emu.CHUNK = CHUNK if name == 'sound' else SLOW_CPU
                part(a, tmp)
    print('%d failed' % cb.failures)
    return 1 if cb.failures else 0


if __name__ == '__main__':
    sys.exit(main())