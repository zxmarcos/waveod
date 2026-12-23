<p align="center"><img src="assets/logo/waveod_logo.png" width="160" alt="waveod"></p>

# waveod

**A new brain for the Sonicake Matribox II Pro (QME-200).** waveod is an open firmware for the pedal, written
from scratch in C: a new interface, a new effect engine and a PC app of its own, on the hardware you already own.
Nothing is lost on the way: your presets, IRs and Clone captures stay where they are, every stock effect is
still there, and the stock firmware is one update away.

> waveod is an unofficial open-source project, provided as is: read the [disclaimer](#disclaimer) before you
> install it.

<p align="center">
  <img src="docs/images/pedal_preset.png" width="400" alt="Playing a preset">
  <img src="docs/images/pedal_lanes.png" width="400" alt="Three rows of effects in parallel on the chain screen">
</p>

## Why waveod

- **Every stock effect, in readable C.** All 59 amps, 4 bass and acoustic preamps, 24 drives, 23 modulations, 17 delays,
  12 reverbs, 14 dynamics, 8 filter and pitch effects, 6 wahs and 5 EQs were rewritten from the stock firmware,
  bit for bit the same sound, and then optimised: about 30% fewer CPU cycles than the originals.
- **NAM in the Clone slots.** A native Neural Amp Modeler engine plays your `.nam` captures, at 44.1 kHz or at
  48 kHz through a resampler, in 20 Clone slots instead of 10; waveod Studio also converts any `.nam` into a
  capture the stock Clone engine plays.
- **Capture your rig.** A wizard in GLOBAL › LATENCY measures a cabinet and microphone into a User IR, an
  internal drive / amp model against your real drive pedal or amp's FX loop, or one instrument against another
  (two takes of the same phrase) into a 512-tap capture, and plays it back in a Clone slot (50 memories).
- **Cabinets with two virtual mics.** waveod's own Cab / IR engine: two mics on a cab (or on two different cabs
  and IRs), each with position, distance, angle and one of five types, mixed with a delay and phase between them,
  for the CPU of one.
- **Pitch and polyphony.** Pitch Pedal for an expression pedal, and a new polyphonic engine that follows chords:
  Poly Shift, Poly Octave, Poly Harmony, Poly Organ and Poly Synth, plus Scale Harmony for lines in a key and the
  monophonic Synth.
- **Drives that run the circuit.** Big Muff, TS808, RAT, Fuzz Face and Rangemaster simulated component by
  component, in real time.
- **Light, rich modulation and ambience.** Chorus (23 types), Flanger (32), Phaser, Rotary, Vibe, Tremolo,
  a 24-type Delay, a 50-type Reverb, Plate and Spring, each at a fraction of the CPU of a full implementation.
- **Routing your way.** A 2 x 6 grid with series, parallel and dual L/R chains, drag and drop on the touch
  screen: drop a block on another to swap them, or into the gap between two to insert it there. Lanes
  (experimental) add a third row and let each row start at the guitar input, the FX return or the AUX IN and end
  in the outputs or the FX send: around an amp with four cables, or effects of its own for the AUX IN.
- **A preset is a performance.** Four scenes per preset, four modulators (LFO, envelope, step sequencer, and an
  ADSR a footswitch or a MIDI CC plays) that move any knob, and a control table for footswitches, expression
  pedals and MIDI (learn, MIDI out), with footswitches that can switch between two functions. Expression pedals
  answer within about 20 ms. Favorite blocks, saved by name, go into any preset.
- **Musician's tools built in.** A tuner that reads all six strings at once when you strum (or one, with needle
  or strobe), a looper with tempo sync, half speed and reverse, a drum machine with your own rhythms from MIDI
  files, global EQ, a live spectrum analyser, delay and reverb tails that ring over the next preset, and an
  input → output latency meter.
