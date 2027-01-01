# 7. Footswitches, pedals and MIDI

Every footswitch, both expression pedals, the toe switch, the external footswitches and each MIDI control change can
have **actions**: turn a block on or off, move a knob, call a scene, run a function such as the tuner, send a MIDI
message, or start a modulator. This chapter shows where you see them and how you change them.

## How actions work

- **Press and hold.** A press is stepping on a footswitch and lifting your foot. A hold is keeping it down for 0.7 s.
  Each footswitch has its own `Press` actions and `Hold` actions, and any number of each: one press can switch three
  blocks at once.
- **Each footswitch mode has its own.** **A** does one thing in Presets mode, another in Stomp mode and another in
  Scenes mode ([Choosing the footswitch mode](01-getting-around.md#choosing-the-footswitch-mode)). The toe switch,
  the pedals, the external footswitches and MIDI do the same in every mode.
- **In this preset, or in every preset.** Most actions belong to the preset and are saved with it. Some belong to the
  pedal and work in every preset: loading presets in Presets mode, calling scenes in Scenes mode, changing banks, the
  tuner, the looper, the mode change, the toe switch. A preset plays those unless it has actions of its own for
  that press. [Actions of every preset](#actions-of-every-preset) explains them.

Changes to a preset's actions are like any edit: the save button turns amber, and they stay only if you save the
preset ([Saving and naming](03-saving.md)).

## The footswitch map

![The footswitch map in Stomp mode](images/07_map.png)

Press **CTRL** on a home screen, or tap `Controls` on the menu screen. The map shows the footswitches and pedals where
they sit on the pedal, each with what it does now. The second line of the top bar says `Tap a switch to edit it`.

At the top right, `Presets`, `Stomp` and `Scenes` choose which mode's footswitches you see. They do not change the
mode: the one playing has an amber icon. The map opens on the mode playing.

- **The top row**: `EXP 1` (pedal 1: its first action, and `and 2 more` when it has others), `EXP 2` (`Not used`
  when it has no actions), **BANK −** and **BANK +**.
- **The pairs**: `A + B`, `B + C` and `C + D`, what stepping on two footswitches together does. An empty pair is
  dashed.
- **A** to **D**: the same cards as on the Stomp home screen
  ([The Stomp home screen](02-playing-live.md#the-stomp-home-screen)): the name, whether
  the block is `On` or `Off` (the tempo for tap tempo), and at the bottom what holding the footswitch does
  (`Hold: Preset A`). A card whose actions are those of every preset has its name in grey and says `Every preset`. A
  card whose press is turned off in this preset says `Nothing` and `In this preset`.
- **The bottom strip**: `Preset key` (Presets mode only, see [Pairs and the preset key](#pairs-and-the-preset-key)),
  `MIDI` (the MIDI control changes that have actions), `Knobs` (what the home screen knobs turn, see
  [The home screen knobs](#the-home-screen-knobs)), `Modulators`
  ([Opening the modulators](08-modulators.md#opening-the-modulators)) and, at the right,
  **BANK −** and **BANK +** stepped on together (`Next mode` as the pedal comes; the strip shortens it to `Mode`).

When an action cannot work, because its block was removed or replaced, its effect is not installed or the knob is not
there, its card gets an amber ring and a warning sign, with the reason: `No block`, `Not installed`, `No parameter`
or `Not an ADSR`. The second line of the top bar says it too. On **A** to **D** a `Choose` button opens the action so
you can give it another target.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the white ring over the cards and the chips. |
| **MENU knob**: push | Open the footswitch's screen. On `MIDI`: the first control change that has actions (or CC 1). On `Knobs`: the home screen knobs. On `Modulators`: the modulators. |
| Tap a card or a chip | The same as pushing the **MENU knob** on it. |
| Tap `Choose` | Open the action that cannot work ([What an action does](#what-an-action-does)). |
| Tap `Presets`, `Stomp` or `Scenes` | Show that mode's footswitches. |
| Tap the view button (top right) | The list view ([below](#the-list-view)). |
| Hold **CTRL** | The list view. The pedal remembers the view you chose. |
| **CTRL** (press and let go), **EXIT** or **‹** | Back. |
| **EFX** | The chain ([The chain](04-chain.md)). |
| **EXP** | Expression pedal 1's screen. |
| Swipe to the left | The modulators. |
| Footswitches, pedals | Play as usual. |
| **Knobs 1, 2, 3** | Nothing. |
| Other buttons | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen)). |

### A to D as scene switches

The `A–D` button, right of `C + D`, makes **A** to **D** recall scenes 1 to 4 ([Scenes](06-scenes.md)) without
setting up each footswitch. It shows in Presets and Stomp mode and applies to the mode whose footswitches the map
shows. In Scenes mode **A** to **D** already are the scenes.

![The A–D to scenes card](images/07_map_scenes.png)

- `Hold`: holding **A** to **D** for 0.7 s recalls the scene. A press does what it did, but acts when you lift your
  foot.
- `Press`: stepping on **A** to **D** recalls the scene, and what a press did is gone. Hold actions, where there are
  any, stay, so the press then acts when you lift your foot.
- `this preset` changes the preset you are on; save it to keep the change. `every preset` is stored right away. A
  preset with its own actions on **A** to **D** keeps them.
- `Remove` takes the scene actions out. In Presets mode, removing them from every preset gives **A** to **D** their
  preset back.

In Presets mode, `Hold` takes the place of holding a footswitch to load its preset. A footswitch whose second
function is `ALTERNATE` is set to `FREE`, as an alternating one has no hold. Opened from Settings, where the map
shows the actions of every preset, the card has only the two `every preset` choices.

If the `Preset key` has its own `Hold` actions, they win on the footswitch of the preset you are on.

To change one footswitch afterwards, tap its card ([A footswitch's screen](#a-footswitchs-screen)).

### The list view

![The list view](images/07_map_list.png)

The same keys as rows, in groups: `Footswitches` (**A** to **D**, **BANK −**, **BANK +** and the two external
footswitches, `External 1` and `External 2`), `Pairs` (with `Preset key` in Presets mode), `Expression` (`Toe switch`,
the two sides of pedal 1 and pedal 2), `Modulators`, `MIDI` (the control changes that have actions) and `Knobs`. Each
row shows its first two actions (`+2` when there are more) and, at the right, `Every preset` when they are the
actions of every preset. The bottom line says `MENU: open · hold CTRL: cards`. In Presets and Stomp mode the `A–D`
row, under `External 2`, opens [A to D as scene switches](#a-to-d-as-scene-switches).

The list is the only way to the external footswitches' screens.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the white ring to a row. |
| **MENU knob**: push, or tap a row | Open its screen. |
| Drag the list up or down | Scroll it. |
| Hold **CTRL**, or tap the view button | Back to the cards. |
| Other controls | As on the cards. |

## A footswitch's screen

![Switch A in Stomp mode](images/07_key.png)

Tap a card of the footswitch map, or push the **MENU knob** on it. In Stomp mode you can also hold a footswitch card
on the home screen when it has no block ([The Stomp home screen](02-playing-live.md#the-stomp-home-screen)).

The top bar shows the footswitch (`Switch A`), the three modes, and at the right what it does now
(`AC-Boost is off`). The modes here choose which mode's actions of the same footswitch you edit; they do not change
the mode either.

Under it, one row for each kind of press:

- `Press`: what a press does. An action that holds only while your foot is down is a chip of this row too, marked
  `while held`.
- `Hold`: what a hold does.

Each action is a **chip**: a dot in the block's colour, the name of what it acts on, and how: `on / off`, `off / on`
(reversed), `toggle`, `20 » 100` (a knob moved from one value to another), `while held`, `right away`, `ch 1` (MIDI). When a row
has more chips than fit, the last one says how many more (`+3`); tap it to see them. At the right of each row, the
[scope pill](#this-preset-or-every-preset) says where its actions come from.

Under the rows a line may say why the footswitch acts late:

- `Because Hold is in use, Press acts when you lift your foot.`
- `Because a pair is in use, Press acts a moment late.`

Then two lines that open a sheet: [`Second function`](#the-second-function) and
[`Name and colour`](#name-and-colour). While the second function is on there is a third,
[`Second name and colour`](#name-and-colour).

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the white ring over the chips, the **+** buttons, the pills and the lines. |
| **MENU knob**: push | Open what the ring is on (when you let go). |
| **MENU knob**: hold | Remove the action the ring is on. |
| Tap a chip | Move the ring there. Tap it again: open the action ([What an action does](#what-an-action-does)). |
| Hold a chip | Remove the action. |
| Tap **+** or `Add an action` | A new action for that row. |
| Tap the pill at the right of a row | Its sheet ([This preset or every preset](#this-preset-or-every-preset)). |
| Tap a line | Move the ring there. Tap it again: its sheet. |
| Tap a mode | The same footswitch in that mode. |
| **EFX** | The chain. With a sheet open: close the sheet. |
| **CTRL**, **EXIT** or **‹** | Back (with a sheet open: close it). While editing every preset: back to this preset first. |
| Footswitches, pedals | Play as usual, so you can hear the change. |
| **EXP**, **Knobs 1, 2, 3** | Nothing. |
| Other buttons | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen)). |

### Adding and removing actions

To add an action, tap **+** at the end of a row (`Add an action` on an empty row). What an action does opens for the
new action; choose what it does there. A new action left without a choice is dropped. A preset holds up to 48
actions in all; past that the screen says `Control table full`.

To remove one, hold its chip, or put the white ring on it and hold the **MENU knob**. The screen says
`Action removed`.

- When that was this preset's last action for the press, and the pedal has actions for it in every preset, the pill
  turns to `Nothing here`: the press stays empty in this preset instead of going back to the actions of every
  preset. To bring those back, choose `Same as every preset` on the pill.
- A grey chip is an action of every preset. Removing it here removes it in this preset only: the other actions of
  that press, if any, are copied into the preset and the pill turns to `This preset`; when it was the only one, the
  pill turns to `Nothing here`.
- Opening a grey chip lets you change it for this preset only. If you change something, the press gets a copy of its
  own (`Copied to the preset`); if you change nothing, the preset stays as it was.
- **+** on a row playing the actions of every preset copies them into the preset first, so the new action joins
  them. A modulator's trigger made on the modulator's screen joins a footswitch's `Press` row the same way, without
  asking ([Starting an ADSR](08-modulators.md#starting-an-adsr)); assigning a footswitch from a block or a knob asks
  first ([below](#when-the-footswitch-already-does-something-in-every-preset)).

### This preset or every preset

![The pill's sheet](images/07_scope.png)

The pill at the right of each row says where that press's actions come from:

- `Every preset`: the actions of every preset play here. Their chips are grey.
- `This preset`: the preset has its own.
- `Nothing here`: the preset turned the press off.

When the pedal has no actions of every preset for that press, the pill is grey and has no arrow: there is nothing to
choose, the actions are this preset's.

Tap the pill for its sheet (`Pressing A`, `Holding A`, `A, second function`):

- `Same as every preset`, with what it is (`Preset A, like everywhere else`). This preset's own actions for the press
  are set aside. They come back if you choose `Different in this preset` before you leave this footswitch.
- `Different in this preset`: `Starts as a copy. What you change stays in this preset.`
- `Nothing in this preset`: `It does nothing here`.
- `Change it for every preset`: edit the actions of every preset for this footswitch ([below](#editing-every-preset)).
  The preset key does not have it.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the white ring to an option. |
| **MENU knob**: push, or tap an option | Take it. |
| **EXIT**, **CTRL**, **EFX**, `Done`, or tap above the sheet | Close it without changing anything. |

#### Editing every preset

![Editing every preset](images/07_every.png)

`Change it for every preset` turns the screen to the actions of every preset for this footswitch. A banner says
`Editing every preset`, and how many presets set up this press themselves when some do
(`3 presets keep their own setup`). The top bar shows `Done`. Add, change and remove actions as usual: they change
in every preset except those (`Presets that set up A themselves are not changed.`). Only functions, scenes and MIDI
can be actions of every preset.

![The last line: back to this preset](images/07_every_end.png)

`Done`, **EXIT**, **CTRL**, **‹**, or the last line `Change A only in this preset` (with the preset's name) go back to
this preset's actions. The actions of every preset are stored when you leave the footswitch screens; they need no
saving. Removing one removes it from every mode it is in (`Removed in every mode`).

### The second function

![The second function sheet](images/07_second.png)

A footswitch can have two sets of actions, and you switch between them by holding it. `Second function` shows `Off`
or `On`; tap it twice (or push the **MENU knob** on it) for its sheet, `A, second function`:

- `Same as every preset (Off)`: `Follows the setting for every preset`.
- `Off in this preset`: `One function: Press and Hold`.
- `On in this preset`: `Hold it 2 s to switch.`

![Switch A with the second function on: Tap tempo, named TAP, in magenta](images/07_second_on.png)

When it is on, the rows are `Press` (the first function) and `Second` (the second):

- Hold the footswitch for 2 s to switch to the other function. The screen says `A: second function` or
  `A: first function`. A shorter press is a normal press, however long you keep your foot down.
- Only press actions work. Hold actions and actions that hold only while your foot is down stay on the screen in
  grey, marked `off`, with the line `Hold actions are off.` Turning the second function on says
  `Second function: only Press actions work` when the footswitch has some.
- The footswitch does not switch to a function that has no actions.
- The function a footswitch is on stays when you change presets.
- **Auto off.** While the second function is on, the line `Auto off` sets how long after you last stepped on that
  footswitch it goes back to the first function by itself: `Off`, `5 s`, `10 s`, `15 s`, `30 s` or `60 s`. Tap
  the line to go to the next value. The screen says `A: first function` when it happens. It follows the second
  function's setting: with `On in this preset` the interval belongs to the preset; with `Same as every preset` it is
  the one set for every preset (the line shows it, and tapping it says where to change it). Holding the footswitch
  or touching its card counts as stepping on it.

Only **A** to **D**, **BANK −** and **BANK +** have this line and the next ones. While editing every preset, the sheet
offers `Off` and `On`.

### Name and colour

![The name and colour sheet](images/07_name.png)

Tap `Name and colour` twice for its sheet, `Name and colour of A`:

- `Name on the card`: the name the footswitch's card shows instead of the block's, up to 8 characters, typed on the
  name keyboard ([The name keyboard](03-saving.md#the-name-keyboard)). `Automatic` shows what the footswitch does.
  In Presets mode a footswitch that loads its preset still says so (`Preset A`).
- The colours: `Automatic` and seven colours for the footswitch's light. Tap one: it is taken at once and the sheet
  stays open. `Automatic` takes the colour of the first block the footswitch switches (white when it switches none).
  A colour you choose is also the light of a footswitch with a job (`Tap tempo` still blinks, the tuner is still
  lit), except where the colour says a state: a preset's footswitch stays white on the preset that plays, and
  `Pedal side A/B` stays green or red.

Scenes mode has its own colours (`Scenes mode has colours of its own`); Presets and Stomp mode share one set. In
Scenes mode, `Automatic` is cyan for a footswitch that calls a scene.

While the [second function](#the-second-function) is on, the line `Second name and colour` opens the same sheet for
it, `Second name and colour of A`: the name the card shows and the colour of the light while the second function
plays (the card keeps `F2` in its corner). Its first colour is `Same as 1st` instead of `Automatic`: the second
function then has the colour of the first. With a colour for each, the light tells you which function the
footswitch is on.

![The second name and colour sheet](images/07_name2.png)

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the white ring over `Name on the card` and the colours. |
| **MENU knob**: push, or tap | Open the name keyboard, or take the colour. |
| **EXIT**, **CTRL**, **EFX**, `Done`, or tap above the sheet | Close it. |

### When a footswitch acts

A footswitch acts the moment you step on it, unless it could still become something else:

- it has `Hold` actions: it acts when you lift your foot (a hold runs the `Hold` actions instead);
- its second function is on: it acts when you lift your foot;
- it is part of a pair that has actions: it acts a moment later (0.18 s), in case the other footswitch follows.

The line under the rows says when this happens. A hold whose first action is `Bank −`, `Bank +`, `Preset −` or
`Preset +` repeats five times a second while you keep your foot down.

### Pairs and the preset key

![The pair A + B](images/07_pair.png)

A **pair** is two footswitches stepped on together: the second within 0.18 s of the first. Its screen (`Pair A + B`)
has `Press` and `Hold` rows like a footswitch:

- `Press` acts when you lift your feet.
- `Hold` acts once when you have held both for 0.7 s; lifting them then does nothing more.
- Actions that hold only while your feet are down last while both footswitches are down.

From the factory, `A + B` opens the tuner, `C + D` the looper, and **BANK −** with **BANK +** changes the footswitch
mode, in every mode and every preset.

The **preset key** (Presets mode only) is what happens when you step on the footswitch of the preset that is already
playing. Its screen is `Preset key`, `In Presets mode`, with `Press` and `Hold` rows. Its `Press` actions play then:
factory preset `01A`, for example, has four there. With `Hold` actions, holding that footswitch plays them in place
of the footswitch's own `Hold` actions, and its press acts when you lift your foot; without any, a hold does what the
footswitch's `Hold` row says (from the factory its preset again, so the `Press` actions). Actions that hold only
while your foot is down last while that footswitch is down. External footswitches and MIDI reach its `Press` actions
only, through the functions `Preset A` to `Preset D`.

### Pedals and the toe switch

![Expression pedal 1](images/07_pedal.png)

Tap `EXP 1` or `EXP 2` on the map, or press **EXP** on most screens. The top bar shows `Expression pedal 1`, under it
the side in use (`Side A is active`) and where the pedal is, in %, and at the right `Pedal 1` and `Pedal 2` to change
pedal. The rows are `Side A` and `Side B` for pedal 1, `Moves` for pedal 2. Pedal actions are the same in every
footswitch mode ([The expression pedals](#the-expression-pedals)).

Two lines under the rows:

- `Toe switch` (`Flips A and B`): the toe switch's screen, `Toe switch`, `In every mode`, with one row, `Press`. From
  the factory it flips pedal 1 between its sides (`The toe switch flips between side A and side B.`). **EXIT** there
  goes back to the pedal.
- `Calibrate` (`Heel 0 · toe 200`): the pedal calibration ([Calibrating the expression
  pedals](#calibrating-the-expression-pedals)).

### External footswitches

With one or two footswitches in the EXP 2 jack ([The EXP 2 jack](#the-exp-2-jack)), open them from the list view:
`External 1` and `External 2`. Their screens say `In every mode` and have `Press` and `Hold` rows, like **A** to
**D**. An external footswitch with no `Press` actions does what Settings › `Pedals` › `Footswitch 1` (or
`Footswitch 2`) says, when you lift your foot ([`Pedals`](12-global.md#pedals)).

### A MIDI CC's screen

![A MIDI CC's screen](images/07_midi_cc.png)

Tap `MIDI` on the map, or a control change's row in the list view. The screen is named after the control change
(`MIDI CC 1`), says `In every mode`, and has one row, `Moves`. The cards at the bottom are the number, `Controller`, and
the value it acts at, `CC value`: `All` unless you choose one ([Only at one value](#only-at-one-value)).

| Control | What it does |
|---|---|
| **Knob 1** | Another control change (68 and 69 are skipped: they set the tempo). |
| **MENU knob**: push on `Controller`, or tap it | `Listening`: `Send a control change from your MIDI device. EXIT cancels.` The next one received is taken. |
| **EXIT** while listening | Stop listening. |
| Other controls | As on a footswitch's screen. |

[What a CC does to its actions](#what-a-cc-does-to-its-actions) explains how the value drives them.

## What an action does

![What an action does: a block on and off](images/07_target_block.png)

Tap a chip twice, or **+**. The top bar names the press (`Press A`, `Hold A`, `Expression pedal 1 · Side A`), with
the mode under it (`In Stomp mode`, `In every mode`) and, when there is room, `Tap what it should do` or
`Hold MENU to remove it`. At the right, the kinds of action:

| Kind | What it does |
|---|---|
| `Blocks` | Turns a block on and off, or moves one of its knobs. |
| `Scenes` | Calls a scene ([Playing scenes](06-scenes.md#playing-scenes)). |
| `Functions` | Runs a function: the tuner, tap tempo, the next preset... ([below](#functions)). |
| `Modulators` | Starts an ADSR modulator ([Starting an ADSR](08-modulators.md#starting-an-adsr)). |
| `MIDI` | Sends a MIDI message to other gear. |

A pedal offers `Blocks` and `MIDI` only. The actions of every preset have no `Blocks` and no `Modulators`.

What you pick is set at once, so you can hear it with the footswitch while the screen is open.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the white ring over every choice and row, one kind after the other. |
| **MENU knob**: push | Take what the ring is on. A row: switch it, or open its sheet. A MIDI value: turn the **MENU knob** to change it, push again to stop. |
| **MENU knob**: hold | Remove the action. |
| **Knobs 1, 2, 3** | The values on the cards at the bottom (a knob's two values and its curve, MIDI's number and channel). |
| Tap a kind or a block | Look at it. |
| Tap a choice | Take it. |
| Tap a row | Switch it, or open its sheet. |
| Drag a value sideways | Change it. |
| Tap `Curve` or `Sent` | The next choice. |
| **EXIT** or **‹** | Back. A new action without a choice is dropped. |
| **EFX** | The chain (nothing while a sheet is open). A new action without a choice is dropped. |
| Footswitches, pedals | Play as usual. |
| **CTRL** | Nothing. |
| Other buttons | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen); **EXP**: expression pedal 1's screen). |

### Blocks

The chain's blocks are tiles along the top, on or off as on the chain. Tap one to look at it; an amber dot marks the
block the action acts on. Under them, the block's name and place (`2nd in the chain`), and what to do with it:

- `Turn it on and off`: each press turns the block on or off.
- `Change a knob`: each press moves one of its knobs between two values ([below](#a-knobs-values)).

A pedal has three choices instead:

- `On when it moves`: the block turns on as soon as the pedal leaves the heel, and off when the pedal has been back
  at the heel for half a second. This is the classic auto-engaging wah.
- `On with this side` (pedal 1 only): the block is on while pedal 1 is on this side, off on the other.
- `Change a knob`: the pedal moves a knob from heel to toe.

Under the choice, rows for what it does:

- `Toggle` (with `Turn it on and off`): `Each press flips just this block`, whatever the footswitch's other actions
  do. With two blocks on `Toggle`, one on and one off, each press swaps them. For a MIDI control change:
  `Flips at each value from 64 up, ignores lower ones`
  ([What a CC does to its actions](#what-a-cc-does-to-its-actions)). While it is on, the next two rows are hidden.
- `Only while held`: `On while your foot is down, off when you lift it`
  ([below](#only-while-held-right-away-reversed)).
- `Reversed`: `Off when the switch is on, on when it is off`. For a MIDI control change: `Off from 64 up, on below`.

### A knob's values

![A knob moved by a footswitch](images/07_target_knob.png)

With `Change a knob`, the `Knob` row says which knob; tap it for the sheet `Choose a knob`. The cards at the bottom
hold its values:

- a footswitch: `Value when off` and `Value when on`. Each press flips the knob between them. They start at the
  knob's value now and the far end of its range;
- a pedal: `Heel`, `Toe` and `Curve`. They start at the whole range;
- a MIDI control change: `At 0`, `At 127` and `Curve`.

![A pedal moving a knob](images/07_target_pedal.png)

The `Curve` decides how the knob follows the pedal: `Linear`, `Slow` (finer near the heel) or `Fast` (finer near the
toe). One pedal can move any number of knobs.

A knob can also keep one value in each scene: that is set where you assign a knob
([Assigning a footswitch to a knob](#assigning-a-footswitch-to-a-knob)), and
[Knobs in scenes](06-scenes.md#knobs-in-scenes) explains it.

### Scenes

`Scene 1` to `Scene 4` (or the scenes' names), then `Next scene` and `Previous scene`. The row `Right away`
(`Acts when you step on it, not when you lift your foot`) makes the scene change on the way down, also when the
footswitch has `Hold` actions.

### Functions

![The functions](images/07_target_functions.png)

| Function | What it does |
|---|---|
| `Tap tempo` | Taps the tempo. |
| `Standby` | Puts the pedal into [standby](01-getting-around.md#rest-standby-and-stage-lock). Give it an action list of its own: after an action that loads a preset, the rest of the list does not run. |
| `Tuner` | Opens the tuner ([Tuner](09-tuner.md#the-tuner)). |
| `Looper` | Opens the looper ([Looper](10-looper.md#the-looper)). |
| `Drums` | Starts or stops the drums ([Drums from the footswitches](11-drums.md#drums-from-the-footswitches)). |
| `Rhythm −`, `Rhythm +` | The previous or next drum rhythm. The screen says its name. |
| `Pedal side A/B` | Flips pedal 1 between side A and side B (`EXP 1: A`, `EXP 1: B`). |
| `Preset −`, `Preset +` | The previous or next preset. |
| `Bank −`, `Bank +` | The previous or next bank ([The bank selection](02-playing-live.md#the-bank-selection)). With Settings › `Presets` › `Bank change` set to `Wait`, or the bank selection open, it moves the bank shown there. |
| `Banks` | Opens the bank selection; again, closes it. |
| `Preset A` to `Preset D` | Loads that preset of the bank playing. On the preset already playing: the [preset key](#pairs-and-the-preset-key), its `Press` actions. |
| `Next mode` | The next footswitch mode. |

The list ends with `Remove this action`.

### Modulators

`Modulators` lists the four modulators with their type. An action here starts an ADSR modulator
([Starting an ADSR](08-modulators.md#starting-an-adsr)); from a `Press` row it lasts as long as the footswitch is
down. Choosing a modulator that is off makes it an ADSR (`Modulator 1 is now an ADSR`); one of another type is left
as it is and does not start (`Modulator 2 is not an ADSR: it won't trigger`).

### MIDI out

![A MIDI action](images/07_target_midi.png)

`Send a control change` or `Send a program change` (a pedal sends control changes only). The message
`Goes out on the MIDI jack and on USB.` and what it does:

- from a footswitch, a control change flips between `Value when off` and `Value when on` like a block, and the
  footswitch's light follows (`The switch flips between the two values and its light follows.`). With
  `Only while held`, the value when on goes out while the footswitch is down, the value when off when you lift it;
- from a pedal, it follows the pedal from heel to toe;
- from a MIDI control change received, it follows its value from 0 to 127;
- a program change is sent when the footswitch acts, or each time a control change received has a value of 64 or
  more.

The cards: `Value when off`, `Value when on` and `Sent` (`On press`, `While held`, `On a long press`, `Right away`) or
`Curve`; under them `Controller` (or `Program`) and `Channel`, on **Knobs 1** and **2**. A new MIDI action sends
control change 80 (a MIDI control change's action: its own number), 0 and 127, on channel 1.

### `Only while held`, `Right away`, `Reversed`

`Only while held` is offered on the `Press` actions of footswitches, pairs, the preset key and external footswitches
without a second function. The block, the knob or the control change goes back when you lift your foot. For a scene, a function or a
program change, which act once, the row reads `Right away`: they act on the way down instead of when you lift your
foot.

In Scenes mode, stepping on a scene's footswitch recalls the scene, and what `Only while held` holds stays over it
while your foot is down, whichever scene comes meanwhile; when you lift your foot, the block or a knob that changes
with the scenes goes back to what the scene playing has. Holding never changes a scene or makes the preset modified.

`Reversed` turns a block off when the footswitch is on, and on when it is off.

## Assigning a footswitch to a block

![Assigning a footswitch to a block: B taken](images/07_link_block.png)

On the chain, select a block and press **CTRL** ([The chain screen](04-chain.md#the-chain-screen)). The top bar
names the block and says `In Stomp mode`; the screen says `Step on a footswitch` and
`It will switch Gate 1. Hold it to use a long press.`

The cards are **A** to **D** with what each does now (`Now switches`, `Now`, `Every preset`, `Nothing yet` and
`Free`), and over them **BANK −**, `EXP 1`, `EXP 2`, `MIDI` and **BANK +**. Those that switch this block are lit in
its colour (`On press`, `Switches it`).

Step on a footswitch: it now switches the block in Stomp mode, as well as what it did before, and the screen says so
(`B: Gate 1 on / off`). Hold it for a long press instead. Step on the same footswitch again to take the action away
(`Action removed`). The screen stays open for the next one.

The toe switch, the pedals, the external footswitches and MIDI take the block in every mode: a pedal turns it on when
it moves, a MIDI control change from 64 up.

| Control | What it does |
|---|---|
| Step on a footswitch | It switches the block (a hold: its long press does). Again: no longer. |
| Move a pedal, press the toe switch, send a MIDI control change | The same, in every mode. |
| Tap a lit card or pill | Open its action ([What an action does](#what-an-action-does)). |
| Tap a card or pill that is not lit | The same as stepping on it. `MIDI`: `Send a MIDI CC to assign it`. |
| Hold a card or pill, or hold the **MENU knob** on it | Remove its actions on this block. |
| **MENU knob**: turn | Move the white ring over the cards and pills. |
| **MENU knob**: push | The same as tapping. |
| **Knob 1** | Another block of the chain. |
| **EFX** | The chain. |
| **CTRL**, **EXP**, **EXIT** or **‹** | Back. |
| **Knobs 2, 3** | Nothing. |

### When the footswitch already does something in every preset

![The question](images/07_link_question.png)

When the footswitch's press plays the actions of every preset, a sheet asks first:
`BANK − is Bank 60 in every preset` (for a hold it starts `A long press on`), with
`Replace it and BANK − switches Gate 1 in this preset only. Every other preset keeps Bank 60.`

- `Keep both`: the footswitch keeps doing that in this preset, and switches the block too.
- `Replace`: in this preset it only switches the block.
- `Cancel`: nothing changes.

Coming from a block the white ring starts on `Keep both`; coming from a knob, on `Replace`. The other presets are not
changed either way. While the sheet is open, footswitches, pedals and MIDI do nothing.

The toe switch, the pedals, the external footswitches and MIDI control changes do not ask: their new action replaces
the actions of every preset in this preset.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the white ring between `Keep both` and `Replace`. |
| **MENU knob**: push, or tap | Take it. |
| **EXIT**, `Cancel`, or tap above the sheet | Cancel. |
| **EFX**, **CTRL**, **EXP**, **Knobs 1, 2, 3**, footswitches, pedals | Nothing. |

## Assigning a footswitch to a knob

![Assigning a footswitch to a knob](images/07_link_knob.png)

On a block's screen, hold a value with your finger, or turn its knob and press **EXP**
([What moves a knob](05-editing-blocks.md#what-moves-a-knob)). The top bar names the block and the knob; the screen
says `Move a pedal or step on a switch` and
`It will move Threshold. Or send a MIDI control change. Hold a switch for a long press.`

The cards are `EXP 1`, `EXP 2` and **A** to **D**, with **BANK −** and **BANK +** over them. Those that move this knob
are lit in the block's colour with their values (`20 » 100`, `Moves it`); the others say how many actions they have
(`3 in use`) or `Free`. Under them, `Different in each scene` and `MIDI CC` (`Moved by CC 80` when a control change
moves the knob).

Step on a footswitch (or hold it), move a pedal or send a control change: the knob gets an action and what an action
does opens on it, with its two values. A footswitch takes it in Stomp mode, the rest in every mode. A footswitch
whose press plays the actions of every preset asks first
([above](#when-the-footswitch-already-does-something-in-every-preset)).

`Different in each scene` (`Yes` or `No`) gives the knob its own value in each scene
([Knobs in scenes](06-scenes.md#knobs-in-scenes)).

| Control | What it does |
|---|---|
| Step on a footswitch, move a pedal, send a MIDI control change | Make it move the knob, and open the action. |
| Tap a lit card | Open its action. |
| Tap a card that is not lit | A new action from that key. `MIDI CC`: `Send a MIDI CC to assign it`. |
| Hold a card, or hold the **MENU knob** on it | Remove its actions on this knob. |
| Tap `Different in each scene`, or **EFX** | Switch it. |
| **MENU knob**: turn | Move the white ring over the cards and the two lines. |
| **MENU knob**: push | The same as tapping. |
| **Knob 1** | Another knob of the block. |
| **EXP**, **EXIT** or **‹** | Back. |
| **CTRL**, **Knobs 2, 3** | Nothing. |

## The expression pedals

The built-in pedal is **pedal 1**. It has two sides, **side A** and **side B**, each with its own actions; the
**toe switch** (press the toe down hard) flips between them. The EXP light shows the side: green for A, red for B.
Each preset chooses the side it starts on ([The home screen knobs](#the-home-screen-knobs)). A second pedal in the
EXP 2 jack is **pedal 2**, with one set of actions.

Pedal actions are the same in every footswitch mode. What a pedal action can do:

- move a knob from its `Heel` value to its `Toe` value, along its `Curve`;
- turn a block on when it moves, or with a side of pedal 1;
- send a MIDI control change that follows it.

Press **EXP** on most screens to see pedal 1's actions on the side in use. On a block's screen it shows what moves the
knob you turned last instead.

### The EXP 2 jack

Settings › `Pedals` › `Pedal 2 jack` ([`Pedals`](12-global.md#pedals)) says what is plugged in:
`A pedal`, `1 footswitch` or `2 footswitches`.
As footswitches, `External 1` and `External 2` work like **A** to **D**, the same in every mode
([External footswitches](#external-footswitches)).

## Calibrating the expression pedals

![The pedal calibration](images/07_cal.png)

If a pedal does not reach its full range, or the toe switch flips by itself, calibrate it. Open the settings
(**GLOBAL**), select the `Pedals` group ([`Pedals`](12-global.md#pedals)) and push the **MENU knob** on `Pedal 1` or
`Pedal 2`, or tap it. The `Calibrate` line of a pedal's screen opens it too.

The top bar says `Calibrate pedal 1` and `Pedals move nothing while this is open`. The drawing follows the pedal,
with its reading (0 to 255). The bar under it shows the pedal's whole travel: the calibrated range, where the pedal is
now (white) and where the toe switch starts (red). The cards at the bottom are `Heel`, `Toe` and `Toe switch`.

![Step 1 of the calibration](images/07_cal_step.png)

| Control | What it does |
|---|---|
| **MENU knob**: push, or tap the button | `Start`, then `Next`, then `Save`. |
| **MENU knob**: turn, or tap `Pedal 1` / `Pedal 2` | Choose the pedal (not during the steps). |
| **Knobs 1, 2, 3** | Fine-tune the heel, the toe and the toe switch point, one step at a time (not during the steps). |
| **EXIT**, **GLOBAL** or **‹** | During the steps: cancel them, nothing changes. Otherwise: back. |
| Pedals | Move nothing: they are only measured. |
| **EFX**, **CTRL** | Nothing. |
| Other buttons, footswitches | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen)). |

### How to calibrate a pedal

1. Push the **MENU knob** (`Start`). Pedal 1 has three steps (`Three steps: heel, toe, toe switch`), pedal 2 two.
2. `Rock the pedal all the way back to the heel.` Push the **MENU knob** (`Next`).
3. `Push the pedal all the way to the toe, without pressing the switch.` Push the **MENU knob**. For pedal 2 this is
   `Save` and you are done.
4. Pedal 1: `Press the toe hard, down to the switch, and let go. No switch? Just save.` Push the **MENU knob**
   (`Save`).

The screen says `Pedal 1 calibrated`. `Range too short: start again from the heel` means the pedal hardly moved. If
you skip the toe switch in step 4, the screen says `Pedal 1 calibrated · switch not pressed`: the old switch point
stays, or the pedal gets none when the old point falls inside the new range. The calibration is stored when you leave
the screen.

With the EXP 2 jack set for footswitches, pedal 2 says
`The pedal 2 jack is set for footswitches: Settings, Pedal 2 jack.`

## The home screen knobs

![The home screen knobs](images/07_knobs.png)

**Knobs 1, 2, 3** on the home screens turn three values the preset chooses
([The knob cards](01-getting-around.md#the-knob-cards)). Choose them here: tap `Knobs` on the footswitch map, or hold
a knob card on the Presets home screen. The top bar says `Home screen knobs` and `Kept in this preset`: the choice is
saved with the preset.

The rows `Knob 1`, `Knob 2` and `Knob 3` show what each turns: a block and one of its values (`AC-Boost · Gain`),
`Preset tempo`, `Preset volume`, or a dash for nothing. `Knob 1 picks the block, knob 2 picks which of its values.`
The last row, `Pedal 1 starts on`, is the side pedal 1 takes when the preset loads: `Side A` or `Side B`.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the white ring to a row. |
| **Knob 1** | On `Knob 1` to `Knob 3`: what it turns (a block of the chain, `Preset tempo`, `Preset volume`, nothing). On `Pedal 1 starts on`: the side. |
| **Knob 2** | The block's value. |
| **MENU knob**: push | One step of **Knob 1**. |
| Tap a row | Move the ring there. Tap it again: one step of **Knob 1**. |
| Drag a row sideways | The same as turning **Knob 1**. |
| **EXIT**, **‹** or **CTRL** | Back. |
| **EFX** | The chain. |
| **Knob 3** | Nothing. |
| Other buttons, footswitches | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen)). |

MIDI control changes 16 to 21 turn the home screen knobs too ([below](#fixed-midi-messages)).

## MIDI

The pedal has a MIDI jack (TRS) and MIDI over USB. Settings › `MIDI` chooses where it listens and on which channels
([`MIDI`](12-global.md#midi)):

- `MIDI in`: `Jack only`, `USB only` or `Jack and USB`.
- `Jack channel` and `USB channel`: Omni (every channel) or one channel, 1 to 16.

Every message received is also sent on to both outputs, whether the pedal listens to it or not.

### Program changes

A program change loads a preset: 0 to 119 load `01A` to `30D` (above 119: `30D`). After control change 0 with value 1
they load `31A` to `60D`; control change 0 with value 0 goes back to the first half. Other values of control change 0
make program changes do nothing.

### What a CC does to its actions

A MIDI control change (CC) with actions works like a footswitch, the same in every footswitch mode. Give it actions on
its screen ([A MIDI CC's screen](#a-midi-ccs-screen)), or send it while assigning a footswitch to a block or a knob.
CC 0, 68 and 69 cannot have actions.

- A knob and a MIDI control change sent out follow the value: 0 is the `At 0` value, 127 the `At 127` value.
- A block is on from 64 up and off below (`Reversed`: the other way round).
- A block with `Toggle` on flips each time a value of 64 or more arrives; lower values do nothing. Use it with a
  controller that sends the same value, such as 127, at every press. If the controller itself alternates between 127
  and 0, one value per press, leave `Toggle` off, or it would need two presses. The first press may then do nothing,
  if it asks for the state the block is already in; to flip at every press, see
  [A controller that alternates between 127 and 0](#a-controller-that-alternates-between-127-and-0).
- A function, a scene and a program change run each time a value of 64 or more arrives. A modulator starts from 64
  and stops below.

#### Only at one value

Turn on `Only at one value` on an action of a MIDI CC to make it act only when the CC arrives with one exact value, such
as CC 20 with value 5. Any other value does nothing to that action. Every action starts at `All`: it follows every value.

The quickest way is the CC's own screen: turn **Knob 2** at `CC value`, or tap it for the value received last from that
CC (tap again: `All`). With the cursor on an action it is that action's value. With the cursor on **+**, the card shows a
`+` and it is the value the next action will have. Anywhere else it is that of all of them (`Several`: they differ, so
choose an action first). The switch below is the same setting on the action's own screen.

- The value starts as the last one received from that CC, or 127. The 0 that many controllers send when you let go of a
  button does not count: for 0, turn the knob. Change it at `CC value`: tap it and turn the MENU
  knob, or drag it sideways. For a knob or a MIDI message, turn knob 3.
- The action happens each time the value arrives. A block turns on (`Reversed`: off, `Toggle`: flips), a knob goes to
  the value at `Sets`, a control change is sent with the value at `Sends`, and a function, a scene or a program change
  runs. A modulator gets one short press.
- Give one CC several actions, each with its own value, to choose between them from one controller: for example CC 20
  with value 1 for scene 1 and with value 2 for scene 2. To turn a block on and off, add two actions: one for each
  value, the second with `Reversed` on.
- When you assign from a block, a CC that already has actions for one value on that block adds one for the value you
  send. The same value again removes it.

Firmware from before this option ignores these actions, and a preset saved there loses them. So does saving the controls
in waveod Studio 0.6.0 or earlier.

A CC with actions, in this preset or in every preset, does what they say instead of its fixed job below, whatever the
value.

#### A controller that alternates between 127 and 0

Some controllers send 127 at one press and 0 at the next. To flip a block at every press, whatever state the preset
starts it in, give the CC two actions on that block, both with `Toggle` on: one with `CC value` 127, the other with 0.
If the block already has an action at `All` there, change that one to 127 and add only the one at 0: left at `All`, it
would flip the block back at each 127.

Not for a button that sends 127 when pressed and 0 when let go: the block would flip twice at each press. For that
one, a single action with `Toggle` on, at `All`, is enough.

### Fixed MIDI messages

| CC | What it does |
|---|---|
| 7 | Preset volume (0–100; higher values count as 100). |
| 11 | Pedal 1's position (0–100). |
| 13 | Pedal 1's side: A below 64, B from 64. |
| 16, 18, 20 | Home screen knob 1, 2, 3 to a position (0–100 % of its range). |
| 17, 19, 21 | Home screen knob 1, 2, 3 one step down (below 64) or up. |
| 22, 23 | Next / previous bank, at once (whatever `Bank change` says). With the bank selection open: the bank it shows. |
| 24, 25 | Next / previous preset. |
| 26, 27, 28 | The bank selection: open (64 and up) or back to the home screen. With it open, 26 and 27 show the next and previous bank. |
| 29 | Presets mode (below 64) or Stomp mode. |
| 30 | Scene 1–4 (values 0–3). |
| 31 | Footswitch mode: 0 Presets, 1 Stomp, 2 Scenes, 3–127 the next one. |
| 43–54 | The block at chain position 1–12: off (below 64) or on. |
| 58, 59, 92 | Tuner, looper, drum machine: open (64 and up) or back to the home screen. |
| 60–67 | Looper: 60 record / overdub, 61 auto record, 62 stop (below 64) / play, 63 undo / redo, 64 erase, 65 / 66 record / playback level, 67 after (below 64) / before the effects. |
| 68, 69 | Tempo: CC 69 is the BPM (40–300). After CC 68 = 1, CC 69 adds 128 (until CC 68 = 0). |
| 70 | Tap tempo. |
| 71–74 | What **A** to **D** do in Stomp mode. |
| 75, 76, 77 | Looper reverse, half speed, sync: off (below 64) or on. |
| 93 | Drum machine: stop (below 64) or play. |
| 94 | Drum rhythm (0–99; 100–119 for your own rhythms 1–20). |
| 95 | Drum volume. |

### Sending MIDI

A footswitch, a pedal or a received control change can send control changes and program changes
([MIDI out](#midi-out)). They go out on the MIDI jack and on USB at the same time. The pedal can also send its tempo
as MIDI clock, and follow one: Settings › `MIDI` › `Tempo from` and `Send clock` ([`MIDI`](12-global.md#midi)).

## Actions of every preset

![The actions of every preset](images/07_global_map.png)

The actions of every preset belong to the pedal, not to a preset. They can be functions, scenes and MIDI only. From
the factory they are:

- Presets mode: **A** to **D** load presets A to D of the bank, pressed or held; **BANK −** and **BANK +** change
  banks, pressed or held.
- Stomp mode: **BANK −** and **BANK +** change banks when pressed. **A** to **D** have none: each preset sets them.
- Scenes mode: **A** to **D** call scenes 1 to 4; **BANK −** and **BANK +** change banks, pressed or held.
- Every mode: `A + B` opens the tuner, `C + D` the looper, and **BANK −** with **BANK +** changes the footswitch mode.
- The toe switch flips pedal 1 between side A and side B.

A preset plays the actions of every preset for a press unless it has its own for that press, or turned it off
(`Nothing here`).

To see them all, open Settings › `Pedals` › `Actions of every preset` (the row counts them; see
[`Pedals`](12-global.md#pedals)). The footswitch map opens with `Every preset` under its
title, without the preset key, the knobs and the modulators. Its footswitch screens edit the actions of every
preset, as [Editing every preset](#editing-every-preset) does. They are stored when you leave these screens.

### How to change an action of every preset for one preset only

1. On the footswitch map, open the footswitch. Its row shows the grey chips and `Every preset`.
2. Tap the pill and choose `Different in this preset`. The actions are copied into the preset.
3. Change, add or remove actions: they stay in this preset.
4. Save the preset. The other presets keep the actions of every preset.

To turn a footswitch's press off in one preset, choose `Nothing in this preset` on the pill instead. To go back to
the actions of every preset, choose `Same as every preset`.

### How to change an action for every preset

1. On the footswitch map, open the footswitch.
2. Tap the pill and choose `Change it for every preset`.
3. Change the actions, then tap `Done`. Presets with their own actions for that press keep them.

Or open Settings › `Pedals` › `Actions of every preset`, then the footswitch: its screen edits the actions of every
preset directly, with no pill.
