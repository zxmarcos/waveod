# Effect blocks of waveod's own

The original firmware runs only the effects of its library (firmware section 1): ELF modules with a fixed
call, whose names, knobs and display formats live in the library entry. waveod keeps that library as it is and
adds effects of its own, written against one interface (`src/sdk/wvfx.h`) and shipped in two ways:

| | built-in | module |
|---|---|---|
| where the code is | the firmware image (compiled in) | an ELF in waveod's library in the flash |
| loaded | nothing to load: its state is allocated in the pools | into the pools like the original's modules, per slot |
| installed | with a firmware update | from waveod Studio (Effects tab), no firmware update |
| suits | what needs the firmware (the Cab / IR engine with its IR data and main-loop work), small utilities | DSP of any size (drives, delays, reverbs...); its code runs from the module pool in ITCM |

A block's source is the same either way: a descriptor (`struct wvfx_desc`) with its name, menu, parameters,
memory and three functions. The simulator and the host tests compile the built-ins for the PC, so (unlike the
original's modules) they run there too; a module from the library stays silent in the simulator, like the
original's.

## The interface (`src/sdk/wvfx.h`)

```c
struct wvfx_desc {
    uint32_t magic, abi;                  /* WVFX_MAGIC, WVFX_ABI */
    uint32_t id;                          /* WVFX_ID(menu, n) = 0x57MMnnnn */
    uint8_t menu, nparams, flags;
    const char *name, *category;          /* category = the type column of the models screen */
    const struct wvfx_param *params;
    uint32_t state_size, buffer_size;     /* per instance: OCRAM state pool / SDRAM buffer pool */
    int  (*init)(void *state, void *buffer, const struct wvfx_env *env, const float *knobs);
    void (*process)(void *state, const struct wvfx_io *io);     /* audio interrupt */
    int  (*poll)(void *state, const float *knobs);              /* main loop, may be 0 */
};
```

- **Parameters** (`struct wvfx_param`):
  - name, min, max, step, default, and the knob word it lives in (0..14, as in a preset slot);
  - a display format: 0 = the number; 0x01..0xC3 = the original's codes, e.g. 0x75 for "Center / R30 / L30";
    0xF0 / 0xF1 = signed / degrees; 0xF2 / 0xF3 = "Off" at the maximum / minimum, Hz otherwise (a high / low cut);
  - the original's tempo-sync flag (`f2`);
  - and what the original's records cannot say: `options` (named values, `"Off\0On\0"`) and `unit` (a template,
    `"%.1f dB"`).
- **Memory**: for every instance the host allocates `state_size` bytes in the state pool (fast OCRAM) and
  `buffer_size` in the buffer pool (SDRAM). It passes both to each call, through the same pools as the
  original's modules and on the same side, so the spillover works for blocks too.
  - A block keeps nothing in mutable statics: the same code may run in two slots, and in the spillover's tail
    while the next preset loads.
  - Constant tables are fine.
  - `tools/wvfx.py build` refuses a module with writable sections.
