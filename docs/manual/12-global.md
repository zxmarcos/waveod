# 12. Global settings

Global settings are the same for every preset: the input and outputs, USB audio, the expression pedals, MIDI, the
display and so on. This chapter covers the settings screen, the output EQ on the pedal's output, and the latency
test.

## The settings

![The settings, page 1, with USB audio selected](images/12_global.png)

Press **GLOBAL** (or tap `Settings` on the [menu screen](01-getting-around.md#the-menu-screen)). The settings are
sorted into twelve groups, shown as cards, six on each page: `Page 1` and `Page 2` at the right of the top bar say
which page you are on. Each card shows the group's name and, under it, what it is set to. The white ring marks the
selected group.

The selected group's settings are on the [knob cards](01-getting-around.md#the-knob-cards) at the bottom, three at a
time, one on each of **Knobs 1, 2, 3**. The line under the title says what pushing the **MENU knob** does there:

- `Display · 1 of 3 · push MENU for more`: the group has more than three settings; push the **MENU knob** for the
  next three.
- `Output EQ · push MENU to open`: the group opens a screen of its own (the pedal calibration, the output EQ, the
  actions of every preset, the latency test, `About`).
- `1 of 2 · MENU: more · hold or tap: open`: the group has both (`Tuner`, `Input and output`). Push the **MENU knob** for its
  next settings; hold it, or tap the group again, to open its screen (the tuner; for `Input and output`, the volumes).
- `The same for every preset · saved when you leave`: all of the group's settings are on the cards.

A grey knob card only shows a value: the knob under it does nothing, and a tap on it opens what it shows (a pedal's
calibration, the actions of every preset, the latency test).

Changes are heard at once. The pedal stores them when you leave the settings; if that fails it says
`Could not save the settings`.

![The settings, page 2, with Display selected](images/12_global_page2.png)

| Control | What it does |
|---|---|
| **MENU knob**: turn | Select a group. The page follows. |
| **MENU knob**: push | Open what the group opens, or show its next three settings (on `Tuner` and `Input and output`, which have both: its next settings). |
| **MENU knob**: hold | Open what the group opens (the tuner, the volumes). |
| **Knobs 1, 2, 3** | Change the setting on the card above each. |
| **EXIT**, **GLOBAL** or **‹** | Back to the screen you came from. |
| **EFX** | The chain. |
| Tap a group | Select it. Tap it again: the same as pushing the **MENU knob** (on `Tuner`: open the tuner). |
| Swipe the groups sideways, or tap `Page 1` / `Page 2` | The other page. |
| Tap a knob card | Step the setting to its next value (a setting with a range goes one step up). A grey card: open what it shows. |
| Drag a knob card sideways | Change the setting: to the right raises it, to the left lowers it. |
| **CTRL** | Nothing. |
| Other buttons, footswitches | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen)). |

The groups, page 1: `Input and output`, `Tuner`, `USB audio`, `Expression pedals`, `Output EQ`, `Pedal 2 jack`.
Page 2: `MIDI`, `Presets`, `Controls`, `Display`, `Latency`, `About`.

### `Input and output`

| Setting | What it does |
|---|---|
| `Input` | `Acoustic`, `Guitar` (as the pedal comes) or `Line`: sets the input for what you plug into it (an acoustic guitar, an electric guitar, or a line-level source such as a keyboard). |
| `Input level` | The input level before the effects, −20 to +20 dB (`0 dB` as the pedal comes). |
| `Cab sound on` | Which outputs get the Cab and IR blocks: `Left and right` (as the pedal comes), `Left only`, `Right only` or `Neither`. The other output gets the same sound without them, for example to feed a real guitar amp. See [the Cab block](../cab.md). |
| `Aux in level` | The volume of the AUX IN jack, 0 to 100 (`50` as the pedal comes). |
| `Volumes` | What the **MASTER** knob turns. Shown only: hold the **MENU knob**, tap it, or tap the group again, for the jacks' volumes ([below](#volumes)). |

#### Volumes

![The volumes, as the pedal comes](images/12_volumes.png)

