# 1. Getting around

This chapter covers the pedal's controls, the parts of the screen, and how to move between screens. The other
chapters assume you know it, and use its words.

## The controls

| Control | What it is |
|---|---|
| **MENU knob** | The big knob. Turn it to move through what the screen lists; push it to open or choose. On some screens holding it down removes something. |
| **Knobs 1, 2, 3** | The three knobs under the screen, from left to right. Each turns the value on the card above it at the bottom of the screen. |
| **MASTER** | The output volume. It never changes a preset. |
| **EXIT** | Goes back one screen. Hold it to go straight to the home screen. |
| **EFX** | Opens the signal chain from most screens. On the chain and on a block's screen it turns the block on or off. |
| **CTRL** | On the home screens: what the footswitches, pedals, MIDI and knobs do. Elsewhere its job changes with the screen. |
| **SAVE** | Opens the save screen for the current preset. |
| **DRUM** | Opens the drum machine. |
| **GLOBAL** | Opens the settings. |
| **EXP** | Shows what expression pedal 1 moves. |
| Footswitches **A**, **B**, **C**, **D** | Load presets, switch blocks or call scenes, depending on the footswitch mode. |
| **BANK −**, **BANK +** | Step through the banks. Stepped on together they change the footswitch mode (as the pedal comes). |
| Expression pedal | The built-in pedal, pedal 1. Its toe switch flips it between side A and side B. |
| EXP 2 jack | A second expression pedal (pedal 2), or one or two extra footswitches (Settings › `Pedals` › `Pedal 2 jack`). |

The screen is a touch screen too. Almost everything can be done with either the knobs and buttons or a finger.

## The screen

![The home screen in Presets mode](images/01_home.png)