- **Calls**:
  - `init` gets the knobs and `env`: sample rate, largest block, the slot, the item's data (the IR of a Cab / User IR item).
  - `process` gets `io`: the interleaved stereo buffer, in place; `aux`, the chain's input (guitar + FX return,
    for side chains); `send` / `ret` of the FX loop; the knobs; `enabled` (bypass is the block's job, as with
    the original's modules); the frames; ms per beat.
  - `poll` runs in the main loop (`chain_poll`), for work too slow for the interrupt.
- **Ids**: `0x57MMnnnn` never collides with the original's or the research builds' ids. A preset keeps the id;
  the original firmware falls back to the menu's first effect for it, as for any unknown id.
- **Engine blocks** (`WVFX_ENGINE`): a built-in that runs the items of a menu of the original's (Cab, User IR)
  instead of that menu's library entry, its parameters after the entry's (`WVFX_INHERIT`), so a preset keeps
  every knob. Three so far:
  - the Cab / IR engine and its virtual mic (docs/cab.md, `engine/cabir_block.c`): moved onto the interface
    without a sample changing (below);
  - NAM in the Clone slots (docs/nam.md, `engine/nam_block.c`): picked per item, for the Clone items whose data
    is a NAM capture; the others stay on the original's Clone module;
  - Tone Capture in the Clone slots (`engine/tonecap_block.c`, below): picked per item too, for the Clone items
    whose data is a `TCAP` record (docs/tone_capture.md).
- **Replacement blocks** (`WVFX_REPLACE`, built-ins only): a built-in that runs a menu's library entry in place of
  the original's module, its own parameters after the entry's (`WVFX_INHERIT`). The slot keeps the entry's id,
  name and knobs, so a preset plays on either firmware; the block is not listed again (`blocks_replacement`).
  FX Loop, SND and RTN so far (below).

## Where the effects come from (`fw/catalog.c`)

The models screen, the editor's describe, waveod Studio and the presets see one list per menu, in this order:
1. the original's entries, at the indices they always had;
2. waveod's built-ins (`engine/blocks.c`);
3. the modules in waveod's library.

A slot stores (menu, id) as before; resolving by id finds an effect wherever it is.

The update file brings waveod's own effects with it (`tools/portfw.py`): every block of `src/blocks/*.c` that is
not a built-in nor a port of an original's effect (the circuit drives, the light modulations, the Delay, the
Reverb, Plate and Spring, the Synth) is built as a module and added at the end of its menu in the effect library (section 1),
so they are in list 1 above on any pedal updated with it, without the Effects tab. Their entries name options and
units like waveod's library does: `fw/library.c` reads them for any entry with a waveod id (0x57MMnnnn; the
original's ids never start so). A module installed in waveod's library with an id the firmware already has (the
Effects tab put it there before) is not listed twice: the firmware's copy plays (`fw/catalog.c`).
`tools/check_ownfw.py FW.bin` checks it in the emulator.

Retired ids: 0x57010003, 0x57010004, 0x57010006 and 0x57010007 (FX 3, 4, 6 and 7) were the blocks on the filter
bank, removed. They are never given to another effect: a preset saved with one would then load a different
effect with that one's knobs. Such a preset shows the slot as missing (below).

A preset whose waveod effect is not installed (a module removed, a preset from another pedal) does not fall
back to the menu's first effect like the original's:
- the slot keeps its id and knobs (`RESOLVE_MISSING`, index `CATALOG_MISSING`);
- it shows as MISSING and passes the signal;
- installing the module brings it back, even in the preset being edited.

## waveod's library in the flash (`fw/wv_library.h`)

- **Place:** `FLASH_WV_LIBRARY` = 0x2A0000, up to the tone capture bank at 0x38B000 (940 KB), and the bank runs on
  to waveod's preset store at 0x3A3000 (`docs/tone_capture.md`).
  - It is inside the application partition, past the end of waveod's image (0x1D1000 today).
  - `tools/mkfw.py` refuses an image that reaches it, so firmware updates keep the library.
  - The original firmware's image (up to 0x3A0004) does overwrite it: going back to the original loses the
    library and the tone capture bank, but nothing else.
  - The tone capture bank took 96 KB off the end of the library's area (0x103000 before): a library larger than the
    new 0xEB000 is refused at `wvlib_open`, so upgrading from a pre-Tone-Capture waveod with such a library makes
    every module of it invisible until the library is written again smaller.
