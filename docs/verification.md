# Verification

| Check | How | Result (stage 4) |
|---|---|---|
| Flash formats, value text, record store | `build/host/waveod-tests QME-200_FW_USB_V1.2.2.bin` | 580 checks pass |
| Jack volumes and MASTER through the real engine | `build/host/waveod-engine-tests` (`tests/test_engine_io.c`: `engine_audio` with converter words in and out, a stand-in FX loop as the chain) | the defaults give the same words as the engine never told of the volumes; FX return, Out L, Out R and FX send at 50 = 0.25 of the gain; MASTER on each of its five targets; the MASTER hold through a power cycle, no output louder than stored from the first block |
| Loader on every stock module | same test + `tools/check_loader.py` | 179 modules, identical to the reference |
| Factory presets resolve | same test | 913 slots; 1 falls back (factory preset 07B has a Cab with id 0; the stock loader does the same) |
| UI, all screens | `waveod-sim` screenshots | match the design, adapted to 480 x 272 |
| ARM firmware boots, loads and initialises the stock modules | `tools/emu.py` | boots, preset 01A (11 modules) on screen |
| Audio through the stock modules | `tools/emu.py ... audio:N` | signal passes; ~295k instructions per block for 01A |
| Footswitches, encoders | `tools/emu.py` with press / turn | preset and stomp switching work |
| Touch gestures on every screen | `waveod-sim` with tap / long / drag | select, edit, drag values, swipe presets, browse and load |
| Chain editing by drag and drop | `waveod-sim` with down / move / up (shots mid-drag), `tools/emu.py` with drag / long | insert, replace, move, delete on the bin, full lanes, palette glide; parallel layout with a forced topology |
| Navigation of the usage-flow design | `waveod-sim` and `tools/emu.py` with tap / long / hold:EXIT | tabs, tap = edit, hold = on/off, models load at once, ‹ back, hold EXIT home; parallel layout checked with a forced topology |
| GT911 driver | `tools/emu.py` with tap / drag (I2C slave model on the GPIO3 pins) | controller found at 0x14, taps and drags reach the UI |
| Record store writer = the original's | `tools/check_store.py STOCK.bin` | 600 writes from blank and 150 after simulated power cuts give byte-identical 512 KB images; the original reads back every record |
| Writer, power cuts, write guard, preset save | unit tests | 628 checks; all 120 factory presets encode back byte for byte |
| Tuner pitch accuracy | unit tests, synthetic strings (8 harmonics, noise) 55 Hz-1 kHz, ±30 cents | worst error 0.08 cent |
| Tuner, strummed | unit tests: 12 synthetic strums of the six open strings (stiff, each off by its own cents), a lone low E, another A4, any chunk size, silence, noise | every string within 0.4 cent of the pitch it is read by (the four lower ones within 0.15); a lone low E is one lower string; silence and noise light nothing |
| Tuner's two views | `waveod-sim ... tap:28,20 tap:182,125 tone:110 ... shot:` and `wav=FILE ... shot:` | the one-note view pixel for pixel as before the strummed one came (needle, strobe, silence); a DI of open strings: the strum shows -3 -4 -2 +6 -11 -1 where the note view shows -2.5 -4.9 -2.7 +4.9 -9.7 +0.3 for each string alone |
| The strummed tuner on the ARM firmware | `tools/emu.py FW.bin wait:4000 tap:28,20 tap:182,125 play:500:110 shot: wav=strum.wav play:1300 shot: wav=lowE.wav play:1400 shot:` | A2 at 110.0 Hz, 0 cents; the strum's columns within a cent of the simulator's; a low E alone brings the one-note view back |
| Tuner and settings on the ARM firmware | `tools/emu.py ... hold:A play:300:110 ... press:GLOBAL ... reboot` | A2 at 110.0 Hz, 0 cents, live; settings come back after a reboot |
| Save on the ARM firmware | `tools/emu.py ... press:SAVE ... flash:store.bin reboot` (FlexSPI model) | 2 erases, 1472 bytes programmed, nothing below 0x780000; the preset comes back after the reboot; the original's code reads the record |
| CPU overload guard | unit tests (the original's rule) + `tools/emu.py ... cpu:1300 play:30 shot:... tap:...` | third slow block in a row switches every block off, the preset shows EDITED, the warning closes on a tap or a press without reaching the screen below |
| Global EQ, fixed input / output filters = the original's | `tools/check_dsp.py STOCK.bin` (Unicorn) | filters and EQ processing identical bit for bit (EQ fed the original's coefficients); own coefficients within 3e-7 |
| Global settings record | unit tests + `tools/emu.py ... press:GLOBAL ... flash reboot` | factory record decodes, unchanged settings encode back byte for byte, only changed fields written; settings come back after a reboot |
| Preset assignments | unit tests (factory 01A: knobs, EXP 1A volume / 1B wah, CTRL, footswitches, combos; unassign on removal; template) + all factory presets encode back byte for byte | pass |
| Footswitches, CTRL, EXP, tap tempo | `waveod-sim` and `tools/emu.py` with press:A+B etc. and pot:EXP1 | modes, CTRL 1-4, preset CTRL, tuner pair, bank, toe switch A / B, 107 BPM for 560 ms; an edited CTRL survives save + reboot |
| Firmware update written by the application | unit tests (`tests/test_fw_update.c`: what is refused, the plans, a power cut in each operation of an update, each operation failing once, not a byte outside the four parts) + `tools/check_fwupdate.py FW.bin --full` (waveod Studio's sender against the firmware in the emulator) | the flash ends as the file with the mark, or without the mark and repaired by the next run; the same file writes nothing; the bootloader and the data areas untouched ([update.md](update.md)) |
| Spillover | unit tests (`tests/test_spill.c`: pools from both ends, the slots a tail keeps per routing, every factory pair fits) + `tools/check_spill.py FW.bin` (01A → 01B in the emulator against no change and against the spillover off; `--keys B,C`, `--cpu 1100`) | the tail follows the old preset ringing out on its own (bit for bit, then within -116 dB); off = silence as the original; quick changes fade, slow blocks cut the tail without an overload ([spillover.md](spillover.md)) |
| Effect blocks of waveod's own | unit tests (`tests/test_blocks.c`: descriptors, Stereo Util's matrix, the catalog with built-ins and missing ids, a library image, CRC-32) + `tools/check_blocks.py FW.bin --wvlib LIB.bin` (presets over USB in the emulator; the library installed and removed over USB) + `tools/check_spill.py` WAVs against the previous build (the Cab / IR moved onto the interface) | Stereo Util as computed (-134 dB, two instances bit for bit / -158 dB); the module = the built-in bit for bit; installed while playing, the preset takes it without a reload; removed or unknown: MISSING, kept, signal passes; Cab / IR sample for sample as before ([blocks.md](blocks.md)) |
| Modulators | unit tests (`tests/test_mods.c`: shapes and timing, sync, sequencer, envelope, the chunk, routes from the table, nothing written while the chain does not play) + `tools/check_mods.py FW.bin` (Stereo Util's Gain on MOD 1, per block in the emulator) | LFO square 5 Hz and 1/4 synced, SEQ 4 steps: every block away from a change at its level; ENV within 0.01 dB ([modulators.md](modulators.md)) |
| Circuit blocks | unit tests (`tests/test_drives.c`: descriptors, a loud tone, poll's rebuild and flip, bypass) + `tools/check_drives.py` (each block on the PC against its whole circuit in `tools/circuits/refsim.c` at 8x: a guitar DI and sines, three settings; the ARM module in `tools/wvfx_emu.py` against the PC build) + `tools/check_drives_fw.py FW.bin` (the six installed over USB in the emulated firmware) | the DI -35..-74 dB from the circuit (Dark Muff Lite -23..-33, by design), harmonics within 0.3 dB; the modules bit for bit the PC builds; in the firmware they load, play, and a knob on MOD 1 rebuilds through poll ([drives.md](drives.md)) |
| Chorus | unit tests (`tests/test_chorus.c`: descriptor, the 23 types, the sweep's range and period free and synced, stereo / mono, bypass bit for bit, knobs moved every block) + `tools/check_modfx.py` (the ARM module against the PC build at 9 settings; `--fw FW.bin`: installed over USB in the emulated firmware, alone and after 01A) + a reference implementation outside this repository | the module bit for bit the PC build; 12.6 k (2 voices) .. 30.9 k (8 voices) instructions per block, +12.8 k in the firmware; the wet -51..-79 dB from the reference ([chorus.md](chorus.md)) |
| Pro EQ | unit tests (`tests/test_pro_eq.c`: descriptor and the cuts' `Off` text, flat at its defaults, against `dsp/global_eq.c` with every stage on, bypass, knobs moved every block) + `tools/check_ownfw.py FW.bin` (in the catalog, plays in the emulator) | the input bit for bit at its defaults; the global EQ's output within 1e-4; not yet measured or heard on the pedal ([pro_eq.md](pro_eq.md)) |
| Flanger, Phaser, Rotary, Vibe, Tremolo | unit tests (`tests/test_modfx.c`: descriptors, every type finite and moving a tone, bypass bit for bit and back, random knobs, the Panner's L + R) + `tools/check_modfx.py` (ARM against PC; `--fw FW.bin`: installed over USB, alone and after 01A) + the reference implementations outside this repository | the modules bit for bit the PC builds; 11.9-15.8 k / 5.1-9.5 k / 15.6 k / 7.7-9.1 k / 3.6-4.3 k instructions per block; the wet -44..-72 / -75..-100 / -52..-70 / -87..-95 / -103..-105 dB from the references ([modfx.md](modfx.md)) |
| Delay | unit tests (`tests/test_delay.c`: descriptor, every type's echo at the Time, ±100 % feedback bounded, bypass bit for bit and the ring-out, a Time jump without a step, random knobs) + `tools/check_modfx.py` (ARM against PC at 15 settings; `--fw FW.bin`: installed over USB, alone and after 01A) + the reference implementation outside this repository | the module bit for bit the PC build; 16-51 k instructions per block, +16.5 k in the firmware; the wet -55..-82 dB from the reference on most types (see [delay.md](delay.md) for the exceptions and why) |
| Reverb | unit tests (`tests/test_reverb.c`: descriptor, the 50 types at 4 qualities decaying with the Time, bypass bit for bit, the tail with and without Spillover, random knobs) + `tools/check_modfx.py` (ARM against PC at 8 settings; `--fw FW.bin`: installed over USB, alone and after 01A) + the reference implementation outside this repository | the module bit for bit the PC build; 48.5 / 65.4 / 87.2 / 103.2 k instructions per block by quality; the wet -79..-103 dB from the reference ([reverb.md](reverb.md)) |
| Plate / Spring | unit tests (`tests/test_plate.c`: descriptors, every type (the Plate at 4 qualities) decaying with the Time, bypass bit for bit, the tail with and without Spillover, random knobs) + `tools/check_modfx.py plate spring` (ARM against PC at 7 / 6 settings; `--fw FW.bin`: installed over USB, alone and after 01A) + the reference implementation outside this repository | the modules bit for bit the PC builds; Plate 94-128 k, Spring 42-101 k instructions per block; the wet -96..-102 dB (Plate) and -91..-101 dB (Spring) from the reference ([plate.md](plate.md)) |
| The original's effects (every stock amp: B-Man, Brit, Calif, Dark, Doctor, Eng, Flyman, Supero, Superb, Voks, Bog, Dizzy, Dragon, Sol, the single amps and the bass and acoustic preamps; all 24 drives; all 23 modulation effects; all 17 delays; all 12 reverbs; all 14 dynamics; all 8 filter and pitch effects; all 6 wahs; all 5 EQs) | `tools/check_stock.py STOCK.bin` (each block's 7-10 scenarios, knobs moved and a bypass stretch among them, through the original's module in Unicorn, the block as a module in `tools/wvfx_emu.py` and the PC build; `--fw FW.bin`: installed over USB in the emulated firmware, 3 presets each played with the original module and with the port) | the 2 B-Man, 9 Brit, 11 Calif, 2 Dark, 2 Doctor, 2 Eng, 4 Flyman, 5 single-amp, 4 bass / acoustic preamp, 2 Supero, 2 Superb, 4 Voks, 4 Bog, 4 Dizzy, 3 Dragon, 3 Sol, 24 drive, 23 modulation, 17 delay, 12 reverb, 14 dynamics, 8 filter / pitch, 6 wah and 5 EQ blocks bit for bit the original's modules, module and PC; in the firmware (Brit) the same DAC words as the original in every preset ([stock_port.md](stock_port.md)) |
| FX Loop / SND / RTN | unit tests (`tests/test_blocks.c`) + the emulated firmware (a preset with the original's FX Loop slot: describe, FX SEND words) | the original's levels and Mix curve, Return Phase, bypass, the ramp; in the firmware the block runs the slot (describe adds Return Phase), Send 50 = half of Send 100 within -183 dB, Mix 100 with no return silent, off sends nothing |
| Gate SC / Comp SC | unit tests (`tests/test_blocks.c`) | gate opens / closes on its key, range; compressor 10.5 dB at 4:1 for 14 dB over, knee, mix, key, bypass |
| Auto Swell | unit tests (`tests/test_blocks.c`) | the swell's curve and length (Log, Linear, Sync), depth, re-triggers in Every Note and not in After Silence, a steady low E never re-triggering, no dip on loading, bypass, a pick over a ringing note never leaking out of the 6 ms look-ahead |
| Looper | unit tests (record / play at unity, overdub, undo / redo, an undone overdub dropped by the next, stop, erase, POST, auto record; reverse, half speed, overdubs in both, closing on the beat early / late, a synced reverse on the next beat, 1000 passes within 0.5 frame of the beats, with a one-click drum pack: a start waiting for the beat, a late press counted from it, 30 minutes within a block of the drums; `waveod-tests --looper`) + `waveod-sim` / `tools/emu.py` with press:C+D, press:A, hold:D, press:DOWN / UP | pass; 2-5k instructions per block more |
| Drum machine = the original's | `tools/check_drums.py STOCK.bin` (Unicorn) + unit tests (the firmware's pack, `1/4` at 120 BPM: a click every 22050 samples) | voices identical bit for bit over 9000 blocks; about 10k instructions per block |
| USB device | `tools/check_usb.py FW.bin` (the real driver on a ChipIdea model in `tools/emu.py`: queue heads, descriptors, priming, completion interrupts) | enumeration, the original's descriptors, address, configuration, UAC2 clock / feature unit requests, both isochronous streams at 24 bits (5-6 frames per microframe, 44.1 kHz kept), playback reaching the outputs and recording channel 5, MIDI endpoint armed |
| Editor protocol = the original's | `tools/check_editor.py FW.bin STOCK.bin` (the original's dispatcher in matribox-studio's `uiemu` against waveod through USB MIDI) | every read (edited / exported presets, list, sub-addresses, settings, 34 global parameters, EQ, drums, IR / Clone names) identical byte for byte except the bytes the original leaves unset; writes in sequence (see the script) |
| IR / Clone file systems = the original's | `tools/check_irfs.py STOCK.bin` (Unicorn) | 157 random writes / renames / deletions across a remount, then user IR renames, give byte-identical images |
| LZO1X, file systems on the host | unit tests | literal streams of every length class, a match, damaged input refused; write / rewrite / rename / delete read back |
| MIDI parsing, filters, clock | unit tests (`tests/test_midi.c`, fake ports) | running status, real-time bytes inside messages, bank select, CC 68 / 69, SysEx to the editor only, input channel and source filters, tempo from the clock (100 / 150 BPM, after a pause, per clock source), clock out at 120 / 300 BPM with the fraction carried |
| MIDI on the ARM firmware | `tools/check_midi.py FW.bin` (LPUART1 and GPT2 models in `tools/emu.py`, USB as above; effects read from the editor notifications) | LPUART1 set like the original (BAUD 0x1F000050); program changes from TRS and USB, bank 1, volume and block CCs, input channel and source set through the editor protocol, thru on both outputs, clocks on both outputs, tempo 100 from a TRS clock, CC 68 / 69 refused with an external clock source and taken with the internal one |
| Crash protection | `waveod-sim --crash ...` / `--hold EXIT` (screens), `tools/emu.py` with GLOBAL › SYSTEM › PROTECTION (faults delivered to the vector table with an exception frame, SysTick running the firmware's handler, an RTWDOG model at 32.768 kHz, AIRCR / RTWDOG resets restart the firmware keeping SNVS_LPGPR and SRC_SRSR) | undefined instruction: UsageFault, record, reset, `PEDAL RESTARTED`; the second one in a row starts in SAFE MODE; a stopped main loop resets after 1.5 s (software watchdog); stopped with interrupts off, the RTWDOG resets after 3 s and the start-up reports it; the RTWDOG clock is measured (~32.8 kHz) before it is armed |
| Core clock | `tools/emu.py` (registers read 0, so the whole sequence runs) | the original's writes in its order, every wait bounded; the start-up message shows the measured clock |
| CPU CLOCK (overclock) | `tools/check_overclock.py FW.bin` (TEMPMON and SRC_SRSR modelled in `tools/emu.py`) + on the pedal (`tools/bench.py`, `tools/clockstatus.py`) | every clock set and back, the guard timing blocks on the new clock at once; 85 °C turns the overclock off with the alert, the panic count for 95 °C, armed only after the die cools under 80 °C, a temperature reset reported and started at 600 MHz. On the pedal: 720 and 816 MHz stable, cycles per block the same at every clock, the panic a hardware reset (no interrupt) |
| MIDI clock out on the pedal | SEND CLOCK = USB for 10 s, F8 timed on the PC (winmm callback, `perf_counter`); TRS not checked with MIDI gear | GPT2 now counts PERCLK like GPT1 (the crystal input never counted; `check_midi.py` calls the timer's interrupt directly, so it could not tell). Global tempo 211 BPM, CPU at 816 MHz: 844 clocks, mean 11.847 ms (211.02 BPM; 11.848 expected), each 11.23-12.44 ms (USB and Windows), stdev 0.12 ms |
| Routing (series / parallel / dual L/R) | unit tests (`tests/test_route.c`), `waveod-sim` (chain screen), `tools/emu.py` with `audio:N` (L and R peaks) | path order and lane counts per mode (lane B = the whole second row), joint ranges, record round trip in the CTRL display bytes and a series preset's bytes untouched, editor-style position changes keep the lanes; on the ARM firmware with factory 01A the stock modules run in all three modes: parallel L = R (0.055 FS), dual = amp lane left (0.054) and row 2 right (0.013), back to series settles at the series level |
| Footswitch LEDs | `waveod-sim ... leds`, `tools/emu.py ... leds` (the shift register's latched outputs decoded with the pin table) | factory 01A: preset mode A / BANK white, EXP green; stomp mode: CTRL with one block in the category colour while on, off while off, TAP blinking yellow; tuner and warnings: key LEDs off; looper: red recording, green playing after 250 ms off |
| Tone capture analysis | unit tests (`tests/test_capture_math.c`) + `tools/check_tonecap.py --psd --minphase --ir` (numpy and scipy) | the Welch PSD to 1e-3 per bin (1.36e-7 of the peak); the 512-tap minimum-phase FIR to 1e-3, 0.1 dB and 1° of scipy's (1.6e-7, 3.4e-6 dB, 0.000°; 0.81° against its own Hilbert relation); the deconvolution of a synthetic loopback recovers the system's 1024 taps to 5.5e-6 of its peak, direct sound at sample 124, and matches numpy's spectra to 5.7e-6 |
| Cabinet / IR capture | unit tests (`tests/test_capture_flow.c`, `tests/test_tcap_store.c`) + `waveod-sim` shots | a synthetic loopback (0.5 at 12 samples) comes back aligned at 12 samples with its gain; a clipped or shorter-than-the-sweep take is refused; cancel returns to idle with no result; the ready IR in a User IR slot within one LSB, peak 0.95, direct sound at tap 8, under its name; a silent take writes nothing; the calibration saved and decoded from the bank makes the corrected loopback flat within 0.5 dB in third octaves (unit impulse), the uncorrected one equal to the calibration's curve within 1e-4; a stopped recorded loop refuses the capture and a take keeps the looper from starting; the bank's slots, names, deletion and damaged records (CRC, version, magic) |
| Stomp / Amp capture | unit tests (`tests/test_capture_flow.c`: the simultaneous take, the coherence gate and the calibration on the PSD's bins; `tests/test_tonecap_wizard.c`: the temporary chain and the apply; `tests/test_tonecap.c`: the record, the five knobs, the ramps and the poll; `tests/test_editor.c`: protocol 27) + `tools/check_tonecap.py --eq` + `waveod-sim` shots | a synthetic amp's clone is the shelf to 0.142 dB RMS over the third-octave bands at the documented 124-sample lag (coherence 0.976) and 0.778 at 400; two performances read 0.175 and are refused, as is a silent source; the calibration divides the return's tilt to 0.143 dB RMS (3.880 with it off); the 113-point curve has the 512 taps' slope; the wizard puts SEND at the head and the source after it, applies with Gain 100, refuses a full chain untouched; the bank lists, reads and writes over USB, a short write and a damaged record read -12, a slot out of range -10; the screens as designed |
| Guitar / Acoustic capture | unit tests (`tests/test_capture_flow.c`: the two takes, the stability gate, the trim and the FIR; `tests/test_tonecap_wizard.c`: mode 0, the header fields and the apply at the head) + `waveod-sim` shots | two synthetic instruments over the same excitation: the 512-tap FIR is the ratio of their responses to 0.07 dB RMS over third-octave bands (the brief's 1.5 dB) (54 checks in the flow test plus 13 in the wizard: the state machine, the second take after the first, a cancel in the pause, a target or source take that changes at its half boundary refused at > 3 dB, a take shorter than its five-second half refused, a silent take refused as silent (not as unsteady) and a take whose input clipped refused on either take, and no result outside CAP_READY); the header keeps mode 0, source_id 0 and source_on 0; the clone lands at position 0 of the chain with Gain 100 and Volume from the -3 dB trim (43.75 ± 1); the wizard's pages and the "not steady" message in the simulator |
| The tone capture block's cost | `python tools/tonecap_bench/run.py` (a measurement-only build of the block with the firmware helpers it calls linked in, driven through `tools/wvfx_emu.py`; instructions, not cycles — the pedal's procedure is [bench.md](bench.md#the-tone-capture-block)) | 183 046 instructions per 64-frame block (median) with the three bands at rest, 186 947 with them at their extremes, against 37 637 for the Brit 45 amp on the same signal; the design's ~4 % is an estimate and the pedal's cycles are pending |

## What the emulator does not cover

- Real timing: instructions are not cycles, caches are not modelled. On the pedal the block time is measured
  by the engine (block times in the diagnostics panel of the settings).
- The clock tree: the emulator measures 595 MHz whatever is written. On the pedal the diagnostics show the clock
  before (the bootloader's) and after `clock.c`.
- The SNVS registers' retention, SRC_SRSR and the RTWDOG's real clock: modelled after the reference manual.
- Peripheral behaviour beyond plain registers (codecs, DMA timing, LCD timing). The board code replays what
  the proof-of-concept application already ran successfully on the pedal.

## First run on the pedal

1. Back up presets with the stock editor.
2. Build: `python tools/wvbuild.py fw && python tools/mkfw.py BASE.bin out/QME-200_waveod.bin` (BASE = the firmware
   currently installed, so the effect library stays the same).
3. Install with the stock editor.
4. Expect the home screen with the start-up message (CPU clock, "touch OK" when the touch controller
   answered). Check sound, footswitches, encoders (direction), MASTER.
5. Touch: press GLOBAL and touch the four corners; the marker must follow the finger (otherwise set
   `SWAP_XY` / `MIRROR_X` / `MIRROR_Y` in `touch_gt911.c`).
6. Going back: recovery footswitch combination at power-up, then the stock firmware through the editor.

## First save on the pedal (stage 5)

Done on 2026-10-13: saving over a preset and into an empty location next to a user preset (the copy path)
works. Two problems found on the way, both now caught by `tools/emu.py`: the TX FIFO ran dry during a
256-byte page program (sequence timeout, STS1 code 0xE), and memory-mapped reads while an IP command was
being prepared corrupted programmed data (AHB prefetch).


1. Back up the presets with the stock editor (the record store is the only area written).
2. Edit a preset, SAVE, pick a free location (e.g. 30D), save. Expect "Preset saved to 30D" after a short
   mute.
3. Load another preset and come back; power-cycle: the pedal starts on 30D with the edit.
4. Install the stock firmware: 30D must show the same preset there (the format is shared).
5. If a save reports "Save failed (E…)", nothing was committed; the previous copy stays.

## USB on the pedal (phase 5)

Enumeration confirmed on 2026-10-18 (167ba28; the first attempt failed with "Device Descriptor Request Failed"
until a DSB came before each prime). The other steps, in order, each reversible:

1. Install the build and plug the USB cable. GLOBAL › DIAGNOSTICS shows `USB: configured · 6/4 · MIDI ok`; Windows
   lists `Matribox II PRO` (audio) and its MIDI port, as with the original.
2. Matribox Studio, "Pedal e presets": the preset list, the edited preset's chain, a switch and a knob (the
   preset must show EDITED afterwards; reload it on the pedal to drop the edit).
3. The PC editor: it must connect (list, current preset, IRs, Clone, settings, drums, EQ) and follow knob
   turns on the pedal.
4. USB audio in a DAW at 44.1 kHz: record channels 1/2 while playing; play a track back (channels 1/2 in the
   outputs). The diagnostics line counts packets; `short` / `underruns` must stay near zero.
5. Firmware update from the Studio or the editor without the footswitch combination (`0x0500000E`): the pedal
   restarts in the bootloader; install the same build again.
6. Writing an IR or a Clone capture only with an explicit OK for that slot (it writes the original's file
   systems, which the original firmware reads too).

If the pedal does not start, the bootloader's footswitch combination still enters the update mode.

## MIDI on the pedal (phase 6)

Not run on the pedal yet. Each step reversible (the settings go back from GLOBAL):

1. GLOBAL › DIAGNOSTICS: `MIDI received: TRS n · USB n` counts messages as they arrive.
2. USB: from a DAW or MIDI-OX on the `Matribox II PRO MIDI` port, program change 5 loads preset 02B; CC 7 sets
   the preset volume. A program change reloads the preset like the original (unsaved edits are dropped).
3. TRS: the same from a MIDI controller on the MIDI IN jack (with the TRS adapter type the pedal uses); MIDI OUT
   repeats what comes in.
4. GLOBAL › MIDI: SEND CLOCK = TRS AND USB: a DAW following external clock shows the pedal's tempo.
5. GLOBAL › MIDI: TEMPO SOURCE = USB CLOCK, the DAW sending clock: the BPM on the home screen follows.
   Back to INTERNAL + CLOCK (factory) afterwards.

## Protection, clock and LEDs on the pedal

Not run on the pedal yet. Each step is reversible; unsaved preset edits are lost at each restart.

1. Start-up: the message shows `CPU 600 MHz`. GLOBAL › DIAGNOSTICS: `CPU 600 MHz (bootloader N)` (N = what the
   bootloader left: 600 means clock.c wrote nothing), `watchdog NNNNN Hz` (about 32768; `off` means the
   RTWDOG clock was not as expected and only the software watchdog runs), `no fault before this start-up`.
2. Sound, MIDI (31250 baud) and USB as before; the DSP load of a heavy preset (chain screen) is lower than with
   the bootloader's clock if N was below 600.
3. LEDs, preset mode with factory presets: A white on 01A, BANK - / + white, EXP green; B on 01B. Stomp mode (STOMP
   tab): each CTRL with its block's colour while on; TAP blinking at the tempo. A+B (tuner): key LEDs off. C+D
   (looper): A / B red while recording, green while playing. The EXP LED's place on the panel is not known yet.
4. GLOBAL › SYSTEM › PROTECTION = FAULT, tap it: the sound stops, the pedal restarts within a few seconds and shows
   PEDAL RESTARTED (UsageFault in the diagnostics). Once more right away: SAFE MODE (the preset is not loaded).
   Load a preset to go on.
5. HANG: the screen freezes, about 1.5 s later the pedal restarts (`the program stopped responding`).
6. HANG, NO IRQ: about 3 s later the RTWDOG restarts it (`the chip's watchdog restarted the pedal`).
   If nothing happens within 10 s, the RTWDOG did not run: power-cycle the pedal and report the diagnostics line.
7. Hold EXIT while powering on: SAFE MODE on request.
8. Firmware update from the Studio / editor still works (the watchdogs are switched off before the bootloader).

## Firmware update written by the application, on the pedal

It writes the application's part of the flash from the running application: take a full flash dump first
(`tools/flashdump.py` or the Studio's Pedal tab). The bootloader's update is the way back at every step.

Run on the pedal on 2026-12-19, in two rounds. Step 5 was read over USB both times (the flash status message:
the bootloader locked), not on the pedal's screen.

- **The update's code on another branch's build**, steps 1 to 5. Step 3 four times: the application alone twice
  (35 block erases, the writing done 19 s after the start), only a sector of the factory presets and one of the
  IRs (1.4 s: 4 KB erases, a blank sector programmed without an erase), and the application with those two
  sectors (20 s). The whole flash read after the second and after the last: the same 8 MB, the bootloader and
  every data area as in the dump taken before. Step 6 through the Studio's own call without its window (the
  dialog itself not seen).
- **main's own build** (`v0.5.0+b97cd37`, installed through the bootloader's update), steps 2, 3 and 5.
  Step 2: nothing sent or written, 0.3 s. Step 3 twice, from the command line: this build writing another
  build's file (2.6 s sending, 15.1 s writing, 35 block erases, no retry), and that build writing this one's
  file back (2.6 s and 15.1 s, 34 block and 3 sector erases, no retry). After each the pedal restarted in the
  file's version with its 240 presets and the same store. Steps 1, 4 and 6 not repeated with this build.

- **The power cut** (step 7), once, main's own build writing another build's file: the power plug pulled at
  52 % of the writing, the USB cable left in. With the power back the pedal answered on USB as the bootloader, not
  as an application; the firmware went in through the bootloader's update (`qmeupdate`, 108 s) and the pedal
  started in it with its 240 presets, the same store and the bootloader locked again. The whole flash read before
  the test and after the recovery: the same 8 MB.

Not run on the pedal: a write the pedal reports as failed (the Studio going on through the bootloader), which
only `studio/tests/test_update.py` covers.

1. `python -m waveod_studio.usb.fastupdate OTHER.bin --dry` (a file of another build): the pedal shows FIRMWARE
   UPDATE, RECEIVING up to 100 %, then goes back to playing; nothing was written (the same preset, the sound back).
2. The file the pedal runs: `nothing to write` in under a second, the pedal back to playing.
3. Another build's file: RECEIVING, WRITING, DONE, the pedal restarts in it (`info` shows its version). Presets,
   waveod's effect library (Studio › Effects), Clone captures, user IRs and settings are as before.
4. A full flash dump afterwards: `0x000000–0x01FFFF` is byte for byte the dump taken before; the four sections are
   the file's, with the mark `5A5A5A5A` at `0x020000`.
5. GLOBAL › SYSTEM › `Startup protection` is still `On` after the restart.
6. The same from waveod Studio (`Update firmware`): the dialog shows `Sending`, then `The pedal is writing the
   firmware` with no Cancel, then the pedal comes back.
7. The power taken away while WRITING shows: the pedal comes up in the bootloader's update mode (the screen
   stays dark) and takes the firmware the old way, from waveod Studio or `qmeupdate flash`.

## Spillover on the pedal

Not run on the pedal yet. Nothing is written but the settings record.

1. Preset mode, 01A (its Room reverb is on): play a chord, press B while it rings. The reverb goes on ringing over
   01B; 01B sounds as soon as it is loaded. GLOBAL › DIAGNOSTICS: Tails: 1 · cut by CPU 0.
2. A preset with a long delay (feedback high): change while the repeats run; they keep coming for up to 10 s
   and fade out over the last second.
3. Quick changes (A, B, C in a row): each tail fades out at the next change without a click; no overloads.
4. Heavy presets (NAM Clone, two amps): change between them while playing. Either the tail rings, or it is cut
   (cut by CPU goes up) and the new preset plays on; never overloads.
5. SPILLOVER = OFF: a change cuts the sound as before.
6. Tuner, saving, the PC editor: no tail survives them and nothing faults.

## Tone capture on the pedal (F1)

Not run on the pedal yet. The ARM firmware is built locally with the Arm Toolchain for Embedded
(`ATFE_ROOT=… cmake --preset fw`; the release workflow builds it too), and the host build, the unit tests and the
simulator are the evidence above. Nothing is written but a User IR slot (the wizard starts on the first empty one)
and, for the calibration, the tone capture bank at 0x38B000-0x3A3000: take a flash dump from the Studio first if
the bank matters.

1. **Calibration.** A cable straight from SEND to RETURN (no amp, cabinet or microphone). GLOBAL › LATENCY card ›
   **Tone Capture** › Calibrate › Measure loopback: the RETURN peak stays under 0 dBFS; Save calibration shows
   "Calibration saved and enabled".
2. **Loopback with it.** Keep the cable, go to Mode › Cabinet / IR › Continue › Next: level › Measure. The result
   is a flat IR: peak near 0 dBFS, the direct sound at the cable's round trip, no big dips in the curve. Save it
   into an empty slot as `Loop test`; a Cab / IR block on it sounds like the signal without a cabinet (a few
   samples later). Overwrite the slot or erase it from waveod Studio afterwards if it is not wanted.
3. **Cancel.** Start another take and press Cancel (or EXIT): the main outputs come back, the level page shows the
   peak it measured, nothing was written and a fresh Measure works.
4. **Looper.** Record a loop and stop it. Open the wizard and Measure: the level page says the looper has a loop
   and nothing starts; erase the loop in the looper screen and Measure works. During a take press C+D (looper):
   the looper does not start; after the take it does.
5. **A real cabinet, when there is one.** SEND → the power amp's input, the speaker output → the cabinet only, the
   microphone → its preamp → RETURN (never the speaker output into the pedal). Start with the power amp and preamp
   low, Measure, and lower them if the take reports clipping. Save the IR under the cabinet's and mic's names, and
   compare a Cab / IR block on it with the real mic'd rig (the same riff, headphones on the pedal): the same
   balance, no obvious missing top or boom. This is the first step that needs gear; steps 1, 2 and 4 already make
   the whole chain measurable.
6. **Downgrade.** Install the stock firmware: the User IR written in step 2 is still in the original's file system
   (it reads it), and the tone capture bank (the calibration and the 50 captures of F2) goes with waveod's effect
   library. Take a flash dump before it if they matter.

## Tone capture on the pedal (F2, Stomp and Amp)

Not run on the pedal yet. The ARM firmware is now built locally with the Arm Toolchain for Embedded
(`ATFE_ROOT=… cmake --preset fw`; the release workflow builds it too), and the host build, the unit tests, the
emulator's instruction counts and the simulator are the evidence above. Writing a capture replaces one of the 50
slots of the bank at 0x38B000-0x3A3000: take a flash dump from the Studio first, and pick a slot whose occupant
does not matter (the wizard shows the occupant's name and asks for a second press). Nothing else is written.
These steps need real gear; until there is some, the unit tests' synthetic amp and the simulator's synthetic pair
carry the whole chain.

1. **A real drive pedal (Stomp).** Guitar → INPUT, SEND → the drive's input, the drive's output → RETURN. Wizard:
   Mode › Stomp › Continue › Source (an internal drive close to it, e.g. Skreamer or Butter OD) › Monitor (A/B the
   model against what the drive sends back) › Level (both meters under 0 dBFS) › Measure, play the same 10 s of
   chords and single notes through both, Stop. The result's match should be well above 50 % for a real performance;
   the curve should not sit on the ±24 dB limits. Save it, Apply to the preset, SAVE it: the chain is the drive
   and, right after it, the capture's Clone item with Gain 100 and its Volume at the take's level trim (Apply
   wrote it there). A/B the real pedal against the capture with the same guitar and headphones: the same balance
   and gain. Playing something different during the take (or a silent source: the drive off, a cable out) must fail
   with the "play the same thing" message and write nothing.
2. **A real amp (Amp).** Guitar → INPUT, SEND → the amp's input, the amp's FX send → RETURN (or a loadbox / DI on
   the speaker output, or a microphone and its preamp, as the Wiring page lists). Never a speaker output straight
   into the pedal. Source: the internal amp closest to the real one; the same take. Keep the amp's master and the
   return level so RETURN stays under 0 dBFS; the amp keeps working into its speaker (or the loadbox) as always.
3. **The worst case in the chain.** Apply the capture and add a Cab / User IR after the Clone item: GLOBAL ›
   DIAGNOSTICS shows "DSP: block ... us", and `python tools/bench.py --profile 5` (docs/bench.md) gives the slots'
   cycles with the guitar in. The worst block must stay under the overload guard's 1.25 ms (of the 1.451 ms block).
   The block alone: `python tools/bench.py "CLN:<name>" --blocks 1000 --json out/bench_tcap.json`, and with the
   worst-case knobs `"CLN:<name>@0=100,2=0,3=0,4=0" --cold`; the numbers go into docs/tone_capture.md and
   docs/bench.md (they are the design's last gate: the ~4 % estimate is not a measurement).
4. **The preset comes back.** Start a take and press EXIT: the preset returns with the chain it had. With the
   preset edited first, the wizard warns before it mounts the temporary chain (the warning page); Cancel or
   Continue anyway. After Apply, the preset is left edited and nothing is stored until SAVE.
5. **The looper.** As in F1: a recorded loop (even stopped) refuses the capture on the level page; erase it and
   measure; C+D during a take does not start the looper.
6. **The bank over USB.** waveod Studio's memories tab: the 50 slots list with their mode and name, a read comes
   back, a write is picked up by a preset that plays the slot from the next block (no reload), a write with a
   damaged record is refused, a slot out of range is refused.
7. **Downgrade.** The stock firmware loses the bank (the calibration and the 50 captures), like the effect library;
   take a flash dump first.

## Tone capture on the pedal (F3, the Guitar/Violin, 2048 and the Studio)

Not run on the pedal yet. The ARM firmware links (`.itcm` 344 872 of 360 448 B, 15 576 B free; `.bss` 195 812 of
196 608 B) and the update file passes the emulator's `check_ownfw` and `check_usb`; the pedal steps below are the
release gate.

1. **Guitar / Violin.** The instrument into INPUT (no SEND/RETURN needed). Wizard: Mode › Guitar / Acoustic ›
   Continue › Level (the instrument under 0 dBFS; a clipped take is refused) › Measure: the **target** instrument,
   10 s of the same mixed phrase (open chords and single notes across the neck, evenly) › pause, swap to your own
   instrument › Measure: the same phrase. A silent take, a clipped take, or halves that drift more than 3 dB in a
   third octave fail with their own message. Result: the correction curve and the 512-tap FIR. Save; Apply puts the
   capture at the **head** of the chain (one free cell) with Gain 100 and the Volume from the level trim; Create
   preset. A/B the block on and off: the player's instrument should sound like the target; MIX/LEVEL/LOW/MID/HIGH
   adjust it.
2. **2048-tap IR (IR2K).** The Cabinet/IR flow's Save page offers 1024 (a User IR slot) or 2048 (a Clone slot); the
   2048 path warns that the slot loses its NAM/Clone capture and asks for confirmation. Compare the 1024 and the
   2048 takes of the same rig: the longer tail, the same balance. The models screen lists the slot as "IR 2k"; the
   block's LOW CUT / HIGH CUT trim it.
3. **The 50 memories.** Fill slots, overwrite one (the second press), delete one on the Save page (Delete ›
   Confirm delete) and one in the Studio; the slot is empty and stays empty after a power cycle. A preset that uses
   it keeps a block that passes the signal (the catalog shows it missing). Rename in the Android app or re-import
   a `.tcap` under a new name.
4. **The Studio over USB.** Captures tab: list the 50, read one (mode, source, level, taps), export `.tcap`, export
   the FIR as an IR `.wav` (it loads in the IRs tab), import a `.tcap` after the warning, Delete with confirmation.
   A protocol-25 pedal only; an older one shows the update message. Pack a preset with a capture and import it on
   an empty pedal: the capture travels and the preset's id/index point at the new slot; an old pack still reads; a
   protocol-24 pedal **refuses** the import for any capture reference (the block would play Clone 1 there).
5. **Android.** Captures tab: list, details, rename, delete; the capture itself is made on the pedal. The demo
   data predates protocol 27, so it shows the old-firmware state.
6. **The worst case in the chain.** A TCAP + an IR2K or Cab + the amp: GLOBAL › DIAGNOSTICS and
   `python tools/bench.py --profile 5`; the block budget and the overload guard as in F2. The TCAP block's bench
   (`docs/bench.md`) and the IR2K's partitioned convolution (46 ms at 44.1 kHz).
7. **Downgrade and backup.** The bank (50 captures + calibration) and the wvlib live in 0x2A0000-0x3A3000 and do
   not survive the stock firmware (it writes up to 0x3A0004); take a flash dump before (`Pedal` › `Flash copy`).
   The preset store (0x3A3000+) survives. A preset with a capture loaded on a waveod older than protocol 27 falls
   back to the first Clone capture: update the firmware before using such a preset.
8. **The update file.** `python tools/portfw.py blobs/QME-200_FW_USB_V1.2.2.bin work/waveod-dev.bin --elf
   build/fw/waveod.elf`; the emulator's `check_ownfw`/`check_usb` must pass; install it with the Studio's firmware
   screen; GLOBAL › SYSTEM shows the version.

## Effect blocks on the pedal

Not run on the pedal yet. Step 4 writes the flash at 0x2A0000-0x38B000 for the first time on the pedal (the area
the original firmware's image used; nothing reads it there): take a full flash dump from the Studio first.

1. The Cab / IR blocks sound as before (01A; GLOBAL › PRESETS › CAB / IR ENGINE switching between WAVEOD and ORIGINAL
   gives the same sound) and the MIC screen still works.
2. A block's models: VOL › Utility › Stereo Util. Gain, Polarity Invert L with headphones, Channels Swap after a
   stereo effect, Width 0: as named, no clicks when turning the knobs or switching the block.
3. Save a preset with Stereo Util, power off and on: it comes back with its knobs.
4. Studio › Effects: install `out/fx/stereo_util_m.elf` (`tools/wvfx.py build src/blocks/stereo_util.c -D
   STEREO_UTIL_COPY=1 -o out/fx/stereo_util_m.elf`: Stereo Util M, a copy under its own id), or any module. It shows in the list and on the pedal after the built-ins. Use it in a preset and save.
5. Remove it in the Studio: the preset shows MISSING there and plays through; install it again: back with its
   knobs.
6. A firmware update from the Studio keeps the library (Effects lists it afterwards).

## Modulators on the pedal

Not run on the pedal yet.

1. A preset with a delay or a modulation block: CONTROLS › a card › KEY turned to MOD 1. TYPE = LFO, SHAPE
   SINE, RATE 1 Hz: NOW moves 0..100 %.
2. + NEW LINK › a block › a parameter (a delay's mix, a volume): it moves once a second between its MOD 0%
   and MOD 100% values; the edit screen shows the value moving and MOD 1 in its corner.
3. SYNC 1/4 with TAP: the movement follows the tempo. SEQUENCE with 4 steps: steps audible, GLIDE smooths.
4. ENVELOPE on a volume or a wah: it follows the picking; SENSITIVITY moves where it opens.
5. Save, load another preset and come back: the modulators and links are there and start again from the
   beginning; the parameter's stored value is unchanged.
6. Gate SC after a high-gain amp, KEY Input: silent between notes, no chatter on the tails; Comp SC on a clean
   sound: even level, MIX for parallel compression. Auto Swell before a delay and a reverb: each note fades in,
   a new pick over a ringing note swells again (Every Note), no pick click before the swell.
7. waveod Studio › Presets › Controls…: MOD 1-4 show the settings set on the pedal; change one and record it.
8. An ADSR in Pick mode on a pitch shifter (an "auto whammy"): each note bends to the same place and comes back
   after Hold time, whatever the note does; Pick level set over the noise. Fast alternate picking at one level: each
   pick plays it (the 6 dB rise and the 30 ms guard are right for a real string); the noise between notes plays
   nothing.

## Circuit blocks on the pedal

Not run on the pedal yet. Installing them writes waveod's library in the flash (see "Effect blocks on the pedal").

1. Build the six (`tools/check_drives_fw.py` leaves them in `out/fx/*.elf`) and install them from Studio ›
   Effects; DRV › Circuit lists Dark Muff, Dark Muff Lite, Green Drive, Rodent Dist, Round Fuzz, Treble Boost.
2. Dark Muff against research/pulse's Dark Muff (heard before): the same sound at the same knobs.
3. Each one in front of a clean amp: turning a knob moves the sound without clicks or dropouts; switching the block
   on and off is a short crossfade.
4. The cost in cycles: GLOBAL › DIAGNOSTICS, "DSP: block ... us", for 01A alone and with each block added (note
   both). Against the emulator's instructions (docs/drives.md) that gives the M7's real cycles per instruction on
   this code, which decides whether hand-tuned code is worth it. Round Fuzz and Rodent Dist with Quality 4x in a
   full chain: if the overload guard trips, 2x is the answer.
5. Round Fuzz with Fuzz at 100 and a hot input: the gated, sputtering fuzz, no runaway or silence after loud notes.
6. A modulator on a circuit knob (Green Drive's Drive on MOD 1, LFO 1 Hz): it moves, a little stepwise (the main
   loop rebuilds the circuit).

## Modulation blocks on the pedal

Not run on the pedal yet. Installing them writes waveod's library in the flash (see "Effect blocks on the pedal").

1. Build them (`tools/check_modfx.py` leaves `out/fx/{chorus,flanger,phaser,rotary,vibe,tremolo}.elf`) and install them
   from Studio › Effects; MOD lists Chorus, Flanger, Phaser, Rotary, Vibe and Tremolo.
2. The Chorus steps below.
3. Flanger at its defaults (Digital Stereo, 0.5 Hz, Feedback 60 %): a smooth jet sweep; Feedback near ±99 % rings
   but stays bounded; Thru-Zero and Zero Cancel go through the cancellation point; turning Delay / Width does not
   click.
4. Phaser at its defaults (4 stages, triangle): Stages 2..12 and Feedback ±90 % while playing, no clicks; the
   photocell types (Lamp, Twin Lamp) lag on the way down.
5. Rotary at its defaults (fast): the horn's Doppler and the drum's slower throb; Rate from 6.5 to 0.8 Hz: the
   rotors slow down over ~1-2 s, the horn first; Drive 20+ gives the overdriven cabinet.
6. Vibe at its defaults (Lamp, 1 Hz, Mix 53 %): the throb lags and swings wider as Rate goes up; Mix 100 % gives the
   vibrato; Feedback adds the resonance without whistling at ±90 %.
7. Tremolo: the three waves at 5 Hz, Depth 100 % without clicks on the square; Panner moves the sound between the
   sides at a steady loudness; Sync follows the tap tempo.
8. The cost: GLOBAL › DIAGNOSTICS, "DSP: block ... us", 01A alone and with each block added.

### Chorus

1. Build it (`tools/check_modfx.py` leaves it in `out/fx/chorus.elf`) and install it from Studio › Effects; MOD ›
   Chorus lists Chorus.
2. In front of a clean amp, at its defaults (Digital Stereo, 1 Hz, Mix 50 %): a smooth chorus, no zipper, no clicks
   while turning Rate, Depth, Delay and High Cut; Type switches without a burst.
3. The types by ear: Compact / Vintage (short, centred, darker), the Analog ones (the sweep bends like a
   bucket-brigade), Octet (dense), Space 1-3 (wide, little motion), Vibrato at Mix 100 % (pitch only).
4. Sync on: Rate shows note divisions and follows the tap tempo.
5. On and off while playing: a short fade, no stale audio when it comes back.
6. The cost: GLOBAL › DIAGNOSTICS, "DSP: block ... us", 01A alone and with Chorus added (Octet too).

## Delay on the pedal

Not run on the pedal yet. Installing it writes waveod's library in the flash (see "Effect blocks on the pedal").

1. Build it (`tools/check_modfx.py delay` leaves `out/fx/delay.elf`) and install it from Studio › Effects; DLY lists
   Delay. The buffer pool must hold its 1.6 MB (twice during a spillover).
2. Digital Stereo at its defaults (400 ms, 30 %, Mix 30 %): clean repeats; Time turned while playing glides
   without a click (the heads crossfade); Sync follows the tap tempo.
3. Feedback at ±100 %: it builds up but stays bounded (the clip at ±8 inside the loop).
4. The types by ear: Analog / Bucket (darker, compressed), Tape Wide (wow), Ping-Pong and Dual (sides), Sweep
   (the swept band), Ducking (the echoes rise when you stop), Ambient / Breeze (diffused), Trem Echo, Panning.
5. Switch it off while it echoes: the echoes ring out; once silent, nothing changes the input.
6. The cost: GLOBAL › DIAGNOSTICS, "DSP: block ... us", 01A alone and with Delay added (Breeze too).

## Reverb on the pedal

Not run on the pedal yet. Installing it writes waveod's library in the flash (see "Effect blocks on the pedal").

1. Build it (`tools/check_modfx.py reverb` leaves `out/fx/reverb.elf`) and install it from Studio › Effects; RVB lists
   Reverb. Its lines take 1.6 MB of the buffer pool (twice during a spillover; with the Delay, 3.2 MB).
2. Hall Large at its defaults (3.2 s, Mix 30 %): a smooth tail without flutter or metallic ringing; Time, High Cut
   and Low Cut turned while playing: no clicks.
3. The types by ear: rooms (short, early reflections), halls, the huge ones, the clouds (Time 20 s and up), the echo
   spaces; Quality from Economy to Ultra: smoother, denser tails.
4. Switch it off while it rings: with Spillover the tail rings out; without, it stops (after a short fade) and
   does not come back stale when switched on.
5. The cost: GLOBAL › DIAGNOSTICS, "DSP: block ... us", 01A alone and with Reverb added, at Economy and Ultra.

## Plate and Spring on the pedal

Not run on the pedal yet. Installing them writes waveod's library in the flash (see "Effect blocks on the pedal").

1. Build them (`tools/check_modfx.py plate spring` leaves `out/fx/plate.elf`, `out/fx/spring.elf`) and install them
   from Studio › Effects; RVB lists Plate and Spring. Their lines take ~0.42 MB and ~0.21 MB of the buffer pool.
2. Plate, each type at its defaults, Mix 30 %: a dense, bright tail that shimmers, no flutter; Quality from Economy
   to Ultra: a smoother chorusing of the tail. Time, High Cut and Low Cut turned while playing: no clicks.
3. Spring, each type: the drip and "boing" of a spring tank on picked notes; the pair tanks (Rack Spring, Classic
   Tank) sparser, the three-spring ones (Long Spring, Wide Spring) denser; Valve Tank and the Box Tanks brighter
   (their tone circuit).
4. Switch each off while it rings: with Spillover the tail rings out; without, it stops (after a short fade).
5. The cost: GLOBAL › DIAGNOSTICS, "DSP: block ... us", 01A alone and with each added (Mid Plate, Rack Spring are
   the heaviest).

## NAM captures on the pedal

Not run on the pedal yet. Writing a capture replaces a Clone slot, and the original's 10 hold the user's own
captures: pick a slot with the user first (and keep a copy: the PC editor exports Clone captures). Slots 11..20
(waveod's, docs/nam.md) start empty: the first test of them writes there and loses nothing.

0. Slots 11..20: Studio › NAM lists 20; a capture written in slot 16 plays from a preset (CLONE › NAM on the
   pedal lists it), the original's 10 read as before; after a restart slot 16 is still there.

1. Install the firmware; the Clone slots that were not written play as before, on the original's module.
2. Studio › NAM: the slots as the pedal has them; select one, "Write a .nam capture…" (a .nam with the A2-Lite
   network, or a full A2 holding one; or `python -m waveod_studio nam amp.nam --slot N`); the chain reloads. On
   the pedal: CLONE › NAM lists it under its name, "48k" with the resampler's icon (or "44.1k"). A preset with that Clone slot: the amp's sound at the level of the others, Gain / Volume / Bass /
   Middle / Treble working, no clicks while turning them.
3. The same capture with `--44k` (no resampling): slightly brighter, cheaper.
4. The cost: GLOBAL › DIAGNOSTICS, "DSP: block ... us", with and without the Clone block; with a Cab / User IR
   added (on the original firmware the research NAM Clone module, the slower engine, made a 913 us block with an
   IR on, of the 1250 us the overload guard allows). The same preset on a build from before the faster engine
   (docs/nam.md "Cost"): the emulator counts 19 % fewer instructions for the block at 48 kHz and 11 % fewer at
   44.1 kHz, and a cache model about 40 % and 55 % fewer fetched lines; what that is in microseconds is what
   this step finds out. With the Clone block alone the short histories are in the ITCM; a preset with more than
   about 26 KB of stock modules' code in the slots before it keeps them in the OCRAM (the second case to time).
5. A preset change from a NAM preset to another NAM preset with Spillover on: the tail is cut (they do not fit
   side by side), no overload, no stale sound.
## Spectrum analyser on the pedal

Steps 1-4 passed on the pedal (9883847). Nothing is written to the flash.

1. A block's edit screen, FFT: the strip goes, the analyser shows; playing, the "after" area moves with the guitar,
   the grey "before" line under it. Turn a drive's gain: harmonics grow; an EQ's band: the curve bends there.
2. Tap the legend: INPUT / OUTPUT of the preset. Tap the plot: the cursor and its readout; hold: PAUSED.
3. The UI stays responsive with it on (knobs, touch); GLOBAL › DIAGNOSTICS "DSP" does not move when FFT is
   switched on (the analysis runs in the main loop, not in the audio interrupt).
4. FFT off: the usual screen; leaving the screen and coming back keeps the choice.

## Writing the flash without a cut in the sound

Verified in the emulator: BANK- + BANK+ with a tone playing, the settings stored 2985 ms later, no block below half
the level (before: down to 3.6 % at 2988 ms, then the fade in; on the pedal the erase lasts longer); the original
Cab module (cab engine = original) bit-exact with its data read from the copy, also with the IR library wiped from the
emulated flash after the chain was built. On the pedal (2026-11-20): no cut any more after a mode change. The original
Clone engine is not covered in the emulator (no capture in its flash): step 3 still to do.

1. Play, change the footswitch mode (BANK- + BANK+), keep playing 5 s: no cut ~2-3 s later.
2. A setting in GLOBAL (any), and SAVE of the preset: no cut either.
3. A preset with a Clone capture on the original engine (not NAM): it sounds as before; saving keeps the sound.
