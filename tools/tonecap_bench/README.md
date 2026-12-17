# The tone capture block's instruction count

`tools/tonecap_bench` counts the tone capture engine block (`src/engine/tonecap_block.c`) in the Arm emulator, for
`docs/bench.md`'s "The tone capture block". It is not a cycle count and not a pedal measurement: the pedal's
`tools/bench.py` is the only source of microseconds.

```sh
python tools/tonecap_bench/run.py                 # 32 counted blocks per case
python tools/tonecap_bench/run.py --profile       # and the instruction mix of the worst case
```

## Why a harness at all

The block is an **engine** block, not a module: it calls `tcap_crc` (`fw/tcap_store.c`) and the biquad designs
(`dsp/biquad.c`), which the firmware provides and a module's link does not. So

```sh
python tools/wvfx.py build src/engine/tonecap_block.c      # stops at the link: undefined tcap_crc, biquad_*
```

`measure.c` here is a measurement-only translation unit that includes those sources, adds `tcap_crc` (the same code
`tcap_store.c` has) and stand-ins for the four libm functions `dsp/fmath.h` declares (the firmware's are in
`board/qme200/libm.c`; the stand-ins only have to satisfy `init` / `poll`, which design the three tone bands — the
FIR loop this counts never calls them). `run.py` builds that TU through `tools/wvfx.py build --desc tonecap_block`
and drives it through `tools/wvfx_emu.py`'s `Runner`, because the block declares no parameters of its own (the
Clone entry's five knobs are the preset's) and `tools/wvfx_emu.py --count` can only reach the parameters a module
declares.

## What it needs

The Arm toolchain `tools/wvfx.py` uses, exactly like any module build: `ATFE_ROOT` (ATfE's `bin/clang` and
`bin/ld.lld`). On a Linux box without ATfE, a `bin/` of symlinks to a recent clang and ld.lld is enough:

```sh
mkdir -p /tmp/atfe/bin
ln -s "$(command -v clang)"  /tmp/atfe/bin/clang
ln -s "$(command -v ld.lld)" /tmp/atfe/bin/ld.lld
ATFE_ROOT=/tmp/atfe python tools/tonecap_bench/run.py
```

It also needs the `unicorn` Python package, and `capstone` for `--profile`, as `tools/wvfx_emu.py` does. The inputs
it generates live under `out/tonecap_bench/` (a valid synthetic 512-tap `TCAP` record and a plucked-guitar-like
stereo signal); the module goes to `out/fx/tonecap_bench.elf`.

## What it prints, and the numbers in docs/bench.md

The Clone entry's knobs are the cases: 0 Gain is MIX, 1 Volume is LEVEL, 2 / 3 / 4 Bass / Middle / Treble. Median,
99th percentile and largest instructions per 64-frame block, over 32 counted blocks after a warm-up in a throwaway
emulator instance (a hook added after a run in the same instance does not fire with this Unicorn, so the counted run
starts fresh).

On 2026-12-16, clang 23.1.6 / ld.lld for `-mcpu=cortex-m7`, 32 blocks:

| Case | Median | Largest |
|---|---|---|
| Clone entry defaults (MIX 50, bands 50 = off) | 183 046 | 192 197 |
| MIX 100, bands 50 (off) | 183 046 | 192 197 |
| worst case (MIX 100, LOW / MID / HIGH at 0) | 186 947 | 196 098 |

The same emulator counts **37 637** for the Brit 45 amp on the same signal, which is a normal module and can be
measured with the tool's own CLI:

```sh
python tools/wvfx.py build src/blocks/amps/brit45.c
python tools/wvfx_emu.py out/fx/brit45.elf out/tonecap_bench/guitar.f32 out/brit45.f32 --count 32
```

The `--profile` pass of the worst case reads 185 418 instructions (~192 444 on the emulator's per-class M7 cost
model, an estimate that ignores stalls and dual-issue), 36.6 % of them `vldr` and 17.9 % `vmla`: 5.6 instructions per
MAC. Instructions are not cycles; the pedal's profile decides the release's worst case (an amp, the capture and a
Cab against the 1.25 ms guard), with the procedure in `docs/bench.md#the-tone-capture-block`.