- **Format:** the container of the original's library (`fw/library.h`: menus, entries, parameter records,
  strings, then the ELF), so `fw/library.c` reads both, plus:
  - "WVLB" with a CRC-32 of the whole (checked at start-up);
  - in a parameter record, the first field (the original's -1) is an offset into the strings: the options
    (`LIB_P_OPTIONS` in f1) or the unit (`LIB_P_UNIT`).
- **The modules:** ELF files like the original's: four regions, SHT_REL relocations, loaded by
  `engine/module_loader.c`. The code region starts with `struct wvfx_module_header`: the original's header with
  "WVFX" and the descriptor in words the original leaves free, and Init / Process 0, so the original's app
  never calls one.
- **Writing** (group 0xF of the editor protocol, protocol 5: `editor/wv_msgs.c`):
  - **library:** where it is, its size and CRC. The PC reads it with the flash read. An image has to fit the area
    (0xEB000 bytes, up to the tone capture bank); a larger one is refused when it is committed.
  - **write:** 4 KB at a time from offset 0, each sector erased then programmed, with the audio suspended
    around each sector. The catalog stops reading the library at the first one. The 24-byte header is held back.
  - **commit:** the header is programmed and the whole image checked. Then the catalog reads it again, the
    edited preset's effects are found again by id and the chain rebuilt (its edits kept).
  - Until the commit the flash holds no valid library; a failed write leaves an empty one, never a broken one.

## Making a module

```
python tools/wvfx.py build src/blocks/stereo_util.c           -> out/fx/stereo_util.elf
python tools/wvfx.py lib out/wvlib.bin out/fx/a.elf out/fx/b.elf
python tools/wvfx.py show out/wvlib.bin
```

- **`build`:**
  - Compiles the block with `src/sdk/wvfx_module.c` (the header, `-DWVFX_DESC=<file name>_block`) and
    `src/sdk/wvfx_rt.c` (memset / memcpy).
  - Uses the Arm Toolchain for Embedded's clang for the Cortex-M7 with its FPU, without movw / movt (addresses come
    from literal pools).
  - Links with the toolchain's ld.lld and `src/sdk/wvfx.ld`, keeping the relocations, then rewrites the result into the form the loader
    takes.
- **`new`:** `python tools/wvfx.py new "My Block" --menu DRV` writes a block's source to start from: a level and
  a one-pole tone moving over one block, the bypass, the state, its descriptor named after the file
  (`my_block_block`), an id from the name in the users' range `0x8000..0xFFFF` (`--id` to choose), and in its
  header how to measure it.
- **Measuring while working on it** (docs/bench.md): the Studio's Performance tab takes the `.c` itself (built by
  `build` at every run, the compiler's errors shown) and with **Watch** measures it again whenever it is saved,
  each run against a reference: the cycles per block on the pedal, and the output's CRC (the same means the same
  output, bit for bit: an optimisation that keeps it changed nothing audible). From a terminal:
  `python tools/bench.py my_block.c --watch`. Nothing is written to the flash; the module runs from RAM.
- **The Studio:** the Effects tab installs `.elf` files and removes modules. It reads the pedal's library,
  changes it and writes it whole (`studio/waveod_studio/wvlib.py`, also used by `tools/wvfx.py`).
- **Emulator only:** `WAVEOD_EMU_WVLIB=LIB.bin python -m waveod_studio --emu FW.bin` starts the emulated pedal
  with a library in its flash.

## The first block: Stereo Util (VOL › Utility)

Gain (-24..+12 dB), Balance, Width (0..200 %, mid / side), Polarity (Normal / Invert L / Invert R / Invert L+R),
Channels (Stereo / Mono / Left / Right / Swap). All five are one 2 × 2 matrix on (L, R), moving over a block
when a knob or the switch changes; bypassed it is the identity.

## Gate SC and Comp SC (DYN › Sidechain)

Both have a KEY: Input, the clean guitar at the chain's input (`io->aux`), or Chain, the signal at the block.

- **Gate SC:**
  - Threshold, Range (90 dB = silence), Attack, Hold, Release.
  - It opens at the threshold and closes 6 dB lower after the hold.
  - Keyed by the input, it can sit after a high-gain amp and still open and close on what is played, not on the
    amp's hiss.
  - It starts open, and bypassed it glides back to unity.
- **Comp SC:**
  - Threshold, Ratio, Attack, Release, Knee (quadratic), Makeup, Mix (parallel compression).
  - Feed-forward and stereo-linked.
  - The key's peak falls with the release time (a decoupled peak detector, so a steady tone is measured at its
    peak); the reduction rises with the attack.
  - Bypassed it fades to the dry signal over a block.

Both are built in and build as modules too (2.4 / 2.6 KB).

## Auto Swell (DYN › Swell)

