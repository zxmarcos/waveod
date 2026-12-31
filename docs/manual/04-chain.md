# 4. The chain

The chain is the line of effects your guitar goes through in a preset. This chapter shows how to read it, how to
add, move and remove blocks, how to choose the effect in a block, how to split the signal into two paths, how to
give a row an input and an output of its own, and how to see what each block does to the volume. A block's own
screen, with all its settings, is in [Editing a block](05-editing-blocks.md).

## The chain screen

![The chain of preset 01A, with the gate selected](images/04_chain.png)

Push the **MENU knob** on a home screen, press **EFX** (from most screens), or tap the `Chain` card on the menu
screen. The top bar is the one of the home screens ([The top bar](01-getting-around.md#the-top-bar)); the scene
button is always there. **EXIT** goes to the home screen.

The chain holds up to 12 blocks. The signal enters at `IN`, runs through them from left to right and leaves at `OUT`.
Each block shows its kind of effect in short (`DRV` for a drive, `AMP` for an amp, and so on) over the effect's name:
in colour when it is on, grey when it is off. After the last block a `+` adds the next one.

Up to five blocks stand in one row, large. Under the name an amp or a cabinet says the real gear it is based on, and
any other block its first value. From six blocks on there are two rows of six places: the signal goes round from the end
of the top row to the start of the bottom one.

![A chain of four blocks, in one row](images/04_one_row.png)

A ring marks what is selected, and moves with the **MENU knob**: round a block it takes the block's colour (grey
when the block is off); round an empty place, `IN`, a ◆ or the end of a row it is white. The bar under the blocks
belongs to the selected block:

- `On` / `Off`: turns the block on or off. While you edit a scene it also shows that scene (for example `C2`):
  turning the block on or off then changes it in that scene only
  ([Where scenes are edited](06-scenes.md#where-scenes-are-edited)).
- The effect's name with **›**: tap it to choose another effect for the block ([The model list](#the-model-list)).
- Where the block is: `3 of 11` (the third of eleven blocks). With two paths, or rows of their own, it names the part
  of the chain instead (see below).
- A page button such as `1/2 ›` when the block has more than three values: it shows the next three.
- `Levels`: shows what every block does to the volume ([Levels](#levels)).
- `Edit`: opens the block's screen ([A block's screen](05-editing-blocks.md#a-blocks-screen)).

The knob cards show three of the block's values, which **Knobs 1, 2, 3** turn. The first card has the block's short
kind in its corner; a value that is different in each scene shows `Scene` there instead
([Knobs in scenes](06-scenes.md#knobs-in-scenes)).

When a `+` is selected, the bar says `Empty slot` and, for example,
`Slot 12 · tap it or push MENU to add an effect`, and the knob cards are empty. The bar shows other things when you
select `IN`, a ◆ or the end of a row ([Two paths](#two-paths-and-left-and-right),
[Rows with their own input and output](#rows-with-their-own-input-and-output)), the tempo and volume
([Tempo and volume](#tempo-and-volume)), or while you carry a block ([How to move a block](#how-to-move-a-block)).

| Control | What it does |
|---|---|
| Tap a block | Select it. Tap it again: its screen. |
| Tap an empty place (`+`) | The model list, to put an effect there. |
| Hold a block, or drag it | Pick it up and carry it ([How to move a block](#how-to-move-a-block)). |
| Tap `IN` or a ◆ | The signal path ([Two paths](#two-paths-and-left-and-right)). |
| Tap the end of a row | Where the row starts from or ends in ([Rows with their own input and output](#rows-with-their-own-input-and-output)). |
| Drag a ◆ sideways | Move the split or the merge. |
| Tap `On` / `Off` | Turn the selected block on or off. |
| Tap the effect's name | The model list, to replace the effect. |
| Tap `Levels` | The levels screen ([Levels](#levels)). |
| Tap `Edit` | The selected block's screen. |
| Tap the page button | The next three values, then back to the first. |
| Drag a knob card | Change its value. |
| Tap the tempo and volume in the top bar | The preset's tempo and volume ([Tempo and volume](#tempo-and-volume)). |
| **MENU knob**: turn | Move the ring along the signal, row by row: the row's start, each place in turn with the ◆ where they are, the row's end. |
| **MENU knob**: push | On a block: its screen (when you let go). On an empty place: the model list. On `IN` or a ◆ of the two paths: the next signal path. On the end of a row: its next start or end. On the tempo and volume: tap the tempo. |
| **MENU knob**: hold | On a block: remove it (`Block removed`). |
| **Knobs 1, 2, 3** | The values on the knob cards. |
| **EFX** | Turn the selected block on or off. Nothing when no block is selected. |
| **CTRL** | A block selected: choose the footswitch that turns it on and off (`Step on a footswitch`, see [Assigning a footswitch to a block](07-controls.md#assigning-a-footswitch-to-a-block)). An empty place: the model list. Anything else: nothing. |
| **EXIT** | The home screen. |
| Other buttons, footswitches | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen)). |

### How to add a block

1. Tap the `+` after the last block. Or turn the **MENU knob** to it and push, or press **CTRL**.
2. The model list opens (`Add an effect`). Tap a category, then an effect: you hear it at once. Tap another one to
   hear that one instead.
3. Press **EXIT**. You are back on the chain, and the new block stays, selected.

To put a new block between two others, add it, then drag it into the gap.

### How to move a block

![Carrying the drive into the gap between the gate and the boost](images/04_insert.png)

Hold a block for a moment, or just start dragging it. It lifts above your finger, and the bar under the chain says
what will happen when you let go: the block's name, then what happens to it.

| Where you let go | What happens | The bar says, for example |
|---|---|---|
| On the `+` | The block goes to the end of the chain. With two paths, or rows of their own, every empty place shows while you carry a block, and it moves to the one you choose. | `goes after Volume` (with two paths: `goes to Path B · 6`) |
| On another block | The two swap places. | `swaps places with AC-Boost` |
| In the gap between two places | The block goes in between, and the blocks after the gap move along by one. The chain shows the result while your finger is there. | `goes between Gate 1 and AC-Boost` (at the ends of a path: `goes before Room`, `goes after Volume`) |
| On `Drop here to remove`, at the right of the bar under the chain | The block is removed. `Drop here to remove` turns red. | `is removed when you let go` |
| Back on its own place, on the top bar, on the rest of the bar, or away from the places | Nothing changes. | `stays where it was` |

With two paths ([below](#two-paths-and-left-and-right)), a block dropped into a gap joins the path of that gap; next
to a ◆, the side of it your finger is on chooses the path. The blocks that move along to make room stay on their own
path. If that path has no empty place left, a red line shows in the gap and the bar says
`path full: drop it on a block to swap`.

### How to remove a block

![Carrying the drive onto Drop here to remove: it is removed when you let go](images/04_remove.png)

1. Hold the block and drag it down onto `Drop here to remove`, at the right of the bar under the chain. It turns red.
2. Let go. `Block removed` appears and the blocks after it close up.

Or turn the **MENU knob** to the block and hold the knob down until `Block removed` appears.

## Two paths, and left and right

![Two paths, with the split selected](images/04_parallel.png)

Tap `IN` or a ◆ to see the signal path. The bar shows `Signal path` and four choices: three ways to run rows 1 and 2,
and `Third row` ([The third row](#the-third-row)).

- `One path`: one line, as above.
- `Two paths`: the signal splits in two at the first ◆ (the split) and comes back together at the second ◆ (the
  merge). Path A is the top row between the two ◆; path B is the whole bottom row. The blocks before the split
  (`Pre`) feed both paths, and the blocks after the merge (`Post`) play the two mixed.
- `Left and right`: the signal splits at the ◆ and never comes back together. Path A (the rest of the top row) goes
  to the left output (`OUT L`), the bottom row to the right one (`OUT R`).

With `Two paths` and `Left and right` both rows show, however few blocks there are, the blocks can have empty places
between them, and each part of the chain with room has a `+` of its own.

![Left and right: OUT L and OUT R at the ends of the rows](images/04_dual.png)

The bar then names a block's part of the chain: `Pre · 1`, `Path A · 2`, `Path B · 6`, `Post · 1`, or with left
and right `Out L · 1` and `Out R · 3`. To move a block to the other path, drag it into a gap of that path or onto an
empty place there.

With `IN` selected, the knob cards show where the chain starts from (`Source`) and its `Level`
([Rows with their own input and output](#rows-with-their-own-input-and-output)). With a ◆ selected they show its
values:

- the split: `Balance A / B`, `Level A`, `Level B`;
- the merge: `Mix A / B`, `Pan A`, `Pan B`.

| Control | What it does |
|---|---|
| Tap `One path`, `Two paths` or `Left and right` | Choose it. |
| **MENU knob**: push (on `IN` or a ◆) | The next one of the three. |
| Tap a ◆ | Select the split or the merge: its three values show on the knob cards. |
| Drag a ◆ sideways | Move the split or the merge to another gap. The bar says, for example, `Split` `before slot 3`. |
| Drag the merge ◆ onto `OUT` | Change to `Left and right` (the bar says `let go to split the outputs left and right`). |
| **Knobs 1, 2, 3** | The values on the knob cards. |

What the values do:

- `Balance A / B`: how much of the guitar goes into each path. At 50 both get all of it; at 0 only path A, at 100
  only path B.
- `Level A`, `Level B`: the level sent into each path.
- `Mix A / B`: at 0 you hear only path A, at 100 only path B, at 50 both.
- `Pan A`, `Pan B`: where each path sits between left and right. 50 is the centre.

## Rows with their own input and output

*Experimental.*

![Four cables: row 1 ends in the FX send, row 2 starts from the FX return](images/04_lanes.png)

Each row of the chain can start and end somewhere of its own. The marks at the two ends of a row show where: a label
(`IN`, `RTN`, `AUX` at the left; `OUT`, `SND`, `OUT L`, `OUT R` at the right) is a jack of the pedal; a small ring is
a link to another row (the row goes on from the one above, starts at a split, or ends in a merge).

Tap a mark to select it, or turn the **MENU knob** to it. The bar says `Row 2 starts from` or `Row 1 ends in` and
shows the choices; the one in use is lit. Tap one to take it, or push the **MENU knob** for the next one.

- Where a row starts from: `Input` (the guitar input), `FX return` (the FX LOOP return jack), `Aux in` (the AUX IN
  jack). Row 2 can also follow the signal path: `Row 1` (it goes on from row 1, with one path) or `Split` (with two
  paths, or left and right).
- Where a row ends: `Output` (the L / R outputs) or `FX send` (the FX LOOP send jack). With two paths, row 2 can also
  end in the `Merge`.

Row 1's start is `IN`: selecting it shows the signal path in the bar, and its start on the knob cards. Row 1's end
shows only when row 1 does not go on into row 2.

The knob cards show:

- `Source` (a start) or `Destination` (an end): the same choices. Turn **Knob 1**, or tap the card for the next one.
- `Level`: the level of the row at that end, when that end is a jack.
- `Pan` (at `Output` only): where the row sits between left and right. 50 is the centre.

Some things this is for:

- **An amp between two halves of the chain (four cables).** Select the small ring at the start of row 2 and tap
  `FX return`. Row 1 now has an end of its own (`OUT`): select it and tap `FX send`. The guitar goes through row 1 to
  the send jack, and what comes back at the return jack goes through row 2 to the outputs. A chain of five blocks or
  fewer has no row 2 yet: tap `IN`, then `Two paths`, and tap `Output` for the end of row 2 as well.
- **A second instrument or a backing track with its own effects.** Give a row the start `Aux in`. While a row plays
  the AUX IN, that jack is no longer mixed straight into the outputs, and the row's own `Level` sets its volume:
  Settings › `Audio` › `Aux in level` ([`Audio`](12-global.md#audio)) is the volume of
  the straight way only, so a row plays the jack even with it at 0.
- **A separate feed**, for a second amp or a recorder: give a row the end `FX send`. **MASTER** changes the L / R
  outputs only, not the send.

The bar then names a block's place by its row: `Row 2 · 3`. While the rows have ends of their own, none of
`One path`, `Two paths` and `Left and right` is lit; tapping one links rows 1 and 2 the way it says again.

### The third row

![The third row beside the other two, its start selected](images/04_row3.png)

Tap `IN`, then `Third row`, for a third row of six places. The rows get lower and their blocks show their short kind
only. The third row starts as a path beside everything else: a copy of the signal taken at the start of row 1 and
mixed back in at the end of the chain (with left and right, it goes to both outputs). Its start is selected:
`Row 3 starts from` `Split`, `Input`, `FX return` or `Aux in`; its end can be the `Merge`, `Output` or `FX send`. Its
two ◆ work like the ones of two paths: A is the row it hangs on, B is the third row.

| Control | What it does |
|---|---|
| Tap `Third row` | Add the third row. Tap it again to take it away; it has to be empty first (`Row 3 still has blocks`). |
| Tap one of its ◆ | Select it. The split: `Balance A / B`, `Level A`, `Level B`. The merge: `Mix A / B`, `Pan A`, `Pan B`. On the next page (`1/2 ›`), `Position` and `Row` move it too. |
| Drag one of its ◆ | Move where the row is taken from or mixed back in: sideways along a row, up or down between row 1 and row 2. The bar says, for example, `Split · row 3` `from row 1, before slot 1`. |
| Tap one of its ends | Choose where it starts from or ends in, as for the other rows. |

The pedal says `Not possible here` when a place would send the row's signal back into itself.

An older waveod, and the pedal's original firmware, do not know rows with ends of their own: there such a preset
plays as its signal path alone.

## Tempo and volume

![Tempo and volume of preset 01A](images/04_tempo.png)

Tap the tempo and volume in the top bar (from the home screens, the chain or the tuner) to set the preset's tempo
and volume. The chain opens with `Tempo and volume of this preset` in the bar, and the two values in the top bar
stay amber while they show. Tap them again to go back to the block you had selected. Swiping to another preset keeps
them shown.

| Control | What it does |
|---|---|
| **Knob 1**, or drag its card | `Tempo`: the preset's tempo, in BPM. |
| **Knob 2**, or drag its card | `Volume`: the preset's volume. |
| Tap `Tap tempo`, or push the **MENU knob** | Tap the tempo: tap in time; from the second tap a message says it (`Tempo 120 BPM`). |
| Tap the tempo and volume in the top bar | Back to the block. |
| **MENU knob**: turn | Back to the blocks, with the white ring. |
| **Knob 3** | Nothing. |

With Settings › `Presets` › `Global tempo` on ([`Presets`](12-global.md#presets)), the effects follow the global
tempo: the `Tempo` card says `Global`, and its value is the preset's own, kept for when the global tempo is off.
waveod Studio changes the two values too, in its preset bar.

## Levels

![The levels of preset 01A while playing, with the amp selected](images/04_levels.png)

When a preset is too loud or too quiet, the levels screen shows which block to turn: what every block does to the
volume, all of them at once, while you play. Select a block on the chain and tap `Levels` in the bar under the
blocks. **EXIT** or **‹** goes back to the chain.

Play for a moment. Each step of the chain has a column, in the order the signal passes them: the blocks, under their
short kinds as on the chain, and `OUT` at the end, which is the preset's volume. A bar starts from the line in the
middle:

- up, in orange (`Adds`): the block makes the signal louder;
- down, in blue (`Takes away`): the block makes it quieter;
- a short grey dash on the line: the block changes it by less than half a dB;
- no bar and the kind in grey: the block is off.

The taller the bar, the larger the change. The numbers at the right are the scale in dB, `+12` at the top and `−12`
at the bottom; it grows to 18 or 24 dB when a block changes the level by more than that, and a bar that still does
not fit is cut, with a notch near its end.

A lighter band marks the selected column. Its name and its change are at the top right (`Brit 50JP` `+10.4 dB` in
the picture), and the line under the title has the level of the guitar coming in and of the preset going out, before
**MASTER** (`In −27.3 · Preset −18.5 dB`). With one path, the changes of all the columns add up to the difference
between the two.

The bars are the average of the last 3 seconds you played, so they move slowly. When you stop playing they stay as
they were, dimmed, and the line under the title starts with `Held`. Before you play anything it says `No signal`,
and the screen says `Play: the levels show while the guitar sounds`. After you turn a knob or switch a block here,
play again for a moment: the average starts again.

The knob cards change what you see without leaving the screen:

- the first one is the selected block's own volume knob, with the block's name in its corner (`Volume` on most
  effects); it is empty when the block has none, and on `OUT`;
- the third one is always the preset's volume, `Preset vol`, with what it does in dB in its corner (`−1.9 dB` at 40;
  50 changes nothing).

![A block before the amp: the line under the title says what its change does](images/04_levels_before.png)

A block's number is what the block does to the signal where it stands, and that is not always what it does to the
volume you hear. A drive, an amp or a capture that gets a louder signal mostly gets more distorted, not louder. So
when the selected block comes before one of them, the line under the title says it:
`Before Brit 50JP: more drive than volume`. From the last drive, amp or capture on, what a block adds or takes away
is what the volume gains or loses.

![Two paths: the blocks of each path side by side, and the merge selected](images/04_levels_paths.png)

With two paths, left and right, or rows with their own input and output, the columns of each part stand side by
side with its name under them (`Path A`, `Path B`, `Out L`, `Out R`, `Row 2`). Where two of them meet there is a
`MIX` column, named `Merge` at the top right: mixing two paths takes some level away from each, 3 dB in the picture.
The first knob card is then the merge's own value (`Mix A / B`). `OUT` also counts each row's output level and pan.

| Control | What it does |
|---|---|
| Tap a column | Select it. |
| Drag the first or the third knob card | Change its value. |
| **MENU knob**: turn | The next or the previous column; from the last one round to the first. |
| **MENU knob**: push | The selected block's screen ([A block's screen](05-editing-blocks.md#a-blocks-screen)); **EXIT** there comes back here. Nothing on `MIX` and `OUT`. |
| **Knob 1** | The selected block's volume knob; on `MIX`, the merge's value. Nothing when the first card is empty. |
| **Knob 3** | The preset's volume. |
| **EFX** | Turn the selected block on or off. Nothing on `MIX` and `OUT`. |
| **EXIT** or **‹** | Back to the chain, with the block you selected here. |
| **Knob 2**, **CTRL** | Nothing. |
| Other buttons, footswitches | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen)). |

waveod Studio shows the same levels: `Levels`, in its preset bar, puts these bars under the chain in the place of
the knobs, with each bar's number at its end. Click a column to select that block; the two knobs beside the bars
are the block's own volume and `Preset vol`. Click `Levels` again for the block's other knobs.

The screen takes a little processor time while it is open, and none when it is closed; the same goes for the
Studio's view. How it measures: [Levels](../levels.md).

## The model list

![The model list opened on an empty place](images/04_add.png)

This screen chooses the effect of a block, or of an empty place. Its title says which: `Add an effect` (an empty
place) or `Replace the effect` (a block), and the line under it the place (for example `Place 12`) and the effect
there now. It has three columns: the categories (`Favorites`, `Dynamics`, `Effects`, `Wah`, `Drive`, `Amp`...), the
types of the chosen category, and their effects. Open it by tapping an empty place or a block's effect name on the
chain, or with **CTRL** on a block's screen.

Tapping an effect loads it into the chain at once, so you hear it and can try one after another. Its values then
show on the knob cards, and the line above them says
`Tap a model to hear it in place. Going back keeps the last one you chose.` Before anything is loaded it says
`Tap a model to add it`, and the knob cards walk the lists instead (`Category`, `Type`, `Model`). Choosing another
effect replaces the block's effect and its settings; tapping the one already loaded changes nothing. **EXIT** keeps
the last one you loaded.

On the pedal's own amps and cabinets that line says the real gear they are based on instead, for example
`Based on: Marshall JCM800` for `Brit 800`. It follows the white ring, so turning the **MENU knob** reads the list
without loading anything. waveod Studio shows the same under each name, and its search finds an amp by it (`jcm800`).

![The model list opened for the amp of preset 01A](images/04_replace.png)

A ★ at the end of an effect's row means it has a default favorite: choosing it starts from that favorite's settings
([Favorites](#favorites)). In the `Clone` category, the pedal's own captures are under `Captures` and NAM captures
under NAM, with their rate (`44.1k` or `48k`) at the end of the row (see [NAM](../nam.md)). The pedal makes captures of your own amps and
pedals too: see [Capture](13-capture.md).

### How to rename or delete a NAM capture or an IR

1. In the model list, open the `Clone` category (captures and NAM) or `IR` (your own IRs).
2. Hold the one you want, or put the white ring on it and hold the **MENU knob**. `Rename` and `Delete` take the place
   of the knob cards.
3. Tap `Rename` for the name keyboard, or `Delete`, which turns into `Delete?`: tap it again to delete. **EXIT** closes
   them without changing anything.

The slot is empty from then on, for another capture or IR. The presets that use it stay as they are, but that block is
silent, and with it the sound that goes through it, until the slot is written again or the block is turned off or
changed. There is no undo: keep the file. An empty slot has no actions.

| Control | What it does |
|---|---|
| Tap a category | Show its types and effects. |
| Tap a type | Move the white ring to that type's first effect (it is not loaded). |
| Tap an effect | Load it into the block. |
| Drag a column up or down | Scroll it. |
| Tap the page button | The next three values of the loaded effect, then back to the first. |
| Drag a knob card | Change its value. |
| **MENU knob**: turn | Move the white ring through the effects of the category, without loading them. |
| **MENU knob**: push | Load the effect the white ring is on. |
| **Knobs 1, 2, 3** | With an effect loaded: its values. Before: **Knob 1** the category, **Knob 2** the type, **Knob 3** the effect (push the **MENU knob** to load it). |
| **EXIT** or **‹** | Back. The effect you loaded stays. |
| **EFX** | The chain. |
| **CTRL** | Nothing. |
| Other buttons, footswitches | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen)). |

### The cabinet follows the amp

Each of the pedal's own amps has a cabinet that goes with it: `TWD Deluxe` has `Prince 1x10`, `Dark Double` has
`Twin Verb 2x12`. With Settings › `Presets` › `Auto cab` on `On` (as the pedal comes), choosing an amp also puts
its cabinet in the `Cabinet` blocks after it. Because tapping an amp loads it, the cabinet changes with every amp
you try. The pedal's original firmware has this too, as Auto CAB Match.

- Only the cabinet changes. The block's settings (its level, its cuts, its microphones) stay as you left them.
- It changes every `Cabinet` block the amp's sound goes through, up to the next amp or `Clone` block. With
  [two paths](#two-paths-and-left-and-right), a cabinet on the other path stays as it is, and so does a cabinet
  after the merge when each path has an amp of its own. An amp before the split changes the cabinets of both paths.
- `IR` blocks never change, and no block is added: a chain without a `Cabinet` block stays without one.
- A cabinet you choose yourself stays until you choose an amp again.
- An amp that comes from a favorite counts as chosen.
- `Clone` blocks and amps that are not the pedal's own (installed from waveod Studio) have no cabinet of their own:
  choosing one changes no cabinet.

Set `Auto cab` to `Off` and the cabinets stay where they are, whatever amp you choose.

## Favorites

![Favorites, with a favorite's actions](images/04_favorites.png)

A favorite is a block saved with all its settings under a name of your own, ready to use in any preset. The pedal
keeps up to 128.

`Favorites` is the first entry of the category column of the model list (if you do not see it, drag the column
down). The favorites take the place of the types and effects. The list starts with the favorites of the block's own
kind. Each row shows the favorite's name, `Default` after it when it is its effect's default, and on the right its
effect, or `Missing` if that effect is not on the pedal. You can also save a block as a favorite from its screen
([How to save a block as a favorite](05-editing-blocks.md#how-to-save-a-block-as-a-favorite)).

| Control | What it does |
|---|---|
| Tap `Favorites` | Show the favorites. |
| Tap `Save as favorite` | Save the block as a new favorite: the name keyboard opens (`New favorite`) with the effect's name; tap `Done` or press **SAVE** (`Favorite saved: Brit 50JP`). Shown only when the block has an effect. |
| Tap a favorite | Load it into the block, settings and all. |
| Hold a favorite | Show its actions in place of the knob cards: `Rename`, `Update`, `Make default`, `Delete`. |
| Tap `Rename` | Give it another name on the name keyboard (`Rename favorite`). |
| Tap `Update` | Store the block as it is now in this favorite. Grey when the place has no effect yet. |
| Tap `Make default` | Make it its effect's default: choosing that effect anywhere starts from this favorite. Each effect has one default at most. On a default the action reads `Not default`. |
| Tap `Delete` | It turns into `Delete?`. Tap it again to delete the favorite. |
| **MENU knob**: turn | Move the white ring through the list. With the actions shown: through the actions. |
| **MENU knob**: push | Load the favorite, or do the action the white ring is on (when you let go). |
| **MENU knob**: hold | Show the actions of the favorite the white ring is on. |
| **Knobs 1, 2, 3** | With an effect loaded: its values. Before: **Knob 1** the category column, **Knob 2** the next or previous kind of effect in the list, **Knob 3** the favorite. |
| **EXIT** | Close the actions. Without them: back. |
| **EFX** | The chain. Nothing while the actions are shown. |

A name another favorite already has is asked about: the name keyboard says `Name taken · Done replaces it`, and
`Done` again replaces that favorite. With 128 favorites the pedal says `128 favorites already: delete one first`. A
favorite whose effect is missing cannot be loaded (`Brit 50JP: its model is not on the pedal`).

## Missing effects

An effect you add to the pedal from your computer can be removed again later. A preset that used it keeps the
block, but its name shows `Missing`. The block lets the sound through unchanged, so the rest of the preset works as
before.

You can leave it, remove it (drag it onto `Drop here to remove`), or give it another effect: select it and tap its
name in the bar, or press **CTRL** on its screen, and choose one. If the effect is put back on the pedal, the block
works again.
