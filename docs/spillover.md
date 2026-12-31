# Spillover

When the preset changes, the delays and reverbs of the preset that was playing ring out over the next one,
like a real pedalboard. The original firmware cuts the sound at every change: it empties the module pools,
loads the new preset and fades back in.

GLOBAL › SPILLOVER sets how long a tail may ring: OFF (the original's behaviour), up to 2, 5, 10
(factory) or 20 s. The setting is in waveod's settings record (the byte after CAB / IR ENGINE; 0 in older
records means the factory value).

## How it works

**Two presets in memory.** The effect modules live in four pools at the original's addresses
(`engine/pools.h`). waveod fills each pool from both ends: a preset is loaded into one side while the other keeps
the previous one, its modules intact and still running. The next change loads into the side of the tail before
it. Every pair of the 240 factory presets fits side by side: the largest uses 42 KB of the 128 KB code pool, 14 of
128 KB of constants, 67 of 272 KB of state and 3.3 of 6.8 MB of buffers (`tests/test_spill.c`). When the new
preset does not fit beside the tail, the tail is cut and the preset gets the pools, except for the delays and reverbs
the two have in common ([below](#the-same-delays-and-reverbs-in-both-presets)).

**The handover** (`engine_spill`, `engine/audio_engine.c`). `rig_load` makes a copy of the running chain
(`chain_tail`, `engine/chain_tail.c`): the same loaded modules, with their knobs and on/off states. At the next audio block
the interrupt runs that copy instead of the chain, so the module state carries on without a break; the
main loop then loads the new preset into the other side (`chain_build_side`) and resumes it, fading in over
four blocks as before.

**What keeps running.** The guitar leaves the old preset over 4 blocks (6 ms). The whole old chain keeps running
until the slots before its delays and reverbs are silent, because an amp, its cab and EQ still give out sound for
100-300 ms after the guitar stops. "Silent" means their output stays under -100 dB of full scale for 4 blocks;
the limit is 300 ms, for a block with a noise of its own. From then on, while the new preset plays, only the
tail's slots run: a delay or reverb that is on, and every slot after it on its path. With parallel lanes, a
lane counts from its split, and the slots after the merge count when either lane had one. Their input is
silence and their output is at the old preset's volume and pan, added after the new preset's level, so it goes
through the global EQ, the outputs' filters and MASTER like the rest. A tail's FX send goes nowhere and its FX return is
silent. A row of the old preset that plays the FX return or the AUX IN (lanes, [architecture.md](architecture.md))
loses that input over the same 4 blocks as the guitar.

**When it ends:**

- after the time set, with the last second faded out;
- after 2.5 s of silence (longer than the repeats of a delay);
- at the next preset change, faded out over 4 blocks (one level of spillover, like most pedalboards);
- at anything that suspends the engine (a chain edit, an effect library written from the PC), at the tuner's mute;
- when the processor has no room for it beside the new preset (below).

**Room for the new preset** (`engine_spill_fit`). Two presets at once can take longer than a block lasts, and a block
that takes over about 1.3 ms reaches the output late: a click. So the new preset is measured before it plays: three
blocks of silence through each of its slots, from the main loop, while the old preset still plays (the interrupt's time
is taken off; the first block, with cold caches, does not count). With what the old chain's slots take, against 1.05 ms:

- everything fits: as above;
- only the tail fits: the slots before the delays and reverbs fade out over 4 blocks (6 ms) and stop, then the new
  preset starts beside the tail;
- not even the tail fits: it fades out over 4 blocks, then the new preset starts, with the delays and reverbs the two
  have in common still ringing (next section).

A preset may take more once it plays than on silence. Then the same happens while both play: a block over 1.05 ms ends
the drain, and the tail goes if the blocks stay slow without it, faded over 4 blocks, or within the next block when they
are over 1.25 ms. The overload guard (1.25 ms, three blocks) does not count a block a tail ran in: it would switch
off the new preset, which may be light by itself (issue #35). From the block after the tail on it counts as always.

### The same delays and reverbs in both presets

Two presets built on the same heavy delay and reverb are the ones that fit side by side the least: the modules are
loaded and run twice. The tail was cut there, and rang on between presets with lighter ambiences.

Now, when the tail has to go, the new preset goes on with the old one's delays and reverbs instead of silent ones
(`chain_same_ambience`, `engine/chain_tail.c`): the same effect, on in both presets, matched in the
order of the path (the first delay goes on as the first). Their memory still holds what was ringing. Between the
tail's fade out and the new preset's fade in, 4 blocks each, the sound dips; the repeats and the reverb then go on,
through the new preset, with its knobs and its level.

The new preset is loaded again without copies of its own of these effects (`chain_build_over`): into the old preset's side
of the pools, right after them, over all the rest of it (`pools_keep`). So it fills one side like any other preset, and
the next change has the other. The delays and reverbs that are on load first in a side, so that little is lost between
them and the rest; not in a preset with a Clone loaded alone, which wants the code pool first. When the two presets did
not fit in memory and the new one does not fit this way either, it gets the whole pools and the tail is lost.

When both presets fit, nothing changes: the old tail rings at its own settings beside the new preset. With every delay
and reverb of the old preset in the new one, they count as fitting up to 0.95 ms instead of 1.05: so close to the limit,
a block that comes out slower than measured would cut the tail while both play, and it would be lost. Limits:

- an effect taken over has the new preset's knobs at once: a delay with another time in the new preset goes to it as
  when the knob is turned;
- a delay or reverb the new preset does not have, or has off, is still cut when it does not fit;
- so is a tail cut while the new preset already plays, and one that ran away.

Only `rig_load` spills; reloading the same preset after an edit (chain changes, CAB / IR ENGINE) does not.
The diagnostics panel counts the tails and the ones cut for CPU.

## Verification

- `tests/test_spill.c`:
  - the pools' two sides: alignment, no overlap, one side emptied with the other kept;
  - the slots a tail keeps in series, parallel and dual routing, with delays on and off;
  - a knob still moving ends at its target in the copy;
  - every pair of factory presets fits side by side;
  - preset 01B loads above 01A for real;
  - the delays and reverbs two presets have in common, taken over with their memory held through the next load.
- `tools/check_spill.py FW.bin` runs the whole firmware in the emulator with the stock modules. A tone plays into
  01A (Gate, Blues OD, Brit 50JP, its cab, EQ, Room on), then the guitar stops and B is pressed while the audio
  runs. It compares three runs, each against the tone's level:

  | after the change | no change (reference) | spillover | spillover - reference | spillover off |
  |---|---|---|---|---|
  | 0-30 ms | +1.5 dB | +1.5 | -240 dB | +1.5 |
  | 30-100 ms | -5.7 | -5.7 | -240 | -6.1 (cut) |
  | 100-300 ms | -24.0 | -24.0 | -116.5 | silence |
  | 300-800 ms | -45.4 | -45.4 | -139.4 | silence |
  | 0.8-1.8 s | -100.7 | -100.7 | -178.8 | silence |

  So the tail is the old preset ringing out as if nothing had changed: bit for bit while the whole old chain runs,
  and within -116 dB once only Room and Volume do. With a fixed 23 ms before that (the first version) the
  difference was -29 dB: the amp still sounded.
- Cost (instructions per audio block): 249 k for 01A playing; 275 k right after the handover (the old chain
  alone); 410 k during the drain with 01B running too; 206 k once only the tail and 01B run.
- `--keys B,C` (two quick changes): the first tail fades out in 6 ms from -51 dB without a step larger than the
  signal's own, and nothing faults. `--cpu 1100` (every block measured at 1.1 ms): the tail is cut and there is
  no overload.
- The setting: GLOBAL screen in the simulator and the emulator, and it is still there after a reboot.
- `tests/test_engine_io.c` (`test_spill_fit`, `test_spill_overload`): the real engine with slots that take a set time, and
  when a tail is left for the next preset to take over.
- On the pedal, a preset of 58 % DSP with 32 % in its delay and reverbs, loaded over itself 30 times: 11 overloads and
  53 late blocks at first; no overload but 62 late blocks with the guard leaving the tail's blocks out; none of either
  with the new preset measured first (slowest block 1.56 -> 0.85 ms). Lighter tails still ring.
- The same delays and reverbs, on the pedal (600 MHz): a synthetic guitar into the chain over USB, stopped 0.1 s before
  the change, and the chain's output recorded over USB. RMS against the level while playing, by the time since the guitar
  stopped; after a cut, what is left is the new preset's own noise:

  | both presets | not fitting in | | 0.2-0.4 s | 0.4-0.7 s | 0.7-1.2 s |
  |---|---|---|---|---|---|
  | drive, NAM, Delay, Reverb | time | cut (before) | -35.6 dB | -30.7 | -28.0 |
  | | | taken over | -3.4 | -7.3 | -13.0 |
  | drive, amp, cab, Delay, Reverb | time | cut (before) | -40.9 | -36.4 | -34.4 |
  | | | taken over | -4.3 | -8.3 | -14.0 |
  | amp, Delay, Delay, Reverb | memory | cut (before) | -58.7 | -50.1 | -44.3 |
  | | | taken over | -0.9 | -2.5 | -6.1 |
  | amp, Pure, Room to amp, Mag, Hall | (both fit) | before and now | -4.2 | -8.5 | -15.0 |

  The dip under -15 dB at the handover lasts 5 ms at most, and no step in the waveform is larger than those of the
  guitar before it. After each of 46 changes among seven presets the processor's load is that of before the change to the
  firmware, but for the pair that now takes over: no other tail is lost. 40 quick changes (0.12 to 0.45 s apart) switch no
  block off, and the slowest block takes 0.84 ms.