Every note fades in from silence, like a volume pedal swept by itself (`blocks/auto_swell.c`, built in).
- **Knobs:**
  - Sensitivity (the key's floor, -30..-70 dB, and the jump that counts as a new note, 12..4 dB);
  - Attack (10..4000 ms, or a division of the tempo with Sync);
  - Curve: Linear, Log (u³, a volume pedal's audio taper) or S-Curve;
  - Depth (where each swell starts; -90 dB = silence);
  - Trigger: Every Note, or After Silence (only a note out of silence swells, the classic way);
  - Key: Input (the clean guitar, `io->aux`) or Chain.
- **Detector:** the key's peak through a fast follower (0.2 ms up, 30 ms down) and a slow one behind it (40 ms).
  - A note starts when the fast one crosses the floor after silence (10 ms below the floor - 6 dB).
  - In Every Note, it also starts when the fast one jumps over the slow one, so a new pick over a ringing note
    swells again.
  - No new note for 60 ms after one.
  - On guitar it sees a pick 0.2-1.5 ms after the string starts.
- **Look-ahead:** the audio goes through a 6 ms line, the key does not.
  - A new note over a raised gain ducks it to the depth along a smoothstep in 4 ms, all before that note comes out
    of the line. Without it (the first version) the new pick passed at full level for up to 3 ms and the ringing
    note was cut in 2 ms: a click on every re-trigger.
  - The swell starts as the note comes out of the line and runs to unity along the curve.
  - The 6 ms are heard only while the block is on, where the swell hides every attack anyway.
- **Gain:**
  - In silence the gain falls to the depth (80 ms), so a note out of silence starts there.
  - It starts at unity, and the detector waits 60 ms after loading, so a note ringing while a preset loads does
    not dip.
  - Bypassed, the output crossfades to the direct signal in 20 ms and is then the input itself, with no delay.
- **Measured on five guitar DIs** (300 re-triggers): the new pick 130-157 dB down in the 3 ms after it comes out of
  the line (0 dB before the look-ahead); the content above 4 kHz around each re-trigger never above the ringing
  note's own (up to +22 dB before).
- **Place in the chain:** before the delays and reverbs, so their tails ring over the next swell instead of being
  cut by it.

## FX Loop, SND and RTN (the original's routing entries)

`blocks/fx_loop.c` runs the three in place of the original's modules (`WVFX_REPLACE`), with their knobs and
levels: Send Level x the chain onto FX SEND; Return Level x FX RETURN; Mix as the original (dry = min(1,
2 (1 - mix)), return = min(1, 2 mix): 0 the dry signal, 50 both at full level, a parallel loop, 100 the return
alone, a series loop). SND sends and passes the signal; RTN mixes the return and sends nothing. After the
original's knobs waveod adds Return Phase (Normal / Invert, FX Loop and RTN), for a parallel loop through a pedal
that inverts the polarity. What differs from the original:
- every gain moves over one block (knobs and the switch): no clicks;
- the send is added to the FX send, which the engine zeroes every block: two send blocks mix there instead of the
  last one winning, and a bypassed block leaves it alone instead of clearing it;
- the send is the chain's mono sum, (L + R) / 2, where the original took the left channel (the same in a mono
  chain).

The chain screen now offers the three menus (FX Loop, Send, Return) like the others.

## Circuit blocks (DRV › Circuit)

Six modules that run a drive pedal's circuit in real time (`sdk/wvdk.h`, the DK method; `sdk/wvos.h`, the
oversampling): Dark Muff, Dark Muff Lite, Green Drive, Rodent Dist, Round Fuzz, Treble Boost. Their matrices are
built again in `poll` when a knob moves, into a second set the audio switches to at a block. See docs/drives.md.

## Chorus (MOD › Chorus)

A module: a light multi-type chorus, one delay line per channel read by 1..4 voice pairs through a 4-point cubic,
23 types (sweep law, voices, filters, clip). No poll: the knobs' filters are rebuilt in `process` when one moves.
See docs/chorus.md.

## Flanger, Phaser, Rotary, Vibe, Tremolo (MOD)

Modules sharing `blocks/modfx/modfx.h` with the Chorus: a 32-type flanger (feedback loop in passes of 8 frames,
Thru-Zero), a 13-type phaser (2..12 all-pass stages, the stage count a constant of the inner loop) and a
rotating speaker (drum and horn, Doppler and level from a distance table), a lamp-and-photocell vibe (four
stages, each its own coefficient) and a tremolo / panner. See docs/modfx.md.

