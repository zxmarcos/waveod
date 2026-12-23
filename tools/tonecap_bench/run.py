"""Count the tone capture block's instructions in the repo's Arm emulator (tools/wvfx_emu.py).

    python tools/tonecap_bench/run.py [--blocks N] [--profile]

The block is an engine block, not a module: `tools/wvfx.py build src/engine/tonecap_block.c` stops at the link with
tcap_crc and the biquad designs undefined. tools/tonecap_bench/measure.c is the measurement-only TU that links those
in, so this script can build it and count it as a module. It also makes the two inputs the count needs (a valid,
synthetic TCAP record and a plucked-guitar-like signal) under out/tonecap_bench/.

Instructions are not cycles (docs/bench.md): the M7 issues two at best and waits on the SDRAM. The pedal's
tools/bench.py is the only source of microseconds; this is the work the block does, and the number docs/bench.md
quotes. Needs the Arm toolchain tools/wvfx.py uses (ATFE_ROOT), like every module build; with a stock Linux clang
and ld.lld, point ATFE_ROOT at a bin/ of symlinks to them (see this directory's README).

Prints, per case, the median / 99th percentile / largest instructions of the counted blocks, with the Clone entry's
knobs (0 Gain is MIX, 1 Volume is LEVEL, 2/3/4 Bass/Middle/Treble).
"""
import argparse
import math
import os
import struct
import subprocess
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TOOLS = os.path.join(ROOT, 'tools')
sys.path.insert(0, TOOLS)
import wvfx_emu as E  # noqa: E402

OUT = os.path.join(ROOT, 'out', 'tonecap_bench')
ELF = os.path.join(ROOT, 'out', 'fx', 'tonecap_bench.elf')
FRAMES = 64                     # a block, as the chain runs it
KNOBS = 15
WARM = 2                        # blocks run before the counted ones

CASES = [
    ('Clone entry defaults (MIX 50, bands 50 = off)', [50.0] * KNOBS),
    ('MIX 100, bands 50 (off)', [100.0, 50.0, 50.0, 50.0, 50.0] + [0.0] * 10),
    ('worst case (MIX 100, LOW/MID/HIGH at 0)', [100.0, 50.0, 0.0, 0.0, 0.0] + [0.0] * 10),
]


def write_record(path):
    """a plausible minimum-phase capture: a decaying, slightly resonant 512-tap response, 0.99 peak, valid CRC"""
    taps = [0.85 * math.exp(-n / 18.0) + 0.10 * math.exp(-n / 3.0) * math.cos(2 * math.pi * 0.08 * n)
            for n in range(512)]
    peak = max(abs(t) for t in taps)
    q = [int(round(t / peak * 0.99 * 32767)) for t in taps]
    q[0] = abs(q[0])
    h = bytearray(160)
    h[0:4] = b'TCAP'
    h[4], h[5], h[6] = 1, 2, 9                      # version, mode = AMP, taps_log2
    struct.pack_into('<I', h, 8, 0x0700002A)        # a source id (Brit 45), not read by the block
    h[0x0C:0x1C] = b'Brit 45'.ljust(16, b'\0')
    h[0x1C:0x2D] = b'MEASURE'.ljust(17, b'\0')
    struct.pack_into('<f', h, 0x30, -3.0)           # the level trim, a plausible take
    struct.pack_into('<f', h, 0x34, 6.0)
    struct.pack_into('<f', h, 0x38, -9.0)
    struct.pack_into('<I', h, 0x3C, 44100)
    h[0x44] = 1                                     # source_on
    for i in range(15):
        struct.pack_into('<f', h, 0x48 + 4 * i, 50.0)
    tapbytes = struct.pack('<512h', *q)
    crc = zlib.crc32(bytes(h[0:0x40]))
    crc = zlib.crc32(bytes(h[0x44:0xA0]), crc)
    crc = zlib.crc32(tapbytes, crc)
    struct.pack_into('<I', h, 0x40, crc & 0xffffffff)
    open(path, 'wb').write(bytes(h) + tapbytes)
    return bytes(h) + tapbytes


def write_input(path, blocks):
    """a deterministic plucked E2 with a few harmonics, stereo (the chain's two channels)"""
    frames = blocks * FRAMES
    x = []
    for f in range(frames):
        t = f / 44100.0
        env = math.exp(-t * 0.6) if f < 1000 else 0.6 * math.exp(-(t - 1000 / 44100) * 2)
        x.append(0.25 * (math.sin(2 * math.pi * 82.4 * t) + 0.5 * math.sin(2 * math.pi * 164.8 * t) +
                         0.25 * math.sin(2 * math.pi * 329.6 * t)) * env)
    out = []
    for v in x:
        out += [v, 0.5 * v]
    open(path, 'wb').write(struct.pack('<%df' % len(out), *out))
    return out


def count(elf, x, knobs, blocks, profile=False):
    """a throwaway run warms the emulator, then a fresh instance counts from its first block: a hook added after a
       run in the same instance does not fire with this Unicorn, and the counted run's first block is the cold one
       the pedal's bench also starts from."""
    os.environ['WVFX_DATA'] = REC
    warm = E.Runner(elf)
    if warm.start(knobs):
        sys.exit('init failed: the record was refused')
    n = len(x)
    for blk in range(WARM):
        at = (blk * 2 * FRAMES) % (n - 2 * FRAMES)
        warm.block(list(x[at:at + 2 * FRAMES]), knobs)
    r = E.Runner(elf)
    if profile:
        r.profile = {}
    if r.start(knobs):
        sys.exit('init failed: the record was refused')
    costs = []
    for blk in range(blocks):
        at = (blk * 2 * FRAMES) % (n - 2 * FRAMES)
        _, c, _ = r.block(list(x[at:at + 2 * FRAMES]), knobs, count=True)
        costs.append(c)
    return r, costs


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--blocks', type=int, default=32, help='blocks counted after the warm-up (default 32)')
    ap.add_argument('--profile', action='store_true', help='also print the instruction mix of the worst case')
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(os.path.dirname(ELF), exist_ok=True)
    global REC
    REC = os.path.join(OUT, 'capture.bin')
    inputs = os.path.join(OUT, 'guitar.f32')
    write_record(REC)
    x = write_input(inputs, a.blocks + WARM)
    print('building %s (needs ATFE_ROOT, as tools/wvfx.py does)' % os.path.relpath(ELF, ROOT))
    r = subprocess.run([sys.executable, os.path.join(TOOLS, 'wvfx.py'), 'build',
                        os.path.join(ROOT, 'tools', 'tonecap_bench', 'measure.c'),
                        '--desc', 'tonecap_block', '-o', ELF], capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit('%s%s' % (r.stdout, r.stderr))
    print(r.stdout.strip())
    for name, knobs in CASES:
        _, costs = count(ELF, x, knobs, a.blocks)
        cs = sorted(costs)
        print('%-42s median %7d  p99 %7d  max %7d instructions/block' % (
            name, cs[len(cs) // 2], cs[min(len(cs) - 1, int(0.99 * len(cs)))], cs[-1]))
    if a.profile:
        r, _ = count(ELF, x, CASES[-1][1], 8, profile=True)
        print('\nworst case: process + poll per block, the emulator\'s estimate (not a cycle count):')
        E.report(r, 8)
    print('\ninputs: %s, %s' % (os.path.relpath(REC, ROOT), os.path.relpath(inputs, ROOT)))


if __name__ == '__main__':
    main()