- **Tones to share and compare.** Preset packs carry a preset with its NAM captures, IRs and effect modules to
  another pedal; Reamp plays a sound file through the chain over USB; Level volumes measures the presets'
  loudness and evens them out.
- **Open to your own effects.** A small C SDK (`src/sdk/wvfx.h`): build a block, install it from the PC without a
  firmware update, and measure its CPU cycles on the pedal itself. Share it, and find the ones other players made,
  in the community effect library, [wvlib](https://wvlib.vercel.app/).
- **Safe by design.** Crash protection (a fault restarts the pedal and skips a preset that keeps crashing), the
  bootloader write-protected in the flash chip, and the recovery mode always available.

## On the pedal

| | |
|---|---|
| <img src="docs/images/pedal_spectrum.png" width="400" alt="Editing a drive with the spectrum analyser"> | <img src="docs/images/pedal_mic.png" width="400" alt="The virtual mics of the Cab / IR engine"> |
| Edit any block with a live spectrum of its input and output | Place two mics on the speaker: position, distance, angle, type |
| <img src="docs/images/pedal_adsr.png" width="400" alt="An ADSR modulator started by footswitch A"> | <img src="docs/images/pedal_insert.png" width="400" alt="Inserting a block between two others on the chain"> |
| An ADSR played by footswitch A, drawn as it moves | Drop a block between two others to insert it |
| <img src="docs/images/pedal_scenes.png" width="400" alt="Scenes"> | <img src="docs/images/pedal_tuner_poly.png" width="400" alt="The tuner reading six strings at once"> |
| Four scenes per preset, one footswitch each | Strum the open strings: the tuner reads all six |

The screens are 480 x 272, captured from waveod running in its PC simulator and, where
sound is needed, in its ARM emulator.

**How to use it:** the [user manual](docs/manual/README.md) walks through every screen, what each button, knob and
footswitch does there, in plain words.

## waveod Studio

The PC companion for Windows: edit the chain on its 2 x 6 grid, organise and back up presets, share them as preset
packs, install effect blocks, convert and load NAM captures, manage IRs and rhythms, set the controls and the
modulators, set the global options, and profile the CPU cost of every block. Each [release](https://github.com/zxmarcos/waveod/releases) has it ready to run
(`waveod-studio-vX.Y.Z-windows.zip`: unzip, open `waveod-studio.exe`, no Python needed); from the sources it is
`python -m waveod_studio --web` (`studio/`).

<p align="center">
  <img src="docs/images/studio_grid.png" width="820" alt="waveod Studio: the chain">
</p>
<p align="center">
  <img src="docs/images/studio_presets.png" width="820" alt="waveod Studio: presets">
</p>

- **Reamp** (the status bar's button, on any screen): a sound file (WAV, MP3, FLAC, OGG, M4A) looped into the
  pedal's chain over USB, to try tones without playing; drag over the wave to loop a part, and watch the level
  that reaches the chain and the preset's loudness.
- **Level volumes** (Presets): the presets you pick play the Reamp loop one at a time while the Studio measures
  their loudness (LUFS) at the pedal's output, then sets each preset's VOLUME to a common target; one click
  undoes it. See [docs/preset_level.md](docs/preset_level.md).
- **Preset packs** (Presets › Export… / Import…): a `.wvpack` file with a preset and the NAM captures, IRs and
  effect modules it uses; importing shows where each one goes on this pedal before anything is written. See
  [docs/preset_pack.md](docs/preset_pack.md).
- **The original firmware's presets** (Presets › Import…): the `.prst` files the original editor exports, with a
  list of what each block becomes on this pedal before anything is written. See
  [docs/native_presets.md](docs/native_presets.md).
- **TONE3000** (NAM and IRs › Browse TONE3000): pick a NAM capture or an IR in the
  [TONE3000](https://www.tone3000.com) catalog, in a window of the Studio, and write it to a slot after the usual
  confirmation; the creator and license come with it. Powered by TONE3000. See [docs/tone3000.md](docs/tone3000.md).
- **Controls and modulators**: every key's links, the footswitch modes, and each modulator drawn as it plays,
  the ADSR with its stages and its trigger.
- **New versions**: when it opens, the Studio asks GitHub for the latest release and, when the pedal's firmware
  or the Studio itself is older, shows what changed. Update the pedal downloads the firmware, checks it against
  the release's `SHA256SUMS.txt` and writes it after the usual confirmation; Download the Studio gets the new zip
  in your browser. Only GitHub's public release information is asked for, nothing about you or the pedal is sent;
  the Pedal tab turns the check off and has Check now.

<p align="center">
  <img src="docs/images/studio_reamp.png" width="820" alt="waveod Studio: Reamp playing a loop through the chain">
</p>
<p align="center">
  <img src="docs/images/studio_level.png" width="820" alt="waveod Studio: levelling the presets' volumes">
</p>
<p align="center">
  <img src="docs/images/studio_adsr.png" width="820" alt="waveod Studio: an ADSR modulator triggered by footswitch A">
</p>

## Under the hood

waveod drives the whole pedal itself: the i.MX RT1062 at 600 MHz, the converters, the 480 x 272 touch screen
(an interface built with [LVGL 9.2](https://lvgl.io)), the footswitches and LEDs, USB audio and MIDI, and the
editor protocol. It reads and writes the stock firmware's own flash formats, so both firmwares keep reading each
other's presets, and it still loads the stock effect modules exactly the way the stock firmware does. Each part is
checked against the original: in a PC simulator, in an ARM emulator running the real firmware image, against the
stock code itself, and on the pedal (see [docs/verification.md](docs/verification.md)).

## Layout

| Path | Contents |
|---|---|
| `src/platform/` | Hardware interface used by everything else (time, flash, display, touch, controls, audio) |
| `src/board/qme200/` | The pedal: start-up, MPU/caches, clocks check, pins, LCD, touch (GT911), controls, codecs, audio DMA, linker script |
| `src/host/` | PC simulator back end: firmware file as flash, PNG screenshots, scripted controls |
| `src/fw/` | Flash data formats of the stock firmware: effect library, presets, record store, IRs, Clone captures |
| `src/engine/` | Effect host: module loader, memory pools, chain, audio block processing |
| `src/nam/` | NAM A2-Lite inference and the 44.1 / 48 kHz resampler (the Clone slots' NAM captures) |
| `src/model/` | The edited preset ("rig"), parameter formatting, signal-flow topology, footswitch / knob assignment |
| `src/input/` | Control events (presses, long presses, encoder detents with acceleration) |
| `src/ui/` | LVGL screens, widgets, touch gestures, theme and fonts |
| `src/app/` | Wiring of the layers and the main loop |
| `src/blocks/` | Effect blocks: the stock effects' ports and waveod's own (circuit drives, modulation, delay, reverb, pitch and polyphonic blocks, synths) |
| `studio/` | waveod Studio (Python back end, Svelte interface in `studio/ui`) |
| `fwports/` | The experimental converter of other firmwares' effects |
| `tests/` | Host unit tests |
| `tools/` | Firmware packer, ARM emulator harness, loader and record store cross-checks, font / table generators |
| `third_party/lvgl` | LVGL v9.2.2 (git submodule) |
| `assets/fonts` | Barlow Semi Condensed (SIL Open Font License) |
| `assets/logo` | The waveOD logo (boot animation, `tools/mkimages.py`) |

## Building

Requirements: CMake 3.25 and Ninja (Visual Studio 2022 installs both), the
[Arm Toolchain for Embedded](https://github.com/arm/arm-toolchain) for the firmware (`ATFE_ROOT`, default
`D:/DevTools/ATfE-23.1.0-Windows-x86_64`), clang for the PC builds (Visual Studio's "C++ Clang Compiler for
Windows" component, or `WAVEOD_HOST_CC`) and Python 3 for the tools. Clone with `git clone --recursive` or run
`git submodule update --init`.

```sh
cmake --preset fw   && cmake --build --preset fw      # build/fw/waveod.elf (and waveod.map)
cmake --preset host && cmake --build --preset host    # build/host/waveod-sim.exe, build/host/waveod-tests.exe
build/host/waveod-tests blobs/QME-200_FW_USB_V1.2.2.bin
build/host/waveod-engine-tests                        # the audio path through the real engine
python tools/mkfw.py blobs/QME-200_FW_USB_V1.2.2.bin out/QME-200_waveod.bin
python tools/portfw.py blobs/QME-200_FW_USB_V1.2.2.bin out/QME-200_waveod_ports.bin   # the stock effects on the ports
```

`python tools/wvbuild.py fw|host` does the same (configure when needed, then build); the tools find the builds and
the toolchains through it.

`mkfw.py` replaces the application section of `BASE.bin` (any QME-200 update file) and keeps its effect
library, IRs and factory presets; it also carries over the drum machine's sounds and patterns from the base's
application. The result installs with the stock PC editor like any update.

### Simulator

```sh
build/host/waveod-sim --fw QME-200_FW_USB_V1.2.2.bin --out out/shots shot:home press:MENU shot:chain
```

Commands: `press:B`, `hold:B` (B = MENU EXIT EFX SAVE DRUM GLOBAL CTRL EXP A B C D UP DOWN), `turn:E:N`
(E = MENU K1 K2 K3), `pot:P:V`, `tap:X,Y`, `long:X,Y`, `drag:X0,Y0:X1,Y1`, `down:X,Y` / `move:X,Y` / `up` (a touch in steps, for shots mid-drag), `wait:MS`, `shot:NAME`, `loop:OUT:N` (a cable from OUT = L, R or SEND back to the input, N samples beyond the
buffers; `loop:off`), `wav=PATH` (a WAV into the input from then on). Options: `--lang N` (the interface language,
0 = English), `--flash DUMP` (a pedal's flash in place of the update file's). Effects are not processed on the PC
(the modules are ARM code); use the emulator for that.

### ARM emulator

```sh
python tools/emu.py out/QME-200_waveod.bin shot:boot audio:20 press:B shot:preset_b
```

Runs the packed firmware in Unicorn as the bootloader would start it, including the stock effect modules, with
the same commands plus `audio:N` (N audio interrupts with a test tone; prints the output level and the
instruction count of a block) and `play:MS` (audio blocks interleaved with the main loop; after `loop:OUT:N` they
carry the cable instead of the tone). The touch commands go through a model of the GT911 on its I2C pins, so they
exercise the real driver.

## Controls

Footswitches, pairs, expression pedals, modulators and MIDI CCs are keys of a control table (global or per
preset), each with its links; a footswitch is FREE or ALTERNATE (two functions, held 2 s to switch). The same
page covers the looper (tempo sync with the drum machine, half speed on BANK +, reverse on BANK -) and the
favorites (★ on EDIT saves a block, ★ FAVORITES in SELECT EFFECT puts it into a preset). See
[docs/controls.md](docs/controls.md).

## Cab / IR

Cab and User IR blocks run on waveod's own engine (the original's sound, measured against it, at any block
size), with two virtual mics and the MIC screen. Each mic has its position, distance, angle and type (57, 421
Dynamic, 121 Ribbon, 160 Ribbon, 414 Cond); MIC B can sit on another cab or user IR, with the A/B mix, B's
delay (0 to 1 ms) and phase. The two are mixed into one IR, so two mics cost the CPU of one. See
[docs/cab.md](docs/cab.md).

## Tone capture

The wizard (GLOBAL › LATENCY › Tone Capture) measures a rig and plays it back, with 50 memories of its own:

- **Cabinet / IR**: a 0.5 s log sweep goes out SEND, into a power amp, the cabinet and a microphone preamp on
  RETURN; the measured impulse response is saved into a User IR slot (1024 taps, 24 bits, 0.95 peak) or, with
  Clone · 2048, as a twice as long 2048-tap IR (46 ms) in a Clone slot, played by a block of its own (the slot
  loses its NAM / Clone capture). A SEND → RETURN loopback calibration divides the pedal's converters and the
  cable out of it.
- **Stomp and Amp**: the internal drive (or amp) model is the source, and the wizard puts the SEND at the head of
  the preset so the real pedal (or the amp's FX loop) hears the same guitar. Play for a few seconds, Stop, and the
  correction between the model and the FX return is saved as a 512-tap capture; Apply leaves the source, the
  capture in a Clone slot right after it with Gain at 100 and Volume at the measured level. The take is refused if
  the two sides are not the same performance (a real coherence gate) or if the source is silent.
- **Guitar / Acoustic**: two ten-second takes at the input, the target instrument and then your own, the same
  mixed phrase both times, with a pause between them to swap instruments. Each take is split in halves and refused
  if the performance drifts (a 3 dB gate over 1/3-octave bands), if the input clips or if there is no sound; the
  correction between the two spectra is saved as a 512-tap capture and Apply puts it at the head of the chain, so
  the instrument goes through it first.

The analysis runs in the looper's SDRAM buffer while it is empty, so a recorded loop has to be erased first. See
[docs/tone_capture.md](docs/tone_capture.md).

## Spectrum analyser

FFT in the edit screen puts a live spectrum of the block's input and output (or the preset's) in the upper half,
with the active row of knobs below: tap for a cursor, hold to freeze. See [docs/spectrum.md](docs/spectrum.md).

## NAM captures

A Clone slot that holds a NAM capture (the A2-Lite network of a `.nam` file, written from waveod Studio's NAM
tab or with `python -m waveod_studio nam amp.nam --slot N`) runs on waveod's own NAM engine, at 48 kHz through a
resampler for captures trained at 48 kHz; a slot holding a 2048-tap IR (Tone Capture's Clone · 2048) runs on its
own IR block; the other Clone slots keep the original's engine. There are 20 slots:
the original's ten, untouched, and ten more in the same Clone area. On the pedal they are under CLONE › NAM with
their rate. See [docs/nam.md](docs/nam.md); converting a `.nam` for the original's engine:
[docs/clone_fit.md](docs/clone_fit.md).

## Effect blocks of waveod's own

waveod's own effects run through one interface (`src/sdk/wvfx.h`), built into the firmware or as modules in a library
in the flash that waveod Studio installs (Effects tab) without a firmware update; they show after the original's
effects in each category: Stereo Util (VOL › Utility), Gate SC and Comp SC (DYN › Sidechain, keyed by the clean
input), Auto Swell (DYN › Swell). FX Loop, SND and RTN run on waveod's own block in place of the original's modules (same knobs, gains
ramped, Return Phase added). See [docs/blocks.md](docs/blocks.md).

**Community effect library:** [wvlib.vercel.app](https://wvlib.vercel.app/) is where waveod users share the effect
blocks they build with the SDK; a block downloaded there installs from waveod Studio's Effects tab like any other
module.

## Circuit blocks

Drives that run their pedal's circuit, component by component, in real time (DRV › Circuit, modules for the
Effects tab): Dark Muff and Dark Muff Lite (Big Muff Pi), Green Drive (TS808), Rodent Dist (RAT), Round Fuzz
(Fuzz Face, germanium), Treble Boost (Rangemaster). Each is checked against its whole circuit in a reference
simulator. See [docs/drives.md](docs/drives.md).

## Modulation blocks

Light versions of modulation, delay and reverb effects, each measured against a full reference implementation
at a fraction of its cost (modules for the Effects tab). MOD has six: Chorus (23 types, 12.6 k instructions per
block with 2 voices), Flanger (32 types, 12-16 k), Phaser (13 types, 5-9 k), Rotary (15.6 k), Vibe (3 types,
8-9 k) and Tremolo / Panner (4 k). DLY has Delay: 24 types (digital, tape, bucket-brigade, ping-pong, dual,
sweep, ducking, diffused, rotating), 16-51 k. RVB has Reverb: 50 types on a 16-line network, 48-103 k by quality;
Plate: 8 types, dispersive lines at half the rate, 94-128 k; Spring: 10 types (four-line springs and pair tanks)
at a quarter of the rate, 42-101 k. See [docs/chorus.md](docs/chorus.md), [docs/modfx.md](docs/modfx.md),
[docs/delay.md](docs/delay.md), [docs/reverb.md](docs/reverb.md) and [docs/plate.md](docs/plate.md).

## Synth

FX › Synth turns the guitar into a monophonic synthesizer.
- **Tracking:** it follows the pitch of the clean input, so it can sit after a drive or an amp. The latency is
  about 5 ms on the high strings and 20-30 ms on a low E.
- **Voice:** two oscillators (twelve waves: saw, square, pulses, PWM, triangle, sine, supersaw, sync, organ,
  formant voice and more) with interval and detune (a sub octave at -12), glide, and
  Snap to semitones, through a resonant 4-pole ladder filter that follows the note and an envelope.
- **Level:** the guitar's own dynamics (Follow) or the note held at its peak (Hold), with attack swells.

See [docs/synth.md](docs/synth.md).

## Pitch and polyphony

FX blocks that change pitch or play the guitar's notes, chords included:
- **Pitch Pedal**: a pitch shifter for an expression pedal, from heel to toe anywhere between two octaves down and
  two up, with one clean voice for single notes and power chords. See [docs/pitch_pedal.md](docs/pitch_pedal.md).
- **Poly Shift**: the same pedal for chords, on a new engine (short FFT frames at five resolutions, each partial
  moved as a whole), at 9 to 12 % of the CPU on average (up to 15 % in its largest block). See [docs/poly_shift.md](docs/poly_shift.md).
- **Poly Octave**: two octaves down and two up, each with its own level. See [docs/poly_octave.md](docs/poly_octave.md).
- **Poly Harmony**: two voices at fixed intervals that follow chords, in stereo, with an optional formant
  correction. See [docs/poly_harmony.md](docs/poly_harmony.md).
- **Scale Harmony**: two voices in a key and scale (nine scales) for single-note lines. See
  [docs/scale_harmony.md](docs/scale_harmony.md).
- **Poly Organ**: a nine-drawbar organ played by the guitar. See [docs/poly_organ.md](docs/poly_organ.md).
- **Poly Synth**: a synth voice per note found, up to six, with a filter struck by each pick and a Gate against
  sliding fingers. See [docs/poly_synth.md](docs/poly_synth.md).

## Effects from other firmwares (experimental)

`fwports/` is a separate tool that reads your own copy of a GP-200 (V1.8.2) or Matribox II / QME-100 (V1.3.0)
update file and converts the 48 effects the QME-200 lacks into waveod blocks, each checked bit for bit against its
original, to install from the Studio's Effects tab. Each release carries it as an app of its own, no Python
needed (`fwports-vX.Y.Z-windows.zip`, `-macos.zip`). Nothing of those firmwares is in this repository. See
[docs/fwports.md](docs/fwports.md).

## The original's effects

The original firmware's effects ported to readable C, their output bit for bit, as the base for improving them
(modules for the Effects tab). Done: the nine Brit amps (AMP › Brit: 45, 45+, 45JP, 50, 50+, 50JP, SLP, 800, 900)
the eleven Calif amps (AMP › Calif: Star CL, Star OD, IIC+ 1/2/3, IV LD 1/2/3, Dual V, Dual M, Bass), the four
Voks amps (AMP › Voks: 15TB, 30N, 30TB, Bass), the four Bog amps (AMP › Bog: SV CL, SV OD, XT Blue, XT Red) the four Dizzy
amps (AMP › Dizzy: VH, VH S, VH+, VH+ S), the three Dragon amps (AMP › Dragon: CL, CL B, OD) and the three Sol amps
(AMP › Sol: 100 CL, 100 OD, 100 LD) the two B-Man amps (AMP › B-Man: N, Bri) and the two
Dark amps (AMP › Dark: Double, Deluxe) the two Supero amps (AMP › Supero: 2 CL, 2 OD) the two Superb amps
(AMP › Superb: CL, OD) the two Doctor amps (AMP › Doctor: CL, OD) the four Flyman amps
(AMP › Flyman: 1, 2, + 1, + 2) the two Eng amps (AMP › Eng: 120, 120+) and the single
amps TWD Deluxe, Jazz 120, Tanger R100, Halen 51 and A BassVT, and the bass and acoustic preamps A BassFT,
F-2Bass, AC Preamp and AC Preamp 2: every stock amp model; and all 24 drives
(DRIVE: Skreamer, Skreamer 9, Butter, Warm, Super, Blues, Full, Breaker, Gerden, Timmy and Master OD, Solar and Red Fuzz,
Fuzz Cream, JP
Dist, Dark Mouse, Plexi Dist, Dist Plus, Shark, Strive, Master Dist, Sardar Dist, Bass OD, Bass Dist); and all 23
modulation effects (MOD: the E, D, B and M-Chorus, Flanger, Flanger N, Trem Jet, Bass Jet, Vibrato, BBD Roto,
CE-Roto, the Phaser, BBD Phaser, Phaser ST, Pan Phaser, Vibe, U-Vibe, the four tremolos, Detune and Lofi Bit); and
all 17 delays (DELAY: Warm, Pure, Mag, Tube, BBD, Ping Pong, Slapback, Sweep, Ring, Multi Tape, Sweet, 999 Echo, Rack,
Lo-Fi, Reverse, Eko D, Ice Delay); and all 12 reverbs (REVERB: Studio, Club, Room, Hall, Church, Plate, Spring, Sky,
Sea, Mod Reverb, Shimmer, Haze); and all 14 dynamics (DYN: COMP 1, 2, 3, the M-, E-, AC-, BB- and RC-Boost, Fat
Boost, AC Woody, AC Sim, Gate 1, 2, 3); and all 8 filter and pitch effects (FX: Filter, Octaver, Dual
Melody, Pitch, Harmony D, Pitch S, Ring Mod, Tape Mod); and all 6 wahs (WAH: Voks, Cry, Rack, Bass, Touch,
Auto Wah); and all 5 EQs (EQ: Guitar EQ 1, 2, Bass EQ 1, 2, Calif EQ). See
[docs/stock_port.md](docs/stock_port.md).

## Modulators

Four per preset (LFO, envelope, step sequencer, ADSR) move any parameter, as keys of the control table (CONTROLS,
second page, a screen with a live drawing of each, or waveod Studio). The ADSR rests at 0 until a key triggers
it: a footswitch held down or a MIDI CC opens its gate, a press plays it once, in HOLD, LATCH or ONE SHOT mode,
with a curve per stage. See [docs/modulators.md](docs/modulators.md).

## Preset volume levelling

waveod Studio's Level volumes plays the Reamp loop through each preset picked, measures its loudness at the
pedal's output (ITU-R BS.1770, LUFS) and sets the presets' VOLUME so they all sound alike, toward a target you
choose; it shows each change before writing it, and one click undoes them all. See
[docs/preset_level.md](docs/preset_level.md).

## Spillover

At a preset change the delays and reverbs of the preset that was playing ring out over the next one
(GLOBAL › SPILLOVER, up to 10 s by default). See [docs/spillover.md](docs/spillover.md).

## Latency

GLOBAL › LATENCY measures input → output latency with a cable from an output to an input, or what the active
preset adds without one. See [docs/latency.md](docs/latency.md).

## Going back to the stock firmware

The bootloader is never touched by an update, and waveod write-protects it in the flash chip at every start-up
(until the power goes), so no effect module can erase it either. Holding the BANK - and BANK + footswitches and the
MENU button at power-up enters update mode with any application installed; then flash the stock
`blobs/QME-200_FW_USB_V1.2.2.bin` with the PC editor or waveod Studio. Back up presets before any update.

## Disclaimer

waveod is an independent, open-source project. It is made with care: every part is checked against the stock
firmware (in a PC simulator, in an ARM emulator running the real image, against the stock code itself and on the
pedal), the bootloader is write-protected, a crash restarts the pedal instead of leaving it stuck, and the stock
firmware can always be put back.

Even so, waveod, waveod Studio and everything in this repository are provided **as is, without warranty of any
kind** (see [LICENSE](LICENSE)). **The author and the contributors are not responsible for your equipment or for
any damage, loss of data or other harm** that installing or using them, or effect modules from others, may cause.
You install and use them at your own risk. waveod is not affiliated with or endorsed by Sonicake; installing it may
affect the manufacturer's warranty.

## Versions

waveod follows semantic versioning (`vX.Y.Z`; the pedal shows its version in GLOBAL › SYSTEM › VERSION). Each
[release](https://github.com/zxmarcos/waveod/releases) carries the update file built by GitHub Actions from its
tag (`waveod-vX.Y.Z.bin`), ready for waveod Studio or the stock PC editor. What each version brought:
[CHANGELOG.md](CHANGELOG.md); how a release is made: [docs/releasing.md](docs/releasing.md).

## Licence

waveod is MIT licensed (`LICENSE`). The parts that come from others keep their own terms: see
[THIRD_PARTY.md](THIRD_PARTY.md). `blobs/QME-200_FW_USB_V1.2.2.bin` is Sonicake's official update, kept
unmodified as the base of waveod's update files (see [blobs/README.md](blobs/README.md)).

## Credits

- **Sonicake**, for the Matribox II Pro (QME-200) and its firmware: waveod runs on their hardware, keeps their
  data formats, loads their effect library, IRs and presets, and its ports of the stock effects are C written from
  their firmware's machine code (`docs/stock_port.md`). waveod is not affiliated with or endorsed by Sonicake;
  the product names are theirs.
- **LVGL** (LVGL LLC and contributors): the user interface library.
- **Neural Amp Modeler** (Steven Atkinson and contributors): the NAM capture format and architecture waveod's
  NAM engine runs, and NeuralAmpModelerCore in the Clone converter, with **Eigen** and **nlohmann/json**.
- **musl** (and FreeBSD's msun, Sun Microsystems): the single-precision sinf, cosf, expf and logf.
- **Arm**: CMSIS-DSP's real FFT (the stock Harmony D's), the Arm Toolchain for Embedded.
- **Jeremy Tribby** (Barlow Semi Condensed) and **IBM** (IBM Plex): the fonts.
- **Unicorn Engine** and **Capstone**: the ARM emulator and the checks; **Ghidra** (NSA): reading the stock
  firmware.
- **Svelte**, **Vite** and **pywebview**: waveod Studio's interface.
- The circuit blocks (DRV › Circuit) simulate the circuits of the Electro-Harmonix Big Muff Pi, the Ibanez TS808,
  the ProCo RAT, the Dallas Arbiter Fuzz Face and the Dallas Rangemaster; the names are their owners' trademarks,
  used only to say which circuit each block follows.
- Written by Marcos Medeiros, with Claude (Anthropic) as co-author of the code (the `Co-Authored-By` lines).