## Delay (DLY › Delay)

A module: 24 types on one engine (two heads per channel with a crossfade on Time jumps, cubic reads, the
feedback matrix by mode, diffuser, compander, ducker, sweep filter), the stages each type uses and nothing else.
See docs/delay.md.

## Reverb (RVB › Reverb)

A module: 50 types on one 16-line feedback-delay network (early reflections, input / early diffusers, modulated
lines by Quality, damping and low shelf per line, Householder feedback, the early-tap Hadamard matrix from High
on). The type table `blocks/reverb_types.h` is generated. See docs/reverb.md.

## Plate and Spring (RVB › Plate, RVB › Spring)

Two modules sharing `blocks/modfx/rvb.h`. Plate: 8 types, 16 lines at half the rate, each with a chain of
first-order all-passes (the dispersion), damping and low shelf, Householder feedback, R from short output lines.
Spring: 10 types, mono at a quarter of the rate, an input drive, four-line springs or pair tanks with a
Schroeder all-pass each, a tone filter per type. The type tables `blocks/plate_types.h`, `blocks/spring_types.h`
and the filters `blocks/modfx/rvb_fir.h` are generated. See docs/plate.md.

## Synth (FX › Synth)

A module: the guitar as a monophonic synthesizer.
- **Tracker** (`blocks/synth/track.h`): the clean input's pitch (`io->aux`), from a normalised squared-difference
  function kept in 64-bit integers sample by sample at 11025 Hz, with a window two periods long at each lag.
  That gives about 5 ms of latency on the high strings and 20-30 ms on a low E.
- **Voice:** two PolyBLEP oscillators, glide, Snap to semitones, and a 4-pole ZDF ladder whose cutoff
  follows the note and an envelope.
- **Level:** the guitar's envelope (Follow) or the note's peak (Hold).
- **Size:** 15 knobs, 18 KB of state, no buffer.

See docs/synth.md.

## Tone Capture (the Clone slots)

The Clone menu's 50 tone captures (`fw/tcap_store.c`, ids `0x1E0000…`) run on a built-in engine block
(`engine/tonecap_block.c`), picked per item like the NAM block: `blocks_clone_engine` asks whether the slot's data
is a `TCAP` record (`fw/tcap_format.h`) and returns it, else the NAM block, else nothing (the original's Clone
module runs the item). The record is 1184 bytes: a 160-byte header (mode, source id and name, level, CRC-32) and
512 `int16` taps — the minimum-phase FIR the Stomp / Amp wizard measured, at a 0.99 peak.

- **What it runs:** the mono sum of the chain, (L + R) / 2, through the 512-tap FIR (direct, on a circular line),
  the three tone bands, the dry / clone crossfade and the level; both outputs get the result. A record whose magic,
  version, tap count or CRC is wrong does not run (`init` returns non-zero): the slot passes the signal, never a
  wrong curve.
- **Knobs:** the Clone entry's five, no parameters of the block's own, so presets, the edit screen and the PC
  editor keep them:

  | Clone knob | Tone Capture | Range |
  |---|---|---|
  | Gain | MIX | 0 = the dry signal, 100 = the capture alone (the Clone entry starts at 50: a preset that wants the capture alone sets 100) |
  | Volume | LEVEL | −24 dB at 0, 0 dB at 50, +12 dB at 100 |
  | Bass | LOW | low shelf 100 Hz, ±12 dB |
  | Middle | MID | peak 800 Hz, Q 0.7, ±12 dB |
  | Treble | HIGH | high shelf 4 kHz, ±12 dB |

  A band at 50 is 0 dB and is not run. MIX and LEVEL move over one block; a tone band is designed again in `poll`
  when its knob moves, with the original's filters (`dsp/biquad.h`).
- **The source is the preset's:** the block does not load the model that was captured — the preset has it before
  this one, and the header's `source_id` and `source_name` only name it. The header's `level_db` is not on the taps
  either (the minimum-phase FIR normalises its overall gain away): Apply writes it on the Clone item's Volume by the
  block's LEVEL curve (within that knob's −24..+12 dB), so the clone's loudness is the real rig's from the first
  block (docs/tone_capture.md).