The screen above is the **home screen**: the screen of the footswitch mode, where you play. There is one for each of
the three modes (`Presets`, `Stomp` and `Scenes`; see [Choosing the footswitch mode](#choosing-the-footswitch-mode)),
and [Playing live](02-playing-live.md) explains them. Every screen has a **top bar** along the top; many have three
cards for the knobs along the bottom.

### The top bar

On the home screens, the chain and the tuner, the top bar holds from left to right:

1. **≡**: opens the menu screen ([below](#the-menu-screen)).
2. **The mode button**: the footswitch mode's icon and name (`Presets`, `Stomp` or `Scenes`). Tap it to choose what
   the footswitches do.
3. **The preset**: its number and name.
   - Tap it for the preset list ([Playing live](02-playing-live.md#the-preset-list)).
   - Swipe it to the left for the next preset, to the right for the previous one.
4. **Tempo and volume**: the preset's tempo in `BPM` and its volume (`Vol`). Tap them to change them: the chain
   screen opens with `Tempo and volume of this preset` under the blocks and the two values on the knob cards. They
   stay amber while it shows them; tap them again to go back to the block.
5. **The scene** (`C1` to `C4`): always on the chain, on the other screens only while the scenes are in play (never on
   the Scenes home screen, which shows the scenes itself). Tap it for the scene menu; swipe it sideways for the next
   or previous scene. See [The scene button](06-scenes.md#the-scene-button).
6. **The save button**: amber, with a dot, while the preset has changes you have not saved. Tap it to save (also on
   the tuner, where the **SAVE** button does nothing).

![The settings: ‹, the title and a second line](images/01_settings.png)

The other screens show **‹** and the screen's name instead, often with a second line under it that says what the
screen is about or what to do. **‹** does the same as **EXIT**. At the right end some screens have buttons of their
own: the footswitch map its three modes, the modulators the
numbers 1 to 4, the block's screen and the microphone screen the scene. Each chapter shows them.

### The meters

Along the bottom edge of the top bar, on every screen, a thin strip shows five meters:

- three level meters, as wide as each other: the input level (left), the preset's level (`PRESET`) and the output
  level. Green, then amber from -16 dB and red from -6 dB, with a mark at the last peak;
- how busy the processor is: grey, amber from 75 %, red from 90 %;
- in darker grey at the right end, how much of the effects' memory the preset uses. It changes only when the preset or
  its blocks change.

The input and output meters show peaks; the output is what reaches the jacks, after MASTER. `PRESET` shows how loud
the preset itself is: its average level (RMS, over 300 ms), with the preset's volume and its delay and reverb tails,
before the Output EQ, the looper, the drums, AUX IN and MASTER. MASTER does not move it, so two presets that read
about the same on `PRESET` sound about as loud, wherever MASTER is. It uses the output meter's dB scale as it would be
with MASTER at 100 %, but it is an average, not peaks: a guitar's peaks are often 10 dB or more above it, so a preset
can clip the output while `PRESET` is still green. For clipping, watch `OUT`.

The menu screen shows the same five with their names and numbers.

### The knob cards

Many screens end with three cards in a row along the bottom, one above each of **Knobs 1, 2, 3**: the name of a value,
the value, and a bar for where it is in its range. Turn the knob under a card to change its value, or drag the card
sideways with a finger (on every screen but the microphone screen, where only the knobs turn them). On the Presets
home screen they are the **home screen knobs**: three values the preset picks
([The home screen knobs](07-controls.md#the-home-screen-knobs) explains how to choose them). The knobs turn the same
three values on the Stomp and Scenes home screens, which do not show the cards.

### The white ring and amber

A **white ring** marks where the **MENU knob** is: turn the knob to move it, push the knob to open or choose what the
ring is on. On the chain the ring round a block takes the block's colour (grey while the block is off); round an
empty place, `IN`, a ◆ or the end of a row it stays white ([The chain](04-chain.md#the-chain-screen)). **Amber** marks
what is playing or in use: the preset loaded, the footswitch mode, the scene being edited.

### Messages

A short message sometimes appears in a grey pill above the knob cards, for example `Action removed` or `Stomp mode`.
It goes away by itself after a couple of seconds.

![A message: the footswitch mode changed while the chain is shown](images/01_toast.png)

A bigger message in a box in the middle of the screen stays until you tap the screen or press any button or
footswitch (that press does nothing else). The one to know is `Too much for the processor`: the effects needed more
processing than the pedal has, so every block was turned off. Turn some blocks back on, or use lighter effects.

### Sheets

Some choices come up in a **sheet**: a panel that slides up from the bottom over the darkened screen, with its title
at the top left and `Close` at the top right: `Cancel` on a sheet that asks a question or chooses where to copy a
scene, `Done` on the sheets of a footswitch's screen. The footswitch mode chooser
([below](#choosing-the-footswitch-mode)) is one.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the white ring. |
| **MENU knob**: push | Take what the ring is on. |
| Tap an option | Take it. |
| **EXIT**, `Close` (`Cancel`, `Done`), or tap above the sheet | Close it without changing anything. |
| **EFX** | Nothing (on a footswitch's screen it closes the sheet). |

### When the screen goes dark

With Settings › `Display` › `Screen turns off` set, the screen goes dark when no control has been touched for that
long. The next control lights it again. A footswitch also does what it always does, so the song goes on; a knob, a
button or a touch only lights the screen and changes nothing. Moving **MASTER** or an expression pedal lights it too,
and they go on doing their job. The message `Too much for the processor` ([above](#messages)) lights it as well.

### Rest, standby and stage lock

Settings, page 3, `Power` holds the pedal's timers. All are off as the pedal comes.

**Rest** (`Rest after`) turns off the footswitch LEDs as well as the screen, after its time with no control touched.
The sound is not touched. A footswitch wakes the pedal and does its job on the first press; a knob, a button or a
touch only wakes it; **MASTER**, an expression pedal or a preset loaded from the computer or over MIDI wake it too.

**Standby** (`Standby after`, or the `Standby` action on a footswitch) is for a break:

- The screen is off and, with `Standby light` on, all the footswitch LEDs breathe slowly in red.
- With `Standby sound` on `Mute` the pedal makes no sound at all, not even your dry guitar, and stops running the
  effects. With `Keep playing` it sounds as before.
- Any control wakes it and does nothing else, **footswitches too**, so you cannot change preset by accident. Press
  again to use it. An expression pedal wakes it only with a clear move (about a fifth of its travel), so that a
  noisy reading does not.
- The timer waits while the pedal is in use: the tuner or a measurement on screen, a loop recording or playing, the
  drums, USB audio open on the computer and, with `Playing keeps awake` on, the guitar being played. The `Standby`
  action goes into standby at once, whatever is going on.

**Stage lock** (`Stage lock`) is for the stage: the knobs, the buttons and the touch screen do nothing, so nothing is
changed by a bump. The footswitches, the expression pedals and **MASTER** work as always. Hold the **MENU knob** to
unlock. Switching the pedal off unlocks it too.

## Moving between screens

These work on almost every screen:

| Control | What it does |
|---|---|
| **EXIT** or **‹** | Back one screen. |
| Hold **EXIT** | The home screen of the footswitch mode. |
| Tap **≡** | The menu screen (on the home screens, the chain and the tuner). |
| **EFX** | The chain ([The chain](04-chain.md#the-chain-screen)). **EXIT** from there goes to the home screen. |
| **CTRL** on a home screen | The footswitch map: what the footswitches, pedals, MIDI and knobs do ([The footswitch map](07-controls.md#the-footswitch-map)). |
| **SAVE** | Save the preset ([The save screen](03-saving.md#the-save-screen)). |
| **GLOBAL** | The settings ([Global settings](12-global.md#the-settings)). **GLOBAL** again goes back. |
| **DRUM** | The drum machine ([Drum machine](11-drums.md#the-drum-machine)). |
| **EXP** | What expression pedal 1 moves, on the side in use ([Pedals and the toe switch](07-controls.md#pedals-and-the-toe-switch)). On a block's screen: what moves the knob you turned last. |
| Footswitches, expression pedals | Keep working as usual, so you can play while you edit. |

Going back, or going home, never changes what the footswitches do. Only the footswitch mode does.

The save screen, the name keyboard, the tuner and the looper use the buttons and footswitches for their own jobs:
there **SAVE**, **DRUM**, **GLOBAL** and **EXP** do not do the above, and the footswitches do what their chapters say.
A screen that waits for you to step on a footswitch (assigning one to a block or a knob, for example) takes the
footswitch you step on for that instead, and on the pedal calibration the pedals move nothing.
[What the buttons do on each screen](#what-the-buttons-do-on-each-screen) lists every difference.

## Using the touch screen

| Gesture | What it does |
|---|---|
| Tap | Opens or chooses what you touched. On a screen with a white ring, a tap often moves the ring there first, and a second tap opens it, as pushing the **MENU knob** would. |
| Hold a block | On the row of blocks at the top of the Presets home screen, of the Scenes one (as cards) and of a block's screen: a bar grows along the block's bottom, and when it is full (half a second) the block turns on or off. Lift your finger earlier to cancel. On the chain a short hold picks the block up instead, so you can drag it. |
| Hold something else | Its detail, or its other job: each chapter says where. |
| Drag | On a value or a knob card (not on the microphone screen): to the right raises it, to the left lowers it. On a list: scrolls it. |
| Swipe | On the preset in the top bar: the next or previous preset. On the scene button: the next or previous scene. |

Settings › `Display` › `Touch mark` shows a mark where your finger touches.

## The menu screen

![The menu screen](images/01_menu.png)

Tap **≡** in the top bar to see everything that is not a home screen; no button opens it. The right end of the top
bar shows the version of the firmware the pedal runs (`Firmware: v0.6.0`). The line under the bar shows the
input, preset and output levels (`IN`, `PRESET`, `OUT`, see [The meters](#the-meters)), the processor load (`DSP`,
in %) and the effects' memory the preset uses (`MEM`, in %: the fullest of the memory areas the blocks share; near
100 % a heavier block may not fit). Most cards show in a small line how what they open is now.

| Card | Opens | Chapter |
|---|---|---|
| `Chain` | The effect chain of the preset (its number of blocks) | [The chain](04-chain.md#the-chain-screen) |
| `Tuner` | The tuner (its reference pitch, `A = 440 Hz`) | [Tuner](09-tuner.md#the-tuner) |
| `Presets` | The preset list (the bank playing) | [Playing live](02-playing-live.md#the-preset-list) |
| `Controls` | The footswitch map: footswitches, pedals and MIDI | [Footswitches, pedals and MIDI](07-controls.md#the-footswitch-map) |
| `Output EQ` | The EQ on the pedal's output (`On` or `Off`) | [Global settings](12-global.md#the-output-eq) |
| `Settings` | The settings | [Global settings](12-global.md#the-settings) |
| `Volumes` | The level of every jack, and what **MASTER** turns | [Global settings](12-global.md#volumes) |
| `Utilities` | The looper, the drum machine, the capture and the latency test (`4 tools`) | [Below](#utilities) |

A screen opened here takes the menu's place: **EXIT** there goes back to the screen where you tapped **≡**. From
`Chain` and `Tuner` it goes to the home screen.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the white ring to a card. |
| **MENU knob**: push | Open it. |
| Tap a card | Open it. |
| **EXIT** or **‹** | Back. |
| **EFX**, **CTRL**, **Knobs 1, 2, 3** | Nothing. |
| Other buttons, footswitches | As on every screen ([What the buttons do on each screen](#what-the-buttons-do-on-each-screen)). |

### Utilities

![Utilities](images/01_utilities.png)

The tools that are not part of a preset, each with a word on how it is now:

| Card | Opens | Chapter |
|---|---|---|
| `Looper` | The looper (`Empty`, `Playing`...) | [Looper](10-looper.md#the-looper) |
| `Drums` | The drum machine (`Playing` or `Stopped`) | [Drum machine](11-drums.md#the-drum-machine) |
| `Capture` | The capture of an amp or a pedal (the `Clone` slots in use, `3 of 33 used`) | [Capture](13-capture.md#the-capture-screen) |
| `Latency test` | The latency test (its last result) | [Global settings](12-global.md#the-latency-test) |

The controls are the menu screen's. **EXIT** in a tool comes back here.

## Choosing the footswitch mode

![The footswitch mode chooser](images/01_mode_chooser.png)

The footswitches work in one of three modes:

- `Presets`: **A** to **D** load presets (`A–D load presets`).
- `Stomp`: **A** to **D** turn blocks on and off (`A–D switch blocks`).
- `Scenes`: **A** to **D** call the preset's four scenes (`A–D call scenes`).

Each mode has its own home screen. To change the mode:

- tap the mode button in the top bar: a sheet, `What A–D do`, shows the three modes, the one playing in amber with a
  check mark. Choosing one shows its home screen;
- step on **BANK −** and **BANK +** together (`Next mode`, as the pedal comes): `Presets`, then `Stomp`, then
  `Scenes`, then `Presets` again. On a home screen the new mode's home screen shows; on another screen you stay where
  you are and a message says the new mode (`Stomp mode`, for example);
- send a MIDI message: control change 31, or 29 for Presets and Stomp mode only
  ([Fixed MIDI messages](07-controls.md#fixed-midi-messages)).

The pedal starts in the mode you left it in. [Playing live](02-playing-live.md) explains the three.

The modes shown at the top of the footswitch map and of a footswitch's screen do not change the mode: they choose
which mode's footswitches you look at or edit there.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the white ring to a mode. |
| **MENU knob**: push | Choose it. |
| Tap a mode | Choose it. |
| **EXIT**, `Close`, or tap above the sheet | Close without changing. |
| **EFX** | Nothing. |
| Other buttons, footswitches | As on the screen under the sheet. |

## What the buttons do on each screen

Most buttons do the same thing everywhere; the next table says where they do not. The chapter of each screen has the
details.

| Control | On most screens | Where it differs |
|---|---|---|
| **MENU knob**: turn | Moves the white ring, or steps through what the screen lists. | Home screens: the previous or next preset. Microphone screen: the microphone type. Tuner, looper: nothing. |
| **MENU knob**: push | Opens or chooses what the ring is on. | Home screens: the chain. A block's screen: the next row of knobs (on a cabinet's or IR's microphone rows: the microphone screen). `Home screen knobs`: one step of knob 1. Microphone screen: the other microphone. Bank selection: the whole preset list. Preset list, while it asks to delete: delete. Save screen: save. Drums: start or stop. Output EQ: the selected stage on or off. Looper: erase the stopped loop. Tuner: leave. |
| **MENU knob**: hold | The same as a push. | Removes what the ring is on: a block on the chain, an action on a footswitch's screen and on the screens that set an action up, a modulator's knob or trigger. On a favorite: its actions. |
| **Knobs 1, 2, 3** | Turn the value on the card above each. | Preset list, bank selection: knob 1 steps a bank (while the preset list asks to delete: nothing). Save screen: knob 1 the place, knob 2 the bank. Name keyboard: knob 1 a row of keys. Assigning a footswitch to a block or a knob: knob 1 another block or knob. `Home screen knobs`: knob 1 the block, knob 2 its value. Latency test: any knob picks the route. A MIDI CC's screen: knob 1 the CC. Capture: knob 1 the slot, knob 2 `Listen to`, knob 3 `Device type`. Menu screen, `Utilities`, tuner, footswitch map, a footswitch's screen, the modulators' overview: nothing. |
| **EXIT** or **‹** | Back one screen. | A sheet: closes it. Preset list, while it asks to delete: keep the preset. Save screen: cancel. Name keyboard: back without changes. Settings, while the diagnostics are shown: hide them. Pedal calibration, during its steps: cancels them. A footswitch's screen while editing every preset: back to this preset's actions. Home screens: nothing. |
| Hold **EXIT** | The home screen. | The name keyboard of a preset's name: back to the save screen only. |
| **EFX** | The chain. | See the next table. |
| **CTRL** | Depends on the screen. | See the next table. |
| **SAVE** | The save screen. | Output EQ: its profiles. Save screen: save. Name keyboard: keep the name (as `Done`). Tuner, looper: nothing. |
| **DRUM** | The drum machine. | Drum machine: start or stop. Save screen, name keyboard, tuner, looper: nothing. |
| **GLOBAL** | The settings. | Settings, `Volumes`, output EQ, pedal calibration, latency test: back. Tuner: leave. Save screen, name keyboard, looper: nothing. |
| **EXP** | What expression pedal 1 moves. | A block's screen: what moves the knob turned last. Assigning a footswitch to a block or a knob: back. A footswitch's screen: nothing. Save screen, name keyboard, tuner, looper: nothing. |
| Footswitches | Play as the footswitch mode says. | Preset list, bank selection: choose a preset (while the preset list asks to delete one: nothing). Save screen: choose the place. Name keyboard: nothing. Tuner: **A**–**D** leave, **BANK −** and **BANK +** do nothing. Looper: its own controls. A screen waiting for a footswitch: the one you step on is taken (while it asks `Keep both` or `Replace`: nothing). |

### EFX and CTRL on each screen

| Screen | **EFX** | **CTRL** |
|---|---|---|
| Home screens (Presets, Stomp, Scenes) | The chain | The footswitch map |
| Menu screen, `Utilities` | Nothing | Nothing |
| The chain | The selected block on or off (nothing when no block is selected) | A block selected: assign a footswitch to it (`Step on a footswitch`). An empty place: the model list. |
| Levels | The selected block on or off (nothing on `MIX` and `OUT`) | Nothing |
| A block's screen | The block on or off | The model list (`Replace the effect`) |
| Model list | The chain (nothing while a favorite's actions are shown) | Nothing |
| Microphone screen | The microphone back to where the IR was captured | Nothing |
| Preset list | The chain (nothing while it asks to delete) | Delete the preset the ring is on, after a question ([Deleting a preset](03-saving.md#deleting-a-preset)). While it asks: keep it. |
| Bank selection | Nothing | Nothing |
| Save screen | `Swap` | The name keyboard |
| Name keyboard | Nothing | Nothing |
| Footswitch map | The chain | Back. Hold it: the other view (cards or list). |
| A footswitch's screen | The chain (a sheet: closes it) | Back (a sheet: closes it) |
| What an action does | The chain (nothing while a sheet is up) | Nothing |
| Assigning a footswitch to a block | The chain (nothing while it asks `Keep both` or `Replace`) | Back (the same) |
| Assigning a footswitch to a knob | `Different in each scene` on or off (nothing while it asks) | Nothing |
| `Home screen knobs` | The chain | Back |
| The modulators' overview | The white ring to the next card | Back |
| A modulator's screen | The next modulator | Back |
| Tuner | The chain | Nothing |
| Looper | The chain (the loop plays on) | Nothing |
| Drum machine | The chain (the drums play on) | Whether the drums follow the effects' tempo (`Follow the preset tempo`) |
| Settings | The chain (nothing while the diagnostics are shown) | Nothing |
| Output EQ | The whole EQ on or off | `Spectrum` on or off |
| Pedal calibration | Nothing | Nothing |
| Latency test | Nothing | Nothing |
| `Volumes` | Nothing | Nothing |
| Capture | Nothing | Nothing |
| The mode chooser, the scene menu (over any screen) | Nothing | As on the screen under them |

**EFX** reaches the chain as a home screen does: **EXIT** from there goes to the home screen, not back to the screen
you were on.