Every jack's level in one place (also `Volumes` on the [menu screen](01-getting-around.md#the-menu-screen)): `Input`, `FX return` and `Aux in` on the top row, `Out L`, `Out R` and `FX send`
below. `Input` is the `Input level` above (−20 to +20 dB) and `Aux in` is `Aux in level` (0 to 100): the same
settings, changed from either place. `FX return` and the outputs have a volume of their own, 0 to 100: 100 is the
jack as it comes (as the pedal comes), 50 is −12 dB, 0 is silence. The line under the title says `Normal I/O` (the FX
loop jacks are the FX Loop block's) or `Expanded I/O` (a row of the chain starts or ends at the FX return, the FX send
or the aux in, [Rows with their own input and output](04-chain.md#rows-with-their-own-input-and-output)); a jack a row
uses is tagged `Row 2`. A row that plays the aux in takes the jack as it comes: `Aux in level` is only the aux in's
volume straight to the outputs.

At the right of the bar, `MASTER` and what it turns: `L = R` (as the pedal comes: both outputs at the knob's level,
grey, their volumes kept for `L + R`), `L + R` (both outputs, each also at its volume, tagged `× MASTER`: the knob
keeps the ratio between them), or `L`, `R` or `Send` alone. The output the knob turns alone shows the knob's level,
grey; the other two follow only their volume here. Changing it never makes an output jump: an output leaving the knob keeps
its level as its volume, and the knob turns nothing (in amber, the bar says `MASTER held at 65` and the line under the cards `Turn MASTER to 65 to take over.`) until
you turn it to the level of the output it takes. The pedal remembers this when it is switched off: it comes back at
the same level, still waiting for the knob.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Inputs, outputs, or what **MASTER** turns (the line under the cards lights up). |
| **MENU knob**: push | The next of them; on **MASTER**, its next output. |
| **Knobs 1, 2, 3** | The levels of the row ringed in white. On **MASTER**, knob 1 chooses what it turns. |
| Tap a card | Select its row. |
| Drag a card sideways | Its level. |
| Tap `L = R`, `L + R`, `L`, `R` or `Send` | What **MASTER** turns. |
| **EXIT**, **GLOBAL** or **‹** | Back to the settings. The levels are stored then. |

### `Tuner`

| Setting | What it does |
|---|---|
| `A4 reference` | The tuner's reference pitch, 430 to 450 Hz (`440 Hz` as the pedal comes). |
| `Sound while tuning` | `Muted` (as the pedal comes) silences the output while the tuner is open; `On` lets the sound through. |
| `Tuner view` | `Needle` (as the pedal comes) or `Strobe`: how the tuner shows the note. |
| `Six-string view` | `On` (as the pedal comes) or `Off`: with `Off` the tuner never shows the six strings at once and always reads one note, even when several strings ring ([Strummed: all six strings](09-tuner.md#strummed-all-six-strings)). It takes effect the next time the tuner opens. |

`Six-string view` is the group's fourth setting: push the **MENU knob** to see it. Tapping the group again opens the
tuner (see [Tuner](09-tuner.md#the-tuner)).

### `USB audio`

| Setting | What it does |
|---|---|
| `Channels` | `6 in · 4 out` (as the pedal comes) or `2 in · 2 out`: how many audio channels the computer sees. After a change the computer finds the pedal again. `2 in · 2 out` is audio only: there is no USB MIDI, so waveod Studio cannot connect. |
| `Recording level` | The level of recording channels 1 and 2 on the computer, −20 to +20 dB. |
| `Computer's sound` | The level of the computer's sound in the pedal's outputs, −20 to +20 dB. |
| `Recording 1 / 2` | Whether recording channels 1 and 2 get your dry guitar or the sound with the effects: `Dry / dry`, `Wet / dry`, `Dry / wet` or `Wet / wet` (as the pedal comes). |
| `Aux in recorded` | `On` (as the pedal comes) mixes the AUX IN jack into the recording too; `Off` leaves it out. |

### `Expression pedals`

| Setting | What it does |
|---|---|
| `Pedal 1`, `Pedal 2` | Each pedal's calibrated range (`0 – 200` as the pedal comes), with a bar that follows the pedal as you move it. Shown only: tap a card to calibrate that pedal. |

Pushing the **MENU knob** on this group opens the pedal calibration of pedal 1 (`Calibrate pedal 1`); tap `Pedal 2`
for the second pedal. [Calibrating the expression pedals](07-controls.md#calibrating-the-expression-pedals) explains
the calibration.

### `Output EQ`

| Setting | What it does |
|---|---|
| `Output EQ` | `On` or `Off` (as the pedal comes): the whole EQ on the pedal's output. |

Pushing the **MENU knob** on this group opens the output EQ ([below](#the-output-eq)).

### `Pedal 2 jack`

What is plugged into the EXP 2 jack, and what external footswitches plugged there do.

| Setting | What it does |
|---|---|
| `Pedal 2 jack` | `A pedal` (an expression pedal, as the pedal comes), `1 footswitch` or `2 footswitches`. Set for footswitches, the jack no longer moves what pedal 2 moves. |
| `Footswitch 1` | What the first external footswitch does when you let it go, when it has no action of its own on the footswitch map ([External footswitches](07-controls.md#external-footswitches)): `-` (nothing, as the pedal comes), `CTRL 1` to `CTRL 4` (what **A** to **D** do in Stomp mode), `Tap tempo`, `Looper`, `Drums`, `Rhythm −`, `Rhythm +`, `Tuner`, `Pedal side A/B` (pedal 1 to its other side), `Preset −`, `Preset +`, `Bank −`, `Bank +`, `Preset A` to `Preset D` (that letter in the bank playing), `Next mode`. |
| `Footswitch 2` | The same for the second footswitch (only with `2 footswitches`). |

### `MIDI`

| Setting | What it does |
|---|---|
| `MIDI in` | Where the pedal takes MIDI program and control changes from: `Jack only`, `USB only` or `Jack and USB` (as the pedal comes). The jack is the MIDI TRS jack. |
| `Jack channel`, `USB channel` | The MIDI channel each port listens on: `Omni` (every channel, as the pedal comes) or 1 to 16. |
| `Tempo from` | What can set the tempo while you play. `Internal`: tap tempo; the MIDI clock is ignored. `Jack clock` or `USB clock`: only the MIDI clock from that port; tap tempo does nothing. `External clock`: only the MIDI clock, from either port. `Internal and clock` (as the pedal comes): both. When tap tempo is not allowed, a tap shows `Tempo: external MIDI clock`. The tempo you give a preset on the chain is not affected. |
| `Send clock` | `Off` (as the pedal comes), `Jack`, `USB` or `Jack and USB`: sends MIDI clock at the current tempo. |

### `Presets`

| Setting | What it does |
|---|---|
| `Global tempo` | `Off` (as the pedal comes), or 40 to 300 BPM. While it is on, every preset uses this tempo instead of its own. |
| `Trails` | `Off`, `Up to 2 s`, `Up to 5 s`, `Up to 10 s` (as the pedal comes) or `Up to 20 s`: when you change presets, the delays and reverbs of the preset you left keep ringing for at most that long. It takes effect from the next preset change. See [Spillover](../spillover.md). |
| `Knobs in scenes` | `Auto` (as the pedal comes): a knob you turn while a scene is in play gets its own value in each scene. `Manual`: only the knobs set to a value per scene do. See [Knobs in scenes](06-scenes.md#knobs-in-scenes). |
| `Cab / IR engine` | `waveod` (as the pedal comes) or `Original`: the sound engine of the Cab and IR blocks. The preset reloads when you change it. See [the Cab block](../cab.md). |
| `Bank change` | `Wait` (as the pedal comes): **BANK −** and **BANK +** open the bank selection, and the preset playing goes on until you choose one with **A**–**D**. `Instant`: they load the preset with the same letter in the previous or next bank at once. See [The bank selection](02-playing-live.md#the-bank-selection). |
| `Auto cab` | `On` (as the pedal comes) or `Off`. With `On`, choosing an amp also puts the cabinet that goes with it in the `Cabinet` blocks after it. See [The cabinet follows the amp](04-chain.md#the-cabinet-follows-the-amp). |

### `Controls`

| Setting | What it does |
|---|---|
| `Actions of every preset` | How many actions work in every preset (`20` as the pedal comes; the group's card says `20 in every preset`). Shown only: tap it to see them. |

Pushing the **MENU knob** on this group opens the footswitch map with `Every preset` under its title: the actions of
every preset, which work wherever the preset has none of its own.
[Actions of every preset](07-controls.md#actions-of-every-preset) explains them.

### `Display`

| Setting | What it does |
|---|---|
| `Brightness` | The screen's brightness, 10 to 100 % in steps of 10 (`60%` as the pedal comes). |
| `Screen turns off` | `Never` (as the pedal comes), or `After 1 min`, 5, 10, 30 or 60 minutes: when no control has been touched for that long, the screen goes dark. The next control lights it again; moving **MASTER** or an expression pedal does too. See [When the screen goes dark](01-getting-around.md#when-the-screen-goes-dark). |
| `Language` | `English`, `Português`, `Español`, `Deutsch` or `Italiano`: the language of the screens. They change at once. |
| `Theme` | The colours of the screens: `Dark` (as the pedal comes), `Midnight` (a blue-black ground with blue for what is active), `Carbon` (black and white, the only colours the blocks' own) or `Light` (white cards on a light ground). They change at once. |
| `Touch mark` | `On` shows a mark where your finger touches, to check the touch screen. `Off` as the pedal comes. |
| `Scenes screen` | How the Scenes home screen looks: `Cards` (as the pedal comes), `Chain` (a small map of the chain above the four scenes, each block lit while it is on) or `Chain + bank` (the same, with **BANK −** and **BANK +** over scenes 3 and 4). See [The chain views](02-playing-live.md#the-chain-views). |
| `Stomp screen` | How the Stomp home screen looks: `Cards` (as the pedal comes), `Cards + badges` (the same under the chain's blocks on one line) or `Chain` (the chain drawn as on the chain screen, with the pairs' line, above **A**, **B** and **C** / **D** with **BANK −** and **BANK +** over them). See [The Stomp screen's views](02-playing-live.md#the-stomp-screens-views). |
| `Start-up animation` | `On` (as the pedal comes) plays the logo's animation when the pedal is switched on, about 3 seconds; any control skips it. `Off` shows the home screen at once, with the footswitches and the other controls working from the first moment. The sound is there from the start either way. It takes effect the next time the pedal is switched on. |

### `Latency`

| Setting | What it does |
|---|---|
| `Last test` | The last result of the latency test (`3.27 ms`), or `Not measured`. Shown only: tap it to open the test. |

Pushing the **MENU knob** on this group opens the latency test ([below](#the-latency-test)).

### `About`

![About this pedal](images/12_global_about.png)

The card shows the firmware version (`Version v0.4.1`), or the processor's clock and temperature while it runs
faster. Push the **MENU knob** on it, or tap it again, for the page `About this pedal`: a list of rows, each with its
value at the right. A row with **›** after its value does something when you push the **MENU knob**.

| Row | What it shows |
|---|---|
| `Version` | The firmware version. |
| `Processor` | The processor's temperature, the highest since the pedal started (`max 61 °C`), and its clock (`600 MHz`). The temperature turns red from 85 °C. |
| `Faster processor` | `Off` (600 MHz, as the pedal comes), `696 MHz`, `720 MHz`, or the experimental `792 MHz` and `816 MHz`. See [The faster processor](#the-faster-processor). |
| `Startup protection` | Whether the part of the pedal that installs firmware updates is protected from being overwritten: `On` (in green), `Off`, `Failed` (in red) or `Not supported`. Shown only. |
| `Diagnostics` | `Show` puts a panel of technical details over the screen, for troubleshooting; `Hide`, **EXIT** or **GLOBAL** takes it away. |
| `CPU · RAM · flash` | The clocks of the processor, the memory and the flash, in MHz, as the pedal measures them. Shown only. |
| `Crash test` | Tests the pedal's protection against crashes. Choose `Fault`, `Hang` or `Hang, no IRQ` with a knob, then push the **MENU knob**: the pedal crashes on purpose, restarts and tells you what happened (`Pedal restarted`). Your settings are stored first, but unsaved changes to the preset are lost. With `Choose` it does nothing. |

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the white ring to a row. |
| **MENU knob**: push | On `Faster processor`: one step faster. On `Diagnostics`: show or hide the panel. On `Crash test`: run the test chosen. |
| **Knobs 1, 2, 3** | Change the value of the row with the white ring (`Faster processor`, `Diagnostics`, `Crash test`). |
| Tap a row | Move the white ring there and do what pushing the **MENU knob** does. |
| Drag up or down | Scroll the list. |
| Drag a row sideways | Change its value. |
| **EXIT**, **GLOBAL** or **‹** | Back to the groups. While the diagnostics are shown: hide them first. |
| **EFX** | The chain (nothing while the diagnostics are shown). |
| **CTRL** | Nothing. |
| Other buttons, footswitches | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen)). |

### The faster processor

Settings › `About` › `Faster processor` sets the processor's speed. The pedal's original firmware runs it at
600 MHz; a faster clock gives every effect more room in the same proportion: about 20 % more at 720 MHz, 36 % more
at 816 MHz. A preset that is `Too much for the processor` at 600 MHz (the pedal turns its blocks off) can play at a
faster clock. The clock changes at once, without a restart, and the pedal keeps it when you turn it off.

Every clock above 600 MHz is past what the chip's maker rates it for, and needs a higher core voltage: the chip runs
hotter and may not last as long. 792 and 816 MHz are experimental. So the first step up from `Off` asks first:

![The faster processor's warning, over the keyboard where TURBO is typed](images/12_global_turbo.png)

1. A message in a box, `TURBO`, says what the faster clock does. Tap `OK` or press any button.
2. The name keyboard ([The name keyboard](03-saving.md#the-name-keyboard)) shows, titled `Type TURBO`, with the
   clock you chose under it (`Turns on 696 MHz`). Type `TURBO` (capitals or not) and tap `Done`, or press **SAVE**.
   The settings come back at `About this pedal`, with the new clock.
3. Another word is not taken: the counter at the right reads `Type TURBO` and the keyboard stays. **EXIT** leaves
   the processor at 600 MHz.

Moving between the faster clocks, or back to `Off`, asks nothing.

The pedal goes back to 600 MHz by itself, and tells you why in a message in a box:

- **Too hot.** When `Processor` stays at 85 °C or above for 3 seconds with a faster clock, the pedal drops to
  600 MHz and shows `CPU too hot`. Turn the faster clock on again once it has cooled down.
- **Very hot.** At 95 °C the chip's own protection restarts the pedal, whatever the clock. It comes back at 600 MHz
  and says the processor overheated. This protection comes on once the chip has been below 80 °C.
- **After a crash.** A crash with a faster clock, or a restart by the chip's watchdog, brings the pedal back at
  600 MHz (`Overclock off`).
- **On request.** Hold **EXIT** while you power the pedal on: it starts at 600 MHz, in `Safe mode`, without loading
  the power-up preset.

#### How to turn on the faster processor

1. Press **GLOBAL**, turn the **MENU knob** to `About` and push it.
2. Turn the **MENU knob** to `Faster processor` and turn **Knob 1** one step to the right (`696 MHz`).
3. Read the message and tap `OK`.
4. Type `TURBO` and tap `Done`.
5. Watch `Processor` for the temperature the first times you play at the new clock.

## The output EQ

![The output EQ, band 2 raised, with the spectrum of a test tone](images/12_eq.png)

An EQ on the pedal's output, after the effects, for every preset: use it to suit the pedal to a room, a PA or
headphones without touching your presets. Open it with `Output EQ` on the menu screen, or Settings › `Output EQ`
and push the **MENU knob**.

It has nine stages: `Low cut`, `Low shelf`, `Band 1` to `Band 4`, `High shelf`, `High cut`, and `Level`. The graph
shows the EQ's curve from 20 Hz to 20 kHz (±18 dB), amber while the EQ is on, with a round handle for each of the
first eight stages at its frequency and gain: `LC`, `LS`, `1` to `4`, `HS`, `HC`. A stage that is on has a dark
handle; one that is off a faint one; the selected stage has the white ring, and is amber while it is heard. `Level`
is the pill at the top right of the graph (`Level 50`).

The line under the title says whether the selected stage is on (`Band 2 is on`, `Band 2 is off`); for `Level` it
says `Level after the EQ`. The knob cards are the selected stage's values, grey while the stage or the whole EQ is
off:

| Card | What it sets |
|---|---|
| `Frequency` (**Knob 1**) | 20 Hz to 20 kHz. Turn fast for big steps. On `Low cut` and `High cut` the end of the range reads `Off`: the cut does nothing there. |
| `Width` (**Knob 2**) | How wide the stage is (its Q), 0.10 to 10.00. |
| `Gain` (**Knob 3**) | −20 to +20 dB. The cuts have none. |
| `Level` (**Knob 1**, on the `Level` stage) | The level after the EQ, 0 to 100. 50 leaves it as it is. |

At the right of the top bar:

- `Hold to flatten`: hold it to flatten the EQ: every gain to 0 dB, both cuts off and the level to 50 (the
  frequencies, the widths and which stages are on stay). A message says `EQ flat · Undo puts it back`, and the pill
  reads `Undo`: tap it to get your EQ back. Any change to a stage, or leaving the screen, makes the flat EQ final.
  A tap on `Hold to flatten` only shows `Hold to flatten the EQ`.
- `Spectrum`: behind the curve, a picture of what you are playing: the line is the sound going into the EQ, the
  filled area the sound coming out. It is on when the pedal starts.
- `EQ on` / `EQ off`: the whole EQ.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Select a stage; after `Level`, the profile chip. |
| **MENU knob**: push | Turn the selected stage on or off (not `Level`); on the chip, open the profiles. |
| **Knobs 1, 2, 3** | Change the value on the card above each. |
| **EFX** | The whole EQ on or off (`EQ on` / `EQ off`). |
| **CTRL** | `Spectrum` on or off. |
| **EXIT**, **GLOBAL** or **‹** | Back. |
| Tap a handle, or `Level 50` | Select that stage. |
| Hold a handle | Turn that stage on or off. |
| Drag a handle | Sideways: the frequency; up or down: the gain. A stage that is off turns on. Drag the low or high cut to the edge of the graph to turn it off. |
| Hold `Hold to flatten` | Flatten the EQ. |
| Tap `Undo` | Put the EQ back as it was before it was flattened. |
| Tap `Spectrum`, `EQ on` / `EQ off` | The same as **CTRL** and **EFX**. |
| Drag a knob card sideways | Change its value. |
| Other buttons, footswitches | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen)). |

The pedal stores the EQ when you leave the screen; if that fails it says `Could not save the EQ`.

### Profiles and outputs

![The output EQ's profiles](images/12_eq_profiles.png)

The EQ has ten profiles, each a whole EQ with a name (`EQ 1` to `EQ 10` as the pedal comes): one for the PA, one
for headphones, one for a room. The chip at the top left of the graph says which one plays (`1 · EQ 1`), and the
outputs when they are not `L + R`. Tap it, push **SAVE**, or turn the **MENU knob** past `Level` onto it (it rings
white) and push it, to open the profiles:

| On the sheet | What it does |
|---|---|
| A profile | Play it. The change glides, so it can be done while playing. |
| `Outputs`: `L`, `R`, `Send` | The outputs the EQ is on: `L + R` as the pedal comes, at least one. EQ on `Send` is only recommended when the Send is used as an output; as an FX loop's send it would change what goes into the loop, and the sheet says so. |
| `Rename` | Name the profile playing (12 characters). |
| `Copy to...` | Then tap a profile: it gets the EQ playing. |
| **MENU knob**, **EXIT** or **SAVE** | Move between the profiles; close the sheet. |

The footswitch and MIDI functions `EQ profile 1` to `EQ profile 10`, `EQ profile +` and `EQ profile −`
([Controls](07-controls.md)) switch profile from the floor; the pedal shows `EQ 2 · PA` for a moment.


## The latency test

![The latency test, after a test with a cable](images/12_latency.png)

Latency is the short time the sound takes to go through the pedal, from the input to the output. This screen,
`Latency test`, measures it. Open it with Settings › `Latency` and push the **MENU knob**, or from the menu's
[`Utilities`](01-getting-around.md#utilities).

Choose a test on the top row:

- `Out L » input` or `Out R » input`: with a cable from that output to the INPUT jack, it measures the whole pedal,
  without the effects.
- `Send » return`: the same through the FX loop jacks, with a cable from FX SEND to FX RETURN.
- `Out L » aux in`: the same from output L to the AUX IN jack. Settings › `Input and output` › `Aux in level` does not
  change the result.
- `Preset only`: what the preset playing adds on top. No cable: the test signal goes through the preset, and the
  outputs are muted. With delays or reverbs in the preset, the first strong sound counts.

The line under the row says what to plug in. `Measure` starts the test. The cable tests play a short sweep out of
the output (you hear it as a click) and look for it at the input; they start quiet and get louder if nothing comes
back (`Signal level -30 dBFS`). Eight runs are made; the dashes under the button fill as they are done. While it
runs the screen shows `Measuring...` and the button reads `Cancel`.

The result shows in large figures (`3.27 ms`) with, beside them, the same in samples (`144.0 samples at 44.1 kHz`),
the runs' range (`8 runs, all the same`, or `8 runs from 143.0 to 144.0`) and, with a cable, the test level and how
well the runs matched (`-30 dBFS · match 100%`). The bar at the bottom shows, with a cable, the two parts: the
pedal's audio buffers (`Buffers 124 · 2.81 ms`, the same for every test) and the converters
(`Converters 20.0 · 0.45 ms`); with `Preset only`, how much the preset adds (`The preset adds 0.10 ms`).

Other results:

- `· unstable` after the samples, the figures in red: the runs did not agree. Try again.
- `No signal`: with a cable, `Nothing came back, not even at -10 dBFS: check the cable`; with `Preset only`,
  `The preset let nothing through (gate? volume?)`.
- `Clipped`: the input was overloaded even at the lowest level: `Use the line input (Settings » Input and output)`
  (not shown for the aux in, which has no input type).
- `Canceled`: you stopped the test.

| Control | What it does |
|---|---|
| **MENU knob**: turn, **Knobs 1, 2, 3** | Choose the test (not while one runs). |
| **MENU knob**: push | `Measure`; `Cancel` while a test runs. |
| Tap a test | Choose it (not while one runs). |
| Tap `Measure` / `Cancel` | Start or stop the test. |
| **EXIT**, **GLOBAL** or **‹** | Back to the settings. A test that is running stops. |
| **EFX**, **CTRL** | Nothing. |
| Other buttons, footswitches | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen)). Leaving the screen stops a test that is running. |

A test started from waveod Studio on the computer shows here too.

### How to measure the pedal's latency

1. Turn off your amp and take off your headphones: the test makes a click.
2. Connect a cable from output L to the INPUT jack.
3. Press **GLOBAL**, turn the **MENU knob** to `Latency` (page 2) and push it.
4. Choose `Out L » input` and push the **MENU knob** to start.
5. Wait for the eight runs, then read the result.

If it says `Clipped`, set Settings › `Input and output` › `Input` to `Line` and try again (set it back afterwards).

While the cable is plugged in, the pedal's output goes back into its own input. The test mutes the preset while it
runs, but before and after it the preset can feed back and howl: keep **MASTER** down. With the cable in AUX IN this
happens when `Aux in level` is up or when a row of the preset starts at the aux in.

### How to measure what a preset adds

1. Load the preset.
2. Open the latency test, choose `Preset only` and push the **MENU knob**. No cable is needed.
3. The result is the time the preset adds to the pedal's own latency.
