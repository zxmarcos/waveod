# Tone Capture

The pedal measures a rig and plays it back. Four modes, all implemented:

| Mode | What it captures | How | Status |
| --- | --- | --- | --- |
| Guitar / Acoustic | the instrument plugged into the input | two takes of the same phrase (the target, then yours), a correction curve between them | **implemented (F3)** |
| Stomp | a real drive / distortion pedal | an internal drive is the source; the correction between it and the pedal's return | **implemented (F2)** |
| Amp | a real amp through its FX loop | an internal amp is the source; the correction between it and the return | **implemented (F2)** |
| Cabinet / IR | a speaker and the microphone in front of it | a log sweep through a power amp, the mic through its preamp into RETURN | **implemented (F1)**; the 2048-tap IR in a Clone slot (F3) |

The wizard is the second setting of the GLOBAL screen's LATENCY card, under the latency test (its value reads
the mode it was last used in, `Cabinet / IR` until one is picked); it opens `ui/screens/scr_capture.c`. Guitar / Acoustic is the first card: two takes at the input
(the target instrument, then the player's own), a correction curve between them, saved in the tone capture bank and
applied at the head of the chain. All four cards run their whole flow.

## The wizard

```
Mode ─┬─ Guitar / Acoustic ─ Level ─ Capture (take 1: target) ─ Capture (take 2: yours) ─ Result ─ Save ─ Apply
      ├─ Cabinet / IR ─ Wiring ─ Level ─ Capture ─ Result ─ Save (IR, 1024 or 2048)
      ├─ Stomp ─────── Source ─ Monitor ─ Level ─ Capture ─ Result ─ Save ─ Apply
      └─ Amp ───────── Source ─ Wiring ─ Monitor ─ Level ─ Capture ─ Result ─ Save ─ Apply
Mode ─ Calibrate (the loopback, every mode)
```

| Page | What it shows | Buttons |
|---|---|---|
| Mode | four cards: Guitar / Acoustic, Stomp, Amp, Cabinet / IR; the chosen card is amber | Continue · Calibrate |
| Level (Guitar) | the live INPUT meter (the top bar's input, measured before the take), "Keep the input peak below 0 dBFS" or the clipping warning, and what the two takes will be | Measure |
| Capture (Guitar) | take 1 of 2, "Take 1: the target", the ten-second phrase guide (one mixed phrase) and the take's INPUT peak; after it, "Target measured" with "Start take 2" (swap the instrument); then take 2 of 2 with the same guide; a refused take says which reason (clipped input, no sound, half a take, or a take that drifted) and, on the second take, that both are repeated | Stop / Start take 2 / Try again (the amber button; this page has no secondary) |
| Source (Stomp / Amp) | the internal model the real one is compared with: `MENU_DRV` for Stomp, `MENU_AMP` for Amp, three rows at a time, MENU turns = model and MENU = choose | Choose · Back |
| Wiring (Cabinet) | SEND → power amp input · speaker out → cabinet only · microphone → mic preamp → RETURN, and the amber line "Never connect a speaker output directly to the pedal." | Next: level · Calibrate |
| Wiring (Amp) | what reaches RETURN: the amp's FX send · a loadbox / DI on its speaker out · a microphone and its preamp; the pedal sends the guitar into the amp and compares what comes back | Next: monitor · Back |
| Monitor | A/B: "Source: the internal model" (heard through the outputs) against "Target: the FX return" (what the real pedal sends back) | Next: level · A/B |
| Level | the RETURN meter for a cabinet, both meters (RETURN and SOURCE) for Stomp / Amp, the INPUT meter for the Guitar; the clipping warning and the instruction to start low | Measure |
| Capture | the progress and the live meters; the main outputs are muted. Cabinet: the sweep plus 0.6 s. Stomp / Amp: play until Stop. Guitar: two ten-second takes, each ending by itself | Stop (Stomp / Amp / Guitar) · Cancel / Try again |
| Result | Cabinet: the IR's 1024 (or 2048) taps as a curve, "1024 taps · 23.2 ms" ("2048 taps · 46.4 ms"), the peak, the direct sound's sample and time. Stomp / Amp / Guitar: the correction's 512 taps, "Correction · 512 taps · 11.6 ms", the level trim, the largest boost and cut and the match (coherence) in % or the two takes' stability in dB; A/B only for Stomp / Amp | Save IR · New capture (Cabinet); Save capture · A/B (Stomp / Amp); Save capture · New capture (Guitar) |
| Save | for the Cabinet, the format first (User IR · 1024, a User IR slot 1..20, or Clone · 2048, one of the original's Clone slots 1..20), then the slot, its occupant and a name (16 characters for an IR, 17 for a capture, on the shared keyboard); for Stomp / Amp / Guitar the capture slot 1..50. A second press confirms replacing what the slot held, and an occupied capture slot offers a second button, Delete, which asks once: the slot becomes empty (a preset that has a block of it keeps the block and the signal passes) | Save / Replace · Confirm replace · Delete / Confirm delete (captures) |
| Apply | "Capture saved": apply it to the preset the wizard ran on, or start a new preset with it | Apply to the current preset · Create preset |
| Calibrate | the SEND → RETURN cable instruction, the meter and the progress of the calibration take | Measure loopback · Save calibration · Back |
| Note | the unsaved-edits warning of a Stomp / Amp take | Continue anyway · Cancel |

Controls: MENU press = the amber button; MENU turns (or knob 1) = the source model / the slot; SAVE = save there;
A = the name page; EXIT or GLOBAL = one page back, cancelling a running take first (and leaving the screen cancels
the session and releases the analysis' scratch). Touch: the cards, the list rows, the buttons, the slot and the name
do the same. A take ignores the footswitches, preset saves, the drum machine and the controls' links while it owns
the audio.

### The temporary chain and the warning

A Stomp or Amp capture compares the internal model with the real pedal responding to **the same input**. For that
the pedal's SEND has to carry what enters the model, so the wizard mounts two blocks at the head of the preset
while it measures (`model/tonecap.{h,c}`):

```
guitar -> [SND] -> [source model] -> the preset's blocks -> outputs        SEND -> real pedal -> RETURN
```

The SND block comes first and the source right after it; everything the preset had shifts along. The source
follows the send: nothing after the source can reach it, and the send carries the dry guitar itself, not what an
effect before it made of it. The result is validated before anything is measured (a SND immediately before the source, at
the expected position, with the requested item); a preset without room for two more blocks is refused with the
preset untouched ("No room: the chain needs two free blocks (SEND and the source).").

Mounting and then giving the chain back means reloading the preset. A preset with unsaved edits loses them, so the
wizard warns before it starts ("This preset has edits that were not saved. The capture builds a temporary chain and
then reloads the preset: those edits would be lost. Save the preset first, or continue anyway."). The Cabinet / IR
flow does not touch the preset and does not warn. Leaving the wizard without applying reloads the preset
(`rig_load`, which drops the temporary chain and the edit mark); applying keeps the new chain and leaves the preset
**edited**, to be saved with SAVE as usual.

### Monitor

`engine_monitor(1)` crossfades the **outputs** to the FX return over one block, exactly like the other fades, so
A/B compares the internal model playing through the outputs with the real pedal's answer. The chain keeps running
and the SEND keeps carrying the guitar, so the comparison is honest. The monitor is not in the SEND: whoever listens
there (a real amp) does not hear the switch. The A/B is offered on the Monitor and the Result pages and is switched
off when those pages are left.

### Applying a capture

**Apply to the current preset** turns the wizard's chain into the preset's own: the SND is removed, the source keeps
its place with the knobs the take measured (from the header, not from the screen) and the capture's Clone item is
inserted right after it with **Gain = 100**. The Clone entry's default of 50 would leave the block half dry, so the
clone would never be heard alone; 100 is the capture by itself. The item's **Volume** gets the header's measured
**level trim**: the minimum-phase FIR normalises its overall gain away (its peak ends at 0.99), so the clone's
loudness is set on the block's LEVEL — the trim mapped by the block's own curve, `k = 50 + trim / 0.48` below 50
(−24 dB at 0, 0 dB at 50) and `50 + trim / 0.24` above (+12 dB at 100), clamped to 0..100 — and Bass / Middle /
Treble start neutral at 50 (the capture is the correction, not a taste). **Create preset** does the same on the
first empty preset place and names it after the capture, showing its label ("31A") in the toast. Both leave the
capture stored in the bank; the new preset is saved, the current one is left edited for the player to save.

## The cabinet / IR chain

```
   SEND ──────► power amp ──► speaker ──► cabinet
                                              │
                                          microphone
                                              │
                                          mic preamp
                                              │
   RETURN ◄───────────────────────────────────┘
```

The pedal is not in the guitar's path: it plays a measurement and listens to the result. The guitar is unplugged
for the take; it is the pedal's own send that feeds the power amp.

- **Wiring.** `SEND` → the power amp's input; the speaker output → the cabinet **only**; the microphone → its
  preamp → `RETURN`. A speaker output carries the power amp's full voltage and is never connected to the pedal's
  jacks: the wizard shows that line on the wiring page.
- **The send.** A 0.5 s logarithmic sine sweep from 20 Hz to 20 kHz at the pedal's 44.1 kHz rate, written to the
  FX send after the chain and before the send's fixed filter (so the calibration sees that path too). The sweep's
  22050 samples are computed in the main loop (the double phase and `sinf` stay out of the interrupt); the
  interrupt only plays them. A take owns the send for the sweep and its 0.6 s post-roll; the chain keeps running,
  but the main outputs are muted from the start of the take through the analysis, so nothing reaches the PA.
- **The return.** The FX return's two channels are averaged (0.5 × (L + R)) into a 16384-sample ring (371 ms) in
  SDRAM. The main loop deconvolves the ring as its blocks fill, so a long capture is never held whole. A return
  that reaches full scale ends the take as failed and marked clipped (the screen says to lower the power amp or
  the mic preamp); a ring the main loop cannot keep up with ends it as failed too, rather than dropping samples.
- **Alignment.** The converters read the return at the start of an audio block and write the send at the end of
  the same block, so the first return block of a take answers the send before the sweep and is dropped. From then
  on every return block answers a sweep block, and the measured impulse response carries the round trip's delay
  as its direct sound's lag. The take is the sweep plus 0.6 s of the response (1.1 s; the progress bar covers
  both), after which the analysis runs in the main loop.
- **Deconvolution** (`dsp/sweep.c`, `dsp/deconv.c`). The return is correlated with the sweep's analytic inverse
  (the sweep with a +6 dB/octave pre-emphasis, time-reversed), in blocks of 4096 samples: each block is
  transformed, multiplied by the inverse's conjugate spectrum and added to the correlation's spectrum, so no
  sample of the return is kept whatever the take's length. The correlation is then divided by the kernel — the
  sweep correlated with the same inverse — which removes exactly the sidelobes the inverse sweep's approximation
  leaves behind (about -20 dB without the division). The quotient is the impulse response on the block's grid,
  inverted back to 4096 samples (92.9 ms). A response longer than that window wraps onto its start, before the
  direct sound; the saved IR keeps only the window's beginning (below).
- **Result.** The largest |tap| is the direct sound: its lag is the round trip's delay and its level the peak in
  dBFS. The result page draws |IR| over the chosen length (1024 or 2048 taps) in 113 columns, with the peak, the
  lag in samples and its time.
- **The saved IR** (`capture_ir_to_slot`). The 1024 taps starting 8 samples before the direct sound (at 0 when the
  peak is closer than 8), zero-padded past the deconvolution's window, normalised to a 0.95 peak and quantised to
  24 bits (scale 2<sup>-23</sup>) exactly as every User IR is: 1024 int32 in a slot's 4096 bytes. The transport
  lag is therefore not in the slot (the direct sound sits at tap 8), and a silent result writes nothing. The
  write goes through `engine_flash_begin` / `engine_flash_end` and the catalog is rebuilt afterwards, so the new
  IR is in the IR menu at once; a Cab / User IR block plays it like any other User IR.
- **The 2048-tap IR** (`capture_ir2k_to_clone`, the save page's Clone · 2048). The same window and the same
  quantisation, 2048 taps long (46.4 ms: 92.9 ms would need the whole deconvolution window, so the take's tail is
  half of it), written into one of the original's Clone slots as an **IR2K** record (`fw/ir2k_format.h`: a
  0x88-byte header with the magic, the version, the tap count, the rate, the name, the CRC-32 and the direct
  sound's lag, then 2048 taps of 3 bytes; 6280 bytes of the slot's 8192). The header leaves the two words the
  original's Clone module reads as its IR lengths (+0x7c and +0x84) at zero - the NAM capture's trick
  ([nam.md](nam.md)) - so the stock firmware finds no IR there and passes the signal, and waveod's own block plays
  it (`engine/ir2k_block.c`, [blocks.md](blocks.md#ir-2k-the-clone-slots)). The User IR slots keep their 1024
  taps, so a long IR never takes one of them. The Clone slot loses whatever capture it held: the save page says
  so, and saving over an occupied slot asks for a second press, as the Studio's NAM writes do.

## The Stomp and Amp capture

```
   guitar ► INPUT ─► [SND] ─► [internal drive / amp] ─► the rest of the preset ─► outputs
                      │
                      └──► the real pedal / amp ────► RETURN   (what it answers to the same guitar)
```

- **Wiring (Stomp).** The guitar into the pedal's INPUT; the pedal's SEND into the real pedal's input; the real
  pedal's output into RETURN. The internal drive is the source; the correction between the model's output and what
  the real pedal sends back becomes the clone.
- **Wiring (Amp).** The guitar into the pedal's INPUT, so the SEND carries the guitar into the amp's input. What
  reaches RETURN is the amp's FX send, or a loadbox / DI on its speaker output, or a microphone and its preamp. A
  speaker output is never connected to the pedal's jacks, and the page shows that line.
- **The take.** One take, two streams at once, through the hooks that already existed: `capture_audio_slot` (in the
  chain, after the source block) meters the model's output into the 16384-sample source ring, and
  `capture_audio_return` (the FX return read at the block's start) meters the real rig into the return ring.
  `capture_poll` pushes the two rings as a pair into two Welch analysers (2048-sample Hann windows, 50 % overlap)
  and accumulates the cross-spectrum beside the two PSDs; the take ends on **Stop**, so its length is the player's
  (the progress bar is nominal over 10 s while it runs, and `capture_stop` enters the analysis). The outputs are
  muted throughout, as for a cabinet.
- **What it measures.** The correction is the frequency response of the target over the source, on the Welch
  grid: the curve (`eqmatch_curve`, 1/12-octave smoothing, ±24 dB, 30 Hz-18 kHz), the level trim (10 log₁₀ of the
  target's power over the source's, 30 Hz-18 kHz, after the correction) and a 512-tap minimum-phase FIR
  (`minphase_fir`, the same 11.6 ms as the design). The result page draws the |H(f)| it measured over 113
  log-spaced points, with the trim, the boost/cut extremes and the match.
- **The gate is the real coherence.** Two different performances with similar spectra would fool a shape
  comparison, so the gate is the magnitude coherence, per bin

  ```
  c(f) = |Σ T conj(S)| / sqrt(Σ|T|² Σ|S|²)
  ```

  (T the return's window spectrum, S the source's, over the take's windows), averaged over the bins whose centre
  is in 100 Hz-8 kHz and clamped to [0,1]. The same event — any gain, any EQ, any constant delay — reads about 1;
  two independent performances read about 1/√windows (0.18 for the 31 windows of a 0.74 s take, 0.175 measured)
  and fail the 0.5 gate. Bins more than 90 dB under their side's band peak are skipped (their phase is the
  numerical floor's). The shape comparison is still computed as a diagnostic in `capture_info.coherence`.
- **The finite window.** The Hann taper is fixed to the window while the content slides, so a constant lag is a
  pure phase only while it is small against the 2048 samples (46 ms). The coherence reads 0.976 at the documented
  loop's 124 samples (`LAT_BUFFERS`), 0.903 at 256, 0.665 at 512 and falls under the gate from about 1024; the
  wizard adds no artificial alignment. It builds the SEND at the head instead, so the model and the real pedal see
  the same input and the two streams keep the loop's own lag; the curve is unaffected because a lag is a phase on
  the cross terms.
- **The silent source is refused.** The source PSD's mean bin power over 30 Hz-8 kHz must be above 0 and at least
  `EQ_SILENT_POWER` (1e-7, about -99 dBFS RMS of white noise). Digital silence (`ssum == 0`) also fails. Without
  that gate the curve would be fabricated from nothing.
- **The loopback calibration** applies here too: the target PSD (the only side that goes through the converters)
  is divided by the calibration's power response on the PSD's own bins, with the same -60 dB floor. The same cable
  measured with the calibration in place comes out flat; without a calibration the take is uncorrected (the wizard
  treats the calibration page as the one place to measure it, for either kind of capture).
- **Saved:** `save_tcap` fills the 160-byte header (mode, source id and name, the 17-character capture name, the
  level trim, the boost/cut extremes, the sample rate, the source's on/off and its 15 knobs at the take) and
  quantises the 512 taps as `(int16_t)lrintf(tap * 32768)`, writes the record with `tcap_put` (which recomputes
  and checks the CRC) and calls `rig_rebuild`, so a preset already playing that slot picks the capture up.

## The Guitar / Acoustic capture

```
 take 1 (the target)  target instrument ► INPUT  ─── ten seconds of the phrase ───┐
                                                                                  │  T(f)
 take 2 (yours)       your instrument   ► INPUT  ─── the same phrase ─────────────┤
                                                                                  │  S(f)
 the clone: |H(f)| = |T(f)| / |S(f)| ─► the 512-tap minimum-phase FIR ─► the head of the preset
```

- **Two takes, one instrument each.** The instrument goes into INPUT; the pedal records the target instrument first
  and the player's own second, the same phrase both times. Each take is ten seconds (`CAP_TAKE_SECONDS`) and ends by
  itself; **Stop** ends one earlier. The guide asks for **one mixed phrase across the whole ten seconds** - "open
  chords and single notes across the neck, mixed evenly" - because the gate compares the take's first five seconds
  with the rest: a phrase that changes material exactly at that boundary (chords, then only single notes) can read
  over the 3 dB gate even when the player was steady. Between the takes the session waits (`CAP_WAIT`): the player
  swaps the instrument or the cable, then **Start take 2** (`capture_next`) begins the second take. The wizard builds
  no chain on the preset and does not warn about unsaved edits: unlike Stomp and Amp, nothing of the preset changes
  until the capture is applied. The main outputs are muted while a take runs and its analysis follows, as for every
  other capture; during the pause they play the guitar again, so the player hears the swap.
- **What is measured.** `capture_audio_input` copies the guitar into the 16384-sample ring the EQ modes' source uses;
  `capture_poll` splits it into two Welch analysers (2048-sample Hann windows, 50 % overlap): the take's first five
  seconds and everything after them. The two halves' mean powers are compared with `eqmatch_stability` - the worst
  1/3-octave difference over 100 Hz-8 kHz - and a take over **3 dB** (`EQMATCH_STABILITY_MAX`) is refused: the
  performance changed mid-phrase (a level or tone change, a different instrument). A take stopped before the
  five-second boundary has no second half at all and fails as "one half had no sound". A take with no signal over
  30 Hz-8 kHz (under the same `EQ_SILENT_POWER` floor as the Stomp / Amp source) is refused as **silent** - two
  silent halves are as "steady" as anything, so the reason is its own. The result page shows the session's worst
  stability ("steady 0.8 dB").
- **The correction.** The two takes' PSDs (each the window-count-weighted mean of its halves) go through
  `eqmatch_curve`: 1/12-octave smoothing in power, target / (source + eps), ±24 dB, 30 Hz-18 kHz, the 1/3-octave
  taper at the edges. The minimum-phase 512-tap FIR (`minphase_fir`) is what the record holds, and the trim is 10
  log₁₀ of the target's power over the source's (30 Hz-18 kHz), set on the Clone item's Volume by Apply, exactly as
  for Stomp and Amp.
- **No target/source coherence.** The two takes are two performances by definition, so there is nothing common to
  correlate; the gate is the within-take stability above, and the shape proxy (`capture_info.coherence`) and the
  real coherence (`xcoherence`) stay 0 in this mode.
- **No calibration either.** The loopback calibration measures SEND → RETURN (the converters and the cable of the
  FX loop). Both Guitar takes go through the same input and the same converter, so the calibration's magnitude
  cancels out of the target/source ratio; dividing it out would shape the clone with a path neither instrument went
  through. The Calibrate page stays, for the cabinet and the Stomp / Amp captures.
- **A clipped input is refused.** In this mode the measured signal is the input itself, so its full scale is the
  take's, exactly as the cabinet's return is: a take whose input peak reached 0 dBFS at any moment (the level page's
  meter turns red, "lower the instrument") fails as **clipped** when it ends, and has no FIR - the input stage's
  distortion would sit in every bin of both halves and the ratio would encode it. A failure on the second take
  repeats both takes (the target's PSD is the pair's other side), so the page says to plug the target back in.
- **Saved:** the 160-byte header has mode **0** (`TCAP_GUIT`), `source_id` 0 (there is no internal model),
  `source_on` 0 (nothing internal was in the path) and the 15 source knobs zero. `source_name` carries the instrument
  that was measured - the capture's own 17-character name, truncated to its 16, the only description of the target a
  record holds - while `name` is the user's label, as in the other modes. `save_tcap` quantises the 512 taps,
  writes the record with `tcap_put` and rebuilds the catalog.
- **Applied at the head.** Apply (or Create preset) inserts the Clone item at **position 0** of the chain
  (`tonecap_apply_guit`): the instrument enters the first block, so nothing may precede the clone - an effect before
  it would feed it an already-processed signal, and the correction was measured on the instrument's own spectrum.
  Every block the preset had shifts one place along. Gain 100, Volume from the header's trim (the block's LEVEL
  curve, clamped to -24..+12 dB) and Bass / Middle / Treble neutral, as for Stomp and Amp; the preset counts as
  edited, so SAVE keeps it. A preset with no free chain cell is refused with the preset untouched ("Could not apply
  the capture").

## The loopback calibration

The pedal's converters, its send and return path and the cable are part of every capture. The calibration measures
them once and divides them out:

1. A cable straight from `SEND` to `RETURN`, with no amp, cabinet or microphone (the page's hint says so), and
   **Measure loopback**.
2. The take is the same CAB take (sweep and post-roll), analysed the same way: its impulse response is the chain
   SEND → cable → RETURN. A calibration take is never itself corrected.
3. **Save calibration** stores it in the tone capture bank (type 1, key 0): a 20-byte `TCAL` header (version, 1024
   taps, the sample rate, the direct sound's lag, the normalising gain) and 1024 taps of 3 bytes, big enough to
   keep the absolute gain, 3092 bytes in all.

With a calibration stored, every later capture has its magnitude divided by the calibration's on the analysis'
own grid, keeping the phase it measured; where the calibration has a null the division stops at -60 dB below its
peak, so nothing is boosted out of nothing. For a cabinet, the division is on the deconvolution's 4096-point grid;
for Stomp and Amp, it is on the Welch PSD's 1025 bins — the calibration's 1024 taps zero-padded to the 2048-point
window evaluate its exact DTFT at those centres, so no interpolation is needed. A loopback measured with the
calibration in place is therefore a unit impulse (a flat response, peak near 0 dBFS); the uncorrected capture of
the same cable is the calibration's own curve.

The wizard enables a stored calibration when it opens and after saving one. Without a calibration the captures go
uncorrected; the bank keeps at most one (there is no on/off row yet). The calibration survives a reboot because
the bank is opened at start-up (`tcap_open`, from `catalog_open`).

## The tone capture bank and the 50 memories

The last 96 KB of the effect-library area, `FLASH_TCAP` 0x38B000 to the preset store at 0x3A3000 (24 sectors), is
one WVS log of its own (`fw/tcap_store.c`, `fw/wv_store.c`): type 0 is a capture keyed by slot (0..49), type 1 the
calibration at key 0. A capture's record is **1184 bytes** (`fw/tcap_format.h`): a 160-byte `TCAP` header and 512
`int16` taps, so the 50 slots fit with room to spare. A record cut by a power failure or damaged in the flash reads
as absent: the log's CRC and the header's own magic, version and CRC are checked before a curve can play.

The header:

| Offset | Field |
|---|---|
| +0x000 | `magic[4]` = "TCAP" |
| +0x004 | version 1, mode (0 Guitar, 1 Stomp, 2 Amp), `taps_log2` = 9 (512) |
| +0x008 | the source model's library id and its 16-character name (Guitar: 0 and the instrument's label) |
| +0x01C | the capture's 17-character name (not NUL-terminated when full) |
| +0x02D | `reserved2[3]` |
| +0x030 | the measured level trim in dB, the largest boost and cut in dB |
| +0x03C | the sample rate (44100) |
| +0x040 | the CRC-32 of the header and the taps |
| +0x044 | `u8 source_on` (1 = the source was on at the capture) and `reserved3[3]` |
| +0x048 | the source's 15 knobs at the take, in knob order |
| +0x084 | `reserved4[28]`, padding the header to its 160 bytes |

F1 wrote only the calibration there. F2 fills the 50 slots: the wizard's Save page lists them (`Capture slot 1 of
50`, its occupant's name, a two-press overwrite confirmation and, on an occupied slot, a `Delete` that asks once),
and the Clone menu lists them after its 20
file-system entries (the 21st to the 70th), under each record's name and with its id `0x1E000000 + slot`. A capture
block plays one (the tone capture engine block, `engine/tonecap_block.c`, [blocks.md](blocks.md)); an empty or
damaged record is not a capture — a preset that held it resolves as missing and passes the signal, and the block's
own `init` refuses a bad CRC if the data does reach it.

Deleting a capture (`tcap_delete`: the Save page's `Delete`, protocol 27's `0x1F000037` and the Studio's Delete) needs
no erase: the bank's log takes a record of the slot that is shorter than a capture, so the newest record of the slot is
that one and the slot reads empty — now and after the next start-up, which scans the log again (a forget in RAM alone
would bring the capture back with the power). The capture itself is dropped by the next clean-up, as an overwritten
record is. A preset that has a block of the deleted slot keeps the block: the slot resolves as missing and the block
passes the signal from the next one, which is what the pedal warns before the second press and what the Studio's
confirmation says.

waveod Studio's **Tone Capture** screen (`studio/`) lists the 50 slots, reads one, writes one and deletes one (protocol
25, `editor/wv_tcap_msgs.c`; the message shapes in [architecture.md](architecture.md)); the screen is the pedal
wizard's counterpart, not a second capture flow (capturing needs the real rig on the pedal).
`0x1F000034` lists the 50 in one 950-byte message (`{u8 used, u8 mode, char name[17]}` per slot), `0x1F000035` reads
one back as its 1184-byte record, `0x1F000036` writes one, checking the header and its CRC before it suspends the
flash and rebuilding the chain afterwards so the preset in play picks the capture up, and `0x1F000037` deletes one
(`{u32 slot}` → `{u32 slot, i32 error}`: -10 for a slot past 50, -11 when the flash refuses the record the delete
leaves). A waveod older than protocol 27
has no bank: the screen reads `info`'s protocol first and, below 27, says the pedal's firmware is older instead of
asking (it offers the Pedal tab, where the update is). The screen shows each slot's
mode and name and, for the picked one, the record's own fields (mode, name, the source model and its id, the level
trim, the largest boost and cut, the sample rate, whether the source was on) and its 512-tap FIR. Its four actions:

- **Export `.tcap`** — the record's 1184 bytes as the bank keeps them (header, CRC and taps;
  `studio/waveod_studio/tcap.py`). It is the file the screen also imports: a `.tcap` is accepted only with its magic
  `TCAP`, version 1, `taps_log2` 9 and a CRC matching the header and the taps, and anything else is refused with the
  reason and nothing written.
- **Export the FIR `.wav`** — the 512 taps as an IR `.wav` the **IRs** screen imports: 44.1 kHz, mono, 16-bit PCM,
  the taps exactly as the Clone block convolves them (Q15, tap 0 first, the same polarity, nothing normalised, no
  pre-roll shift), so its samples are the record's taps bit for bit. It is 11.6 ms long: the IRs screen zero-pads it
  to its own 1024-sample slot, which is the same filter with a shorter tail. The record's `level_db` is not in the
  `.wav` — the block's Volume knob carries it (Apply writes it there), so the file holds the curve's shape, not the
  captured loudness.
- **Import a `.tcap` into a slot** — the file is checked and shown before anything is written, and the sheet names
  what the slot loses (its occupant's name and mode), as the NAM screen's does; the name is edited there (17
  characters) and the CRC is computed again over the record written. The pedal checks it once more.
- **Delete the picked capture** — the sheet says what goes: the record cannot be recovered here (export it first if it
  is one of yours), and a preset whose Clone block holds the slot keeps the block, which then shows as missing and
  passes the signal. The list is read again afterwards. A pedal older than protocol 27 has no delete to offer either.

A preset pack carries the tone captures its Clone blocks name, too ([preset_pack.md](preset_pack.md)): the export
reads each record through protocol 27 and puts it in `tcap/NN.bin` as the bank keeps it, and the import writes it
into the receiving pedal's bank (the same bytes where they are, else a free slot) and moves the block's id and
catalog index to that slot. A pedal older than protocol 27 has no bank, so the import is refused there (`old_firmware`)
until its firmware is updated: nothing is written. A record that does not read whole is left out rather than packed.

**A preset with a tone capture on a waveod without the bank.** The Clone item's id (`0x1E000000 + slot`) means
nothing to a firmware that predates the bank, so its catalog falls back to the first item of the menu: the block
plays the **first Clone capture** (Clone 1), not the record the preset names — and not "missing". The delete and
`missing` behaviour above is this firmware's own rule (an id of the bank that is not in the bank resolves as missing);
an older one does not have it. Update the pedal's firmware before using such a preset on it (the pack import refuses
any capture reference for the same reason, whether the pack carries the record or the slot was empty). The fork manual
carries the same warning; when the fork branch merges this one, its Tone Capture section needs this paragraph too.

`tcap_data_off` checks the record's length alone (it is the WVS log's payload, already CRC-checked by the log): a
1184-byte record whose own header or tap CRC is bad still reaches the tone capture block, whose `init` refuses it, so
the slot passes the signal rather than playing a wrong curve (the original's Clone module never sees a capture's
bytes). `tcap_get` (the API, the wizard, the editor's read) checks the header's magic, version and CRC on top of
that.


The bank is waveod's: the stock firmware has no idea what 0x38B000-0x3A3000 holds, and its image reaches over the
area, so going back to it loses the calibration and the 50 captures, exactly as it loses waveod's effect library
and the library in `wvlib`. Take a flash dump (waveod Studio) before a downgrade if they matter.

## The analysis memory (the looper's scratch)

The whole analysis is **411 548 B** (about 411 KB): the cabinet path's 280 912 (the PSD 51 256, the minimum-phase
working memory 30 736, the precomputed sweep 88 200 and the deconvolver 110 720) plus the EQ path's 130 636: the two
PSDs, the two cross-spectrum accumulators, the three power spectra (the target's, the source's and the Guitar mode's
kept target take, whose two analysers the second take reuses for its own halves), the correction's magnitude in dB
and then linear, the 113-point curve for the result page and the 512-tap FIR in float and in the record's int16. The OCRAM does not have it (the bank's 18 312 B in `.bss` leave about 2.7 KB of the OCRAM's ~21 KB
free). It lives in the looper's 15.8 MB
SDRAM sample buffer while that buffer is idle (`looper_scratch`); a build without the looper (no
`WAVEOD_ENABLE_LOOPER_DRUM`) gets an SDRAM area of its own, and the two 16384-sample rings (the return's and the
source's, 64 KB each) are statics in both. It is never in the OCRAM. The bytes are those of the host build's
`sizeof` (`ANALYSIS_BYTES` in `capture.c`); the pedal's 32-bit pointers make the structs about 100 B smaller.

The lease is why a recorded loop blocks a capture: the buffer holds the loop's samples, and the wizard will not
erase them. `looper_scratch` hands the buffer over only when the looper is empty, not armed or waiting, with no
command pending and no overdub to undo; from then until the capture cancels or releases it, the looper cannot start
or touch the buffer (a footswitch or a command during a take does nothing). The level page then shows **"The looper
has a recorded loop or is active. Stop it and erase the loop in the looper screen first."** in red instead of
starting. Erase the loop in the looper screen (or stop and erase it from its footswitches) and measure again. The
scratch stays leased while a finished result is shown, because the IR or the curve on the result page is that
memory; the next take cancels the previous one first.

## The CPU cost

A 512-tap direct FIR is 512 multiply-accumulates per frame, 22.6 M MAC/s at 44.1 kHz; the three tone bands (biquads,
run only when a knob is away from 50) and the mix/level add a few operations per frame. **The design's estimate is
about 4 % of the 600 MHz core**, from 1 MAC per cycle with the tone bands at rest. That is an estimate, not a
measurement: the FIR's inner loop loads a tap and a line sample per MAC and carries its loop counters, so it costs
more than one instruction per MAC. The emulator counts **183 046 instructions per 64-frame block** with the bands at
rest (186 947 with the three bands at their extremes; the harness is `tools/tonecap_bench/`, which builds the block
with the firmware helpers it calls linked in); for comparison, the Brit 45 amp is 37 637 instructions on the
same signal and the Cab engine a measured 42.15 k cycles a block on the pedal ([cab.md](cab.md)). Instructions are
not cycles (the M7 issues two at best and waits on the SDRAM), so what the block costs in microseconds is only
known on the pedal. The procedure, and the numbers to write down, are in
[bench.md](bench.md#the-tone-capture-block); the design's worst case (an amp, the capture and a Cab in one preset)
must stay under the overload guard's 1.25 ms of the 1.45 ms block. This is the plan's last gate before the release.

## Limits

- **1024 taps**, 23.2 ms at 44.1 kHz: what a User IR slot holds and what the Cab / IR blocks play. The
  deconvolution's window is 4096 samples (92.9 ms); the saved IR keeps its first 1024 samples from just before the
  direct sound. **2048 taps (46.4 ms)** is the Clone · 2048 format: an IR2K record in a Clone slot, played by its
  own block. A cabinet whose tail is longer than 46 ms is still cut (the window allows 92.9 ms, but the record is
  a Clone slot's 8192 bytes: 2048 taps of 3 bytes and the header).
- **512 taps** (11.6 ms) is a Stomp / Amp / Guitar capture, the minimum-phase correction the Clone item plays, and
  what the TCAP record holds. A rig whose correction needs a longer tail is not representable in it.
- The 0.5 s sweep covers 20 Hz-20 kHz. A rig whose response has a long tail beyond 0.6 s (a big room, a long
  spring) has its end cut by the take, and a response that reaches the beginning of the 4096-sample window wraps
  before the direct sound; neither is corrected.
- The Stomp / Amp take is live: the player must play the same thing through the model and the real pedal, for long
  enough to give the coherence tens of windows (about a second of playing, more is better). A silent source flunks
  the gate on purpose, and two unrelated performances read about 1/√windows.
- The coherence's delay limit (above): a loop whose lag approaches the 2048-sample window (46 ms) fails the gate.
  The wizard aligns nothing; the pedal's own documented loop (124 samples) is far inside.
- The calibration is one per pedal, not per mode or per slot, and there is no page to remove it yet. Without it
  the Stomp / Amp takes are uncorrected (a level trim absorbs part of the difference, the curve does not).
- The wizard needs **two free chain cells** at the head of the preset (SEND and the source). A full preset is
  refused with the preset intact and the message saying how many blocks are needed; the player frees two. The
  Guitar capture needs **one**: Apply inserts it at position 0 and shifts the preset's blocks along.
- The Guitar takes are **ten seconds each**, and the gate compares each take's first five seconds with the rest: a
  take stopped before five seconds (or a phrase played only at its beginning) has no second half and is refused, as
  is one whose level or tone changes mid-phrase. The same **mixed** phrase - open chords and single notes throughout,
  not chords for five seconds and notes for five - played with both instruments at a similar level, is what passes:
  the gate's boundary is the take's own halfway point. The take's own input peak is on the capture page and the live
  one on the level page.
- **A clipped input is refused** (the measured signal is the input in this mode): the level page turns the meter red
  and the take fails as "the input clipped" at its end, like a clipped cabinet return. A different instrument, room
  or playing position needs its own capture: the curve is one instrument's spectrum over another's.
- **No real gear has been captured yet**: no cabinet, no real drive and no real amp (the routes are in
  [verification.md](verification.md)). The unit tests use a synthetic amp and a synthetic loopback, and the
  simulator's screen evidence uses a synthetic pair.
- **No ARM build was made in this environment** (no toolchain here): the host build, the unit tests, the emulator's
  instruction counts and the simulator are what F2 was verified with; the CI's release workflow builds the ARM
  firmware (`cmake --preset fw`).
- Going back to the stock firmware loses the bank (the calibration and the 50 captures), as it loses the effect
  library.

## Verification

- `tests/test_capture_math.c` (host): the Welch PSD against `numpy.fft.rfft` (1e-3 per bin, 1e-6 of the peak at
  the noise floor); the cross-spectrum's coherence (the same signal on both sides 1.000, an 8-sample delay still
  1.000, two independent noises under 0.5); the minimum-phase FIR against `scipy.signal.minimum_phase` (1e-3 in
  time, 0.1 dB across the bins, 1 degree of phase, and its own Hilbert relation), and the sweep and deconvolution
  against a synthetic system (`tools/check_tonecap.py --psd --minphase --ir --eq`).
- `tests/test_capture_flow.c`: a synthetic loopback (0.5 at 12 samples) is recovered with its direct sound at 12
  samples and its gain; a clipped return fails the take and is marked clipped; a take shorter than the sweep is
  refused; cancel returns to idle with no result; the ready IR lands in a User IR slot within one LSB of the
  windowed, normalised result (peak 0.95, direct sound at tap 8) under its name; a silent result writes no slot;
  the same take in a Clone slot as an IR2K record: 2048 taps within one LSB, the header's magic, rate and lag,
  a good CRC, the original's two IR-length words zero, the slot's name, and a silent or cancelled take writing
  nothing (`tests/test_capture_flow.c`);
  the calibration is saved in the bank, read back, decoded, and makes a corrected loopback flat within 0.5 dB in
  third octaves and a unit impulse, while the uncorrected take is the calibration's own curve; a recorded loop
  (even stopped) refuses the capture and a take keeps the looper from starting. The Stomp / Amp take end to end: a
  synthetic amp (a short FIR and a mild `tanh`) is the source and the return is the same performance through a
  shelf, and the clone is the shelf to 0.142 dB RMS over the third-octave bands, with the take at the documented
  124-sample lag (coherence 0.976) and at 400 (0.778); two performances fail the gate (0.175); a silent source
  fails; the calibration divides the return's tilt out (0.143 dB RMS against 3.880 dB RMS with it off); and the
  113-point curve the page draws has the same slope as the 512 taps. The Guitar take end to end: two synthetic
  instruments (two short FIRs) over the same excitation are played as two noisy performances through the input
  hook; the 512-tap clone is their ratio to **0.07 dB RMS** over the third-octave bands (the brief's 1.5 dB), the
  level trim is the two instruments' power ratio (4.6 dB) and the 113-point curve is the same ratio at 1 kHz; the
  two-take state machine (the second take only from the pause, a cancel in the pause or the take returning to
  idle, no result outside CAP_READY) and the gates (a target or a source take that changes at its half boundary at
  6.8 dB, a take shorter than its half, a silent one) are covered; the FX return is ignored in this mode.
- `tests/test_tonecap.c`: the record against the direct convolution in double, a damaged record refused, the
  engine chosen per item, the five Clone knobs (MIX, LEVEL, the three bands), their ramps and `poll`.
- `tests/test_tonecap_wizard.c`: the temporary chain (SEND at the head and the source after it, on a preset that
  was not empty; the source is the chosen item; the SEND is not a source), the apply (the Clone item of the saved
  slot right after the source, the SEND gone, the measured knobs on the source, **Gain 100**, the header's level trim
  on Volume — 0 dB at 50, ±6 dB at 37.5 / 75 inside a knob unit — and the tone bands at 50), the refusal on a full
  chain with the preset untouched, `tonecap_free_preset`, and a capture deleted: the preset keeps its block of the
  slot, which resolves as missing and has no data (the signal passes), and the delete outlives the start-up scan.
- `tests/test_tcap_store.c`: the bank's slots and names, a deleted slot (gone from the read, from the data offset and
  from the bank after the scan again), a tap/version/magic damaged record read as absent, and the calibration record.
  `tests/test_editor.c` covers protocol 27: the list, a read, a write, a write
  cut short (-12), a damaged record (-12), a slot out of range (-10), the flash's refusal (-11) and the chain
  rebuilt after a write; the delete (slot 7 empty in the read, the list and the catalog, the chain rebuilt, still
  empty after `tcap_open`, a capture written there again), a slot past 50 (-10) and a flash that refuses the record
  the delete leaves (-11, the capture kept), with `host_flash_fail_programs` as the fault. Studio:
  `studio/tests/test_tcap.py` has the delete over the fake wire (one 4-byte word asked, an 8-byte answer, the slot
  gone, a slot past the bank refused here, the pedal's -11 and a truncated answer refused).
- The screens in the simulator (`waveod-sim`): the four modes (the Guitar card active), the Guitar's level page
  with the live input, its two takes with the guide and their progress, the pause between them, the guitar
  result (trim, boost/cut, stability), its save page, the apply page and the applied chain with the clone at the
  head, and the "not steady" refusal; the source list, the Monitor's A/B,
  both level pages, the take with Stop, the correction curve with its trim/boost/cut/match, the save page and its
  overwrite confirmation, the delete and the warning it asks with, the apply page and the new preset, the Amp's
  wiring page, the unsaved-edits warning and the looper refusal.
- The block's cost: the emulator's instruction count (above) and the pedal's bench, whose procedure is in
  [bench.md](bench.md#the-tone-capture-block).
- On the pedal: the route in [verification.md](verification.md) — a SEND → RETURN loopback measured with the
  calibration in place comes out flat; a real drive pedal and a real amp through its FX loop when there is one;
  cancel restores the sound and writes nothing; the CPU profile of the worst-case preset.