- **State:** 4.2 KB in the state pool per instance (the taps and the delay line are 4 KB, the bands and the last
  knobs the rest), no buffer. 512 MAC per frame: 22.6 M MAC/s, and the design's estimate is ~4 % of the 600 MHz
  core — an estimate, not a measurement. The emulator counts 183 046 instructions per 64-frame block with the tone
  bands at rest and 186 947 with all three running, against 37 637 for the Brit 45 amp on the same signal; the
  pedal's procedure is in [bench.md](bench.md#the-tone-capture-block). The 50 slots cost nothing until one is in a
  chain.

## IR 2k (the Clone slots)

A 2048-tap impulse response (46.4 ms) in one of the original's Clone slots runs on a built-in engine block of its
own (`engine/ir2k_block.c`), picked like the tone capture: `blocks_clone_engine` asks whether the slot's data is an
`IR2K` record (`fw/ir2k_format.h`) and returns it, else the NAM block, else the tone capture block, else nothing
(the original's Clone module runs the item). The record is 6280 bytes: a 0x88-byte header (magic, version, 2048
taps, the rate, the name, the CRC-32, the direct sound's lag) and 2048 taps of 3 bytes. The cabinet wizard's save
page writes it (Clone · 2048, docs/tone_capture.md); the User IR slots keep their 1024 taps.

- **What it runs:** the left input through the IR, on both outputs, as the original's Cab module does — uniformly
  partitioned overlap-save with **32 partitions of 64** (the 128-point real FFT), the same level law and the same
  two filters as the Cab / User IR engine (`engine/cabir.c`), so an IR heard here has the volume of the same IR in
  a User IR slot. The partitions are fixed at 64 frames (what the audio engine gives), and `init` refuses a caller
  whose largest block is another size, so such a slot fails like a damaged record rather than passing unprocessed.
  A record whose magic, version, tap count, rate or CRC (of the header and the taps) is wrong does not run either:
  the slot passes the signal, never a wrong cabinet.
- **Knobs:** the Clone entry's Volume (knob 1, the level) and the block's own two, after the entry's five — 7 in
  all, inside the presets' limit:

  | Clone knob | IR 2k | Range |
  |---|---|---|
  | Volume | the level: 0.27 × VOLUME / 100, the original's ramp | 0..100 |
  | Low Cut | the Cookbook high pass, then the high cut | 19..2000 Hz |
  | High Cut | the Cookbook low pass | 2000..20001 Hz |

  The entry's Gain, Bass, Middle and Treble are not this block's: an IR2K is a cabinet, not a correction. A Clone
  item's defaults for the two cuts are 19 Hz and 20.001 kHz (nothing cut), set when a preset falls back to it
  (`model/rig.c`).
- **Models screen:** a Clone item holding one is in its own type, **IR 2k**, named as the slot was stored
  (`scr_browse.c`, `catalog_clone_kind`), so the 2048-tap IRs, the NAM captures and the original's captures do not
  mix.
- **State:** 34 816 B in the state pool per instance (the IR's and the input's spectra, 32 × 130 floats each, and
  the 128-sample history), no buffer; cabir's 1024-tap state is 30 896 B. The FFT's tables live in the state too
  (224 words), so the block has no mutable static.
- **Code:** 1 624 B of Thumb-2 (`init` 616, `process` 1 008) and 136 B of constants, measured by compiling the file
  for `thumbv7em` with clang `-Os` (no Arm toolchain in this environment: an estimate, not the linker's number).
  The whole audio path is in ITCM, as the other engine blocks'.

## Pro EQ (EQ › EQ)

A module: the global EQ as a block, for any place in the chain. The same eight stages (low cut, low shelf, four
bands, high shelf, high cut) and level, the same designs and filter; the Q fixed at 0.71 and the switches at the
knobs' ends, since a slot has 15 knob words. See docs/pro_eq.md.


## Memory

The firmware's ITCM was nearly full (5.6 KB left) when these blocks and the modulators came in. The code the audio
interrupt never runs moved to SDRAM with the screens' pragma (`platform/sdram_code.h`): the editor protocol
(`editor/*.c`), waveod's preset format and control-table conversion, the library writer, the modulator routes.
That left 66 KB of ITCM. The OCRAM's `.bss` was full too (20 bytes left): the buffers only the main loop uses
moved to SDRAM (`SDRAM_BSS`, `platform/sdram.h`), the editor protocol's 96 KB of link and server buffers first, then
the rig, the screens' state, the tuner and the preset store's work buffers. The `.bss` went from 216 KB to 80 KB
(136 KB free); what stays is what the interrupts use.

## Verification

- `tests/test_blocks.c` (host):
  - every built-in's descriptor: ids, knobs not shared, defaults in range, one option per value;
  - Stereo Util's matrix: swap, polarity, gain, width, balance, bypass, the ramp;
  - Gate SC: opens with a loud key, closes with a quiet one, its range, keyed by the chain, bypassed;
  - Comp SC: -6 dB at 4:1 over -20 dB gives 10.5 dB of reduction, unity below the knee, mix 0 = dry, keyed by a
    quiet input only the makeup, bypassed;
  - Auto Swell: no dip on loading, the depth in silence, a note out of silence at 0.125 half way along Log,
    unity after the attack, a steady low E never re-triggering, a new pick over a ringing note swelling again
    (Every Note) or not (After Silence), Depth -20 dB with Linear, Sync 1/4 at 120 BPM, bypass; a pick over a
    ringing note: nothing of it in the 3 ms after it leaves the line, the duck no steeper than the ringing sine;
  - FX Loop, SND, RTN: send x level, the Mix curve, Return Phase, bypass (dry, nothing sent), a knob ramping
    over one block;
  - the catalog: the built-ins after the library's entries, resolved by id, their parameters' text, a Cab
    item with its engine block and without it, the FX Loop / SND / RTN entries run by their replacement block;
  - a missing id kept, an unknown id of the original's still falling back;
  - a library image as packed: options, unit, CRC, a changed byte refused;
  - CRC-32 against the standard check value.
- `tests/test_tonecap.c` (host): a 512-tap record against the direct convolution in double (1e-4 at most); a
  damaged CRC, half a record, another version or tap count refused; `blocks_clone_engine` choosing the tone
  capture block, the NAM block or neither; MIX 0 / 50 / 100, LEVEL −24 / 0 / +6 / +12 dB; Bass, Middle and Treble
  each lifting its band and leaving the others.
- `tests/test_ir2k.c` (host): the record's format (0x88-byte header, 6280 bytes of the slot's 8192, the fields,
  the pad and the original's two IR-length words at zero, the quantisation at 2^-23 with the 0.95 peak); the block
  against a direct convolution in double (1e-4 with the cuts away from DC, 96 dB under the signal at the
  defaults); a damaged CRC, a short record, another magic, version, tap count or rate refused; the catalog's kind
  (`CLONE_IR2K`), the item's name, engine and 7 knobs in order, and a NAM capture replacing it.
- `tools/check_blocks.py FW.bin --wvlib LIB.bin`: the whole firmware in the emulator, presets stored and
  loaded over USB like the Studio. The reference is a preset without blocks (01A's stock modules keep state
  across loads, so 01A never plays the same twice):

  | case | result |
  |---|---|
  | Stereo Util, gain -6 dB, Invert L | -134 dB from the expected output (+1.4 k instructions per block) |
  | two instances: balance R50, then Swap | L bit for bit, R -158 dB |
  | the block off | the reference, bit for bit |
  | installed over USB while its preset is the edited one | read back byte for byte; the preset plays it without a reload |
  | the module against the built-in, both cases | bit for bit (the module: 35.6 k against 35.9 k instructions) |
  | removed (an empty library), or an id nothing has | MISSING, kept in the preset with its knobs, the signal passes |
  | 01A + Stereo Util | +1.3 k instructions per block |

- The Cab / IR engine on the interface: `tools/check_spill.py` (01A, with its cab) gives the same three WAV
  files as before the move, sample for sample.
- The models screen and the edit screen in the simulator (VOL › Utility › Stereo Util, "0.0 dB", "Center",
  "100%", "Normal", "Stereo"); the Studio's Effects tab against the emulated pedal.
- Not on the pedal yet: see docs/verification.md, "Effect blocks on the pedal".
