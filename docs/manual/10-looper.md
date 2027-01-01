# 10. Looper

The looper records what you play and plays it back while you play over it. You can add layers (overdubs), take the
last one back, play the loop at half speed or backwards, and make it close on the beat.

## The looper

![The looper, empty](images/10_looper.png)

Open it with **C** and **D** together (as the pedal comes), with `Looper` in the menu's
[`Utilities`](01-getting-around.md#utilities), or with a footswitch or MIDI message set to `Looper` ([Functions](07-controls.md#functions)); MIDI control changes 59 to 67 and 75 to 77 work
it too ([Fixed MIDI messages](07-controls.md#fixed-midi-messages)). While it is open, the footswitches
work the looper. Leaving the screen does not stop the loop: it keeps playing. Its card in `Utilities` says how
it is (`Empty`, `Playing`...).

The top bar shows **‹**, `Looper`, and under it a reminder of what the buttons do:
`BANK −: reverse · BANK +: half speed · C + D leaves, the loop plays on`. Under the top bar, from the top:

- **The state**, in a word: `Empty`, `Recording` (red), `Playing` (green), `Overdubbing` (amber), `Stopped`,
  `Waiting for the guitar` or `Waiting for the beat` (amber). Beside it, the time: `No loop yet`, the seconds
  recorded while you record (`2.1 s`), then where the loop is and how long it is (`0.8 s of 2.1 s`).
- **Three switches** at the right of the same row: `Sync`, `Half speed` and `Reverse`. They turn amber when they are
  on.
- **The waveform** of the loop, in the colour of the state. The part already played in this pass is brighter, and a
  white line shows where you are. While the looper is empty it says what to do:
  `Step on A to record · up to 89 seconds`.
- **The knob cards**: `Record level`, `Records` (`Before FX` or `After FX`, [below](#before-or-after-the-effects))
  and `Playback` (the loop's level). At 100 / 100 the loop plays back as loud as you played it. `Records` is grey
  while there is a loop: it can only change while the looper is empty.
- **A card per footswitch**, with what it does now: **A** `Record`, `Play` or `Overdub` (red while you record, amber
  while you overdub), **B** `Stop` and `Hold: erase`, **C** `Undo` or `Redo` (grey while there is nothing to undo),
  **D** `Auto rec: off` or `Auto rec: on` (amber) and `Hold: sync`.

![The looper, playing a loop with an overdub](images/10_looper_playing.png)

| Control | What it does |
|---|---|
| **A** | `Record` when empty; `Play` while recording (the loop closes and plays); `Overdub` while playing; `Play` while overdubbing or stopped. With auto record on, recording and overdubs wait for the guitar ([below](#auto-record)). |
| **B** | Stop. It also cancels a start that waits for the beat or for the guitar. |
| Hold **B** | Erase the loop. |
| **C** | Undo the last overdub, when you let it go; step on it again to redo it. Not while overdubbing. |
| **D** | Turn auto record on or off, when you let it go. |
| Hold **D** | Turn `Sync` on or off (`Sync on: loops close on the beat`, `Sync off`). |
| **C** and **D** together | Leave the looper; the loop keeps playing. Nothing is undone, even if **C** goes down a moment first. |
| **BANK −** | Reverse on or off (`Reverse on`, `Reverse off`). |
| **BANK +** | Half speed on or off (`Half speed on`, `Half speed off`). |
| **Knob 1** | `Record level`, 0 to 100. |
| **Knob 2** | `Records`: `Before FX` or `After FX`. Only while the looper is empty; otherwise the message `Erase the loop to change where it records`. |
| **Knob 3** | `Playback` level, 0 to 100. |
| **MENU knob**: push | Erase the loop, when it is stopped. |
| **MENU knob**: turn, or tap `Samples` | Open the [samples](#samples-your-own-recordings). |
| **EXIT** or **‹** | Leave the looper; the loop keeps playing. |
| **EFX** | The chain ([The chain](04-chain.md#the-chain-screen)); the loop keeps playing. **EXIT** from there goes to the home screen. |
| Tap a footswitch card | The same as stepping on that footswitch. |
| Hold the **B** card | Erase the loop: a bar fills along the card, and the loop is erased when it is full. |
| Tap `Sync`, `Half speed` or `Reverse` | Turn it on or off. |
| Tap `Records` | Switch between `Before FX` and `After FX` (only while the looper is empty). |
| Drag `Record level` or `Playback` sideways | Change the level. |
| **CTRL**, **SAVE**, **DRUM**, **GLOBAL**, **EXP**, external footswitches | Nothing while the looper is open. Holding the **D** card does nothing either: tap `Sync` instead. |

The footswitch lights show the looper too: **A** and **B** are red while you record, green while the loop plays
(blinking when it is stopped), blue while you overdub, and blink red while the empty looper waits for the guitar or
the beat (a loop that waits to overdub or to play stays green). **D** is cyan while auto record is on, **BANK −**
magenta while `Reverse` is on and **BANK +** yellow while `Half speed` is on.

The levels, `Records` and `Sync` are kept when you leave the screen, and after the pedal restarts.

### Samples: your own recordings

![The samples sheet](images/10_looper_samples.png)

To work on a preset without playing all the time, open the samples: tap `Samples` at the top right of the waveform,
or turn the MENU knob. Turn it to move the cursor and push to pick, or tap a card. **EXIT** or `Close` shuts the
sheet, and so does any footswitch, which then does what it always does.

**With the looper empty**, a card (`Mine 1` to `Mine 3`) loads that recording and plays it, before the effects, so what
you change in the chain is what you hear.

**To keep a recording of yours**, record a loop with `Records` at `Before FX`, open the samples and pick one of the
`Mine` cards. A card that already holds one asks `Again to replace`: pick it a second time. A recording holds up to
4 seconds (two bars at 120 BPM, about one and a half at 90); of a longer loop the first 4 seconds are kept. A loop
recorded `After FX` cannot be kept. Saving takes a few seconds while the screen stands still; the loop keeps
playing. Recordings are stored slightly compressed and stay after the pedal restarts.

A sample replaces nothing: with a loop in the looper, erase it first (hold **B**). The three recordings sit at the
end of the effects' memory, so a much larger effect library in a later update could erase them.

### Before or after the effects

- `Before FX` records your guitar before the effects, and plays it back into the start of the chain. The loop goes
  through the effects, so changing the preset or a block changes how the loop sounds.
- `After FX` records the pedal's output, with all its effects, in stereo, and plays it back after them. Its loops can
  be half as long: the empty looper says `Step on A to record · up to 45 seconds` instead of 89.

Either way the drums are not recorded. When a recording reaches the longest a loop can be, the loop closes and plays.

### Auto record

With auto record on (**D**: the card reads `Auto rec: on`), stepping on **A** does not start recording at once: the
looper shows `Waiting for the guitar` (and, while empty, `Start playing: recording starts with the guitar`), and
starts when you begin to play. It works for overdubs too. To give up waiting, step on **B** (it also stops a loop
that is playing) or turn auto record off with **D**. Erasing the loop ends the wait too. Auto record is off every
time the pedal starts.

### Half speed and reverse

- **Half speed** (`Half speed`, **BANK +**) plays the loop an octave lower and twice as long; the time shows the
  length as you hear it.
- **Reverse** (`Reverse`, **BANK −**) plays the loop backwards from where it is.

Both work while you overdub, and both turn off when you erase the loop. On a loop closed with `Sync`, they switch on
the loop's next beat, so it stays in time.

### Sync

![A loop closed with Sync on: four beats](images/10_looper_sync.png)

With `Sync` on, a loop always lasts a whole number of beats: close it a little early and the recording goes on up to
the beat; close it a little late and the extra bit is cut. The time then also shows the length in beats
(`1.6 s of 2.0 s · 4 beats`).

The beat comes from the drum machine while it plays
([Following the effects' tempo](11-drums.md#following-the-effects-tempo)), otherwise from the effects' tempo
(the preset's `BPM`, or the global tempo, tap tempo or MIDI clock). While the drums play, recording an empty loop and
playing a stopped one start on the drums' next beat (the screen shows `Waiting for the beat`; **B** cancels it). If
you step on **A** a little after a beat (up to a quarter of a beat), the loop starts from that beat and keeps what you
played since.

### How to record a loop

1. Step on **C** and **D** together to open the looper.
2. Step on **A** and play.
3. Step on **A** at the end of the phrase: the loop closes and starts playing.
4. Step on **A** to add an overdub, and on **A** again when you are done.
5. Didn't like it? Step on **C** to take the last overdub back (and on **C** again to bring it back).
6. Step on **B** to stop. Hold **B** to erase the loop.

### How to loop in time with the drums

1. Press **DRUM**, choose a rhythm and push the **MENU knob** to start it, then press **EXIT**. (The **DRUM** button
   does nothing while the looper is open, so start the drums first.)
2. Open the looper and turn `Sync` on (tap it, or hold **D**).
3. Step on **A**. The looper waits for the next beat and starts recording.
4. Step on **A** near the end of the last bar. The loop closes on the nearest beat and plays in time with the drums.
