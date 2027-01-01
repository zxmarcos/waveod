# Controls

The pedal has a big MENU encoder (with push), three endless knobs under the display, eight buttons (EXIT, EFX,
SAVE, DRUM, GLOBAL, CTRL, EXP, MENU push), four footswitches A-D and BANK up / down.

The navigation follows the usage-flow design (claude.ai/design, same project as the screens):

1. **Tap opens a block, tap steps on a footswitch.** A block on the home screen opens its edit screen; a card of the
   STOMP or SCENES tab is a footswitch: a tap does what stepping on it does (holding it opens its detail).
2. **Hold switches** on the home and edit screens. Holding a block grows a bar along its bottom; when it
   is full (0.5 s) the block switches on / off. Lifting the finger earlier cancels.
3. **On the chain, hold = drag.** On / off is the ON / OFF switch next to the name there.
4. **The knobs follow the screen.**
5. **‹ or EXIT go back one level.** Holding EXIT goes home from anywhere. Home is the tab of the footswitch mode
   (PRESET, STOMP or SCENES): going back or home never changes what the footswitches do.
6. **≡ and the mode on top.** ≡ opens MENU (CHAIN, TUNER, PRESETS, CONTROLS, LOOPER, DRUMS, GLOBAL EQ, GLOBAL);
   the mode button (its icon: PRESET house, STOMP, SCENES) opens a chooser of the three footswitch modes, and choosing
   one shows its tab. CHAIN and TUNER are main screens too (no way back); MENU is left when a place is chosen.
7. **Swipe the preset name** to change presets; **tap it** for the list of presets (PRESETS, below).

Main flow: PRESET → tap a block → EDIT → tap the model name → SELECT EFFECT (tap a model: it is loaded and heard at
once) → ‹ → EDIT → ‹ → PRESET.

**Favorites** (a block saved by name, its model and values, for any preset): ★ on EDIT saves the block (the name
keyboard, the model's name to start from; a name already used asks first: EXISTS · OK REPLACES, OK again
replaces it). In SELECT EFFECT the first category, ★ FAVORITES, lists them in one list (the browsed block's
category first, then by category and name), each with its model on the right (MISSING when it is not on the pedal) and
a star when it is its model's default; the first row, + SAVE THIS BLOCK, saves the block too. Tap a favorite =
into the block (or the empty slot), like a model. Hold it (or hold MENU) = its actions below: RENAME, UPDATE
(with this block's values), DEFAULT (the model's default on / off: choosing that model, here or from the Studio,
starts from the favorite's values; one per model, a star at the model's row) and DELETE (tap twice). There MENU
turns = the row (the action while they are shown), MENU = it (on release), EXIT closes the actions; with nothing
loaded knob 1 = category, knob 2 = the list's next category, knob 3 = row. Up to 128 favorites, kept apart from the
presets (a firmware update keeps them).

The top bar is 44 px: a row of buttons 36 px high (each taking taps over the bar's whole height, ~9 mm) and under
it a 4 px strip with the meters: IN, PRESET and OUT, as wide as each other (-48..0 dBFS of the converters, 2 dB per
segment, green / amber / red, with a falling peak marker; the output meter is what leaves the pedal, after the preset
level, MASTER and the tuner's mute, at the DAC's full scale: a sample of 1.0 in the chain is -6.8 dBFS there, as in
the original's output loop; PRESET is the preset's RMS over 300 ms after its level and with its spillover tails,
before the global EQ, the looper's POST loop, the drums, AUX IN and MASTER, on that scale with MASTER at 100 %:
`engine_stats.preset_rms`, measured where USB recording 3 / 4 is taken) and the DSP load on the right (the slowest audio block against the 1.45 ms the block lasts;
amber from 75 %, red from 90 %). MENU shows the same meters with their names and the DSP load in %. On the main
screens the row has ≡, the footswitch mode (framed on its own tab), the preset (number, name; swipe it sideways =
next / previous preset, tap = the PRESETS list) with a BPM / VOL button inside it (tempo and volume on the chain
screen, lit amber while they are shown; tap again = back to the block), the scene (C1-C4, see Scenes: always on the
CHAIN tab, on the PRESET / STOMP tabs while the scenes are in play, not on SCENES) and SAVE, lit while the preset has
unsaved changes; on the other screens ‹ and the screen's name, and on EDIT and MIC the scene at the right end. The
mode chooser and the scene menu also take MENU turns / press; EXIT closes them, the footswitches keep working.

At power-up the waveOD logo animates for about 2.5 s while the sound already runs; any control or touch skips it.

## Everywhere

| Control | Action |
|---|---|
| Footswitches A-D, BANK -/+ | What the preset assigns (see "Footswitches" below); factory presets: PRESET tab (preset mode) A-D = preset A-D of the bank (the active one again = the preset CTRL), STOMP tab (stomp mode) A-D = CTRL 1-4; BANK -/+ = previous / next bank (on the BANK screen while GLOBAL › PRESETS › BANK SELECT is WAIT, the factory setting). SCENES tab (scene mode): A-D = scenes 1-4, BANK -/+ as in the other modes. The other screens keep the mode of the last of these three tabs; a mode chosen there (pair, MIDI) keeps the screen and says so in a toast |
| Two footswitches together | Factory presets: A+B = tuner, C+D = looper, BANK- + BANK+ = the next mode (preset → stomp → scenes) |
| MASTER knob | Output volume (squared, like the stock firmware) |
| SAVE | Save screen (see below) |
| GLOBAL | Settings (see below) |
| EXIT | One level back; on CHAIN / TUNER: home (the footswitch mode's tab) |
| Hold EXIT | Home (the footswitch mode's tab) |
| EXP pedals | Their links in the preset (EXP 1A / 1B / 2, see "Pedals" below); pressing EXP 1 past its toe switch presses the toe key (factory: flips A / B) |
| EXP button | The links of EXP 1 (its current group); on the edit screen: what controls the parameter turned last (see "FROM WHERE") |
| Hold EXIT at power-up | Safe mode: the power-up preset is not loaded (an empty chain named SAFE MODE in its place) |

## Footswitches

Every preset has a table of links: for each footswitch mode (preset, stomp, scenes) and key (A, B, C, D, BANK-,
BANK+, the pairs A+B, B+C, C+D, BANK- + BANK+, and in preset mode the active preset's key again) what happens on a
press (run when the footswitch is released), on a long press, or while it is down (momentary). A key can have
several links; a pair runs its press when released (however long it was held, unless it has long press links:
those run once the pair is held 700 ms, and then nothing on release), its momentary links while both are down. Bank and preset steps repeat while held. A key the preset has no links on
(in that mode, for that kind of press) plays the global table instead (see "Global controls" below). The pedal
starts in the mode it was left in, however it was chosen (tab, EFX, the pair, MIDI; preset / stomp: the global
settings; scene mode: waveod's settings).
The EXP 2 jack's footswitches (EXT. FS 1 / 2, keys CK_EXT1 / CK_EXT2, when GLOBAL › EXP 2 JACK takes them) are keys
too, the same in every mode, with press, long press and while-down links like A-D; one without press links (in the
preset or the global table) runs its GLOBAL function when released, as the original does.

| Link | Action |
|---|---|
| Block | The block on while the key is on (or inverted: off while it is on), or, with Toggle, flipped by each press |
| Parameter | A parameter of a block at its ON value while the key is on, at its OFF value otherwise |
| Scene | Scene 1-4, the next or the previous one |
| Function | One of the functions below |

A key's block and parameter links share one state: a press flips it and they all follow (a drive on, the chorus off
and the delay's feedback up at once); a momentary link holds the ON side while the footswitch is down. The state
is read back from the first of them (the block's switch, or which value the parameter is nearer), so switching that
block elsewhere moves the key too. Removing a block removes its links; another effect in its place drops its
parameter links.

**Toggle.** A block's on and off link with Toggle on stands apart from that state: each press inverts its block as it is then, on or
off, whatever the key's other links do. Two toggles on one key swap two blocks that are not in step, and keep them
so. The others' state is read from the first link that is not a toggle; the LED and the card show the first link of
all, a toggle's block included. There is no momentary toggle and nothing to invert, so the screens hide Only while held and Reversed. It is the value 2 of the block
link's `arg` (`enum control_block` in fw/preset_format.h: on, reversed, toggle); firmware before protocol 28 plays it
as reversed.

**A footswitch's mode.** Each footswitch (A-D, BANK -/+) has a **MODE** per footswitch mode (preset, stomp,
scenes): **FREE** (free, the default) or **ALTERNATE** (alternate).

- FREE: its links as described above, PRESS, HOLD and WHILE HELD.
- ALTERNATE: two functions, FUNCTION 1 and FUNCTION 2, each a list of links. Holding the footswitch 2 s switches
  between them ("D: FUNCTION 2" / "D: FUNCTION 1"); letting it go before 2 s is a press however long it was held. Only
  PRESS links act: the key has no long press and no momentary links. Its HOLD and WHILE HELD links are kept
  (shown as HOLD · OFF, struck through in the Studio) and act again in FREE, and FUNCTION 2 is kept while the
  key is FREE. An empty FUNCTION 2 still switches: the key then does nothing until it is switched back.

The function a key plays stays across presets (a key FREE in a preset plays its links as they are there); changing
its mode starts it on FUNCTION 1. The global table has a mode per key, and a preset uses it unless it sets its own
(MODE: GLOBAL · ... on a preset). Where the mode is set: the key's links screen (CONTROLS › key, the MODE row; in
ALTERNATE the rows FUNCTION 1 · ..., + NEW LINK · FUNCTION 1, FUNCTION 2 · ..., + NEW LINK · FUNCTION 2), and the
Studio's controls editor, in the pedal's words (the key's Second function line: Same as every preset, Off in this preset,
On in this preset; then the rows Press and Second; the key's card says Hold: F2).
The destination screen offers no WHEN for an ALTERNATE key's links. The stomp cards and CONTROLS show the
function each key plays (F2). Stored in the table (chunk 11): FUNCTION 2's links as `when + 0x80`, the modes as one
byte per key after the labels (the mode's bit = ALTERNATE, the bit << 4 = set by the preset); earlier firmware drops
those links and reads every key as FREE.

AUTO OFF: an ALTERNATE key switched to FUNCTION 2 goes back to FUNCTION 1 by itself 5, 10, 15, 30 or 60 s after it was
last stepped on (or let go; held counts as in use), OFF = never. It is kept per key where the second function is decided:
the preset's table where it sets its own mode, else the global one's (CONTROLS › key, the AUTO OFF line, shown while
the key is ALTERNATE: a tap steps through the values; a preset that follows the global mode says so instead;
Studio's controls editor has the same line). Stored as one byte per key (an index of 0, 5, 10, 15, 30, 60 s) at the end
of chunk 11, after the second functions' names; earlier firmware stops before it and never switches back. The toast
is `A: first function`.

FUNCTION 2 has a card name and a LED colour of its own (the key's Second name and colour line, shown while the key
is ALTERNATE, on the pedal and in the Studio): the name its card shows while it plays ("" = from its links, with the
F2 mark either way), and the colour, where none (Same as 1st) is FUNCTION 1's; scene mode has its own, as for
FUNCTION 1. Per table like the first one's: the preset's second colour, else its first, else the global table's
second, else its first. Stored after the scene mode colours: a byte per key (`alt_colour`), a byte per key for scene
mode (`alt_scene_colour`), then {length, name} per key (`alt_label`); earlier firmware stops before them (one
colour and the first name for both functions), older presets read as none.

**When a press acts.** A press waits for the footswitch to be let go only when it has to: while it is down it may
still become a long press, a pair or the switch between functions. A footswitch with none of these (FREE, no
HOLD links, its own or the global table's, in no pair with links) acts as it is stepped
on; one in a pair with links (A + B the tuner, C + D the looper...) acts 180 ms after, unless the pair's other key
came. With the factory global table, preset mode's A-D also hold to their preset (HOLD), so they still act when
let go; a NOTHING on their HOLD group makes them act when stepped on.

Presets saved before the table (and the factory presets) get one from what the stock firmware stored: CTRL 1-4
become block links of their members, the preset CTRL the active key's links; in scene mode A-D recall scenes 1-4,
BANK -/+ step through the banks as in the other modes and the pairs are preset mode's. What is the factory presets' (preset
A-D, banks, the pairs, scene mode, the toe switch) is left to the global table. Such a preset keeps the stock fields
until its table is changed; from then on the table is saved instead (the stock editor's footswitch and CTRL
pages no longer act on the pedal).

| Function | Action |
|---|---|
| Preset A-D | Load that preset of the bank; the active one again runs its "preset again" links |
| Preset - / + , Bank - / + | Previous / next preset or bank; a bank on the BANK screen first while BANK SELECT is WAIT (below) |
| Banks (BANKS) | The BANK screen on the bank playing (the original's bank menu): BANK -/+ move through the banks, A-D load and close it |
| Tap | Tap tempo (40..300 BPM): the global tempo when it is on, otherwise the preset's; ignored while the tempo comes from a MIDI clock (GLOBAL › MIDI: TEMPO SOURCE) |
| Tuner | Tuner |
| EXP A/B | EXP 1 to the other group (its wah and volume blocks follow) |
| Mode | The next mode: preset → stomp → scenes → preset (the pedal starts in the mode it was left in) |
| Looper | The looper screen (below) |
| Drum machine | Start / stop; RHYTHM + / - the next / previous pattern |
| EQ profile 1-10, EQ profile - / + | waveod (codes 42..51, 40, 41): play that global EQ profile, or the previous / next one ([eq_profiles.md](eq_profiles.md)) |

### Pedals

The toe switch (EXP 1 TOE) is a key of its own, the same in every mode: by default it flips EXP 1 between
groups A and B. EXP 1A (EXP 1 while in group A), EXP 1B and EXP 2 have links of their own, also the same in every
mode:

| Pedal link | Action |
|---|---|
| Parameter | From its heel value to its toe value along a curve: LINEAR, SLOW (fine near the heel) or FAST (fine near the toe); any number of them on one pedal |
| Block, on when it moves | On as soon as the pedal leaves the heel, off after 0.5 s back at the heel (a wah that engages itself) |
| Block with the group | EXP 1A / 1B: on while EXP 1 is in that group, off in the other |

As the stock firmware, the wah and volume blocks of EXP 1's parameter links follow the group too. Parameters with
20 steps or more glide to each new position over about 12 ms (no zipper noise); switches and short ranges change
at once. Pedal moves and auto switching are not edits: the preset does not become EDITED and the scenes keep
their values. A preset from before the links gets its stock EXP targets (min at the heel, max at the toe).

### CONTROLS (CTRL on the PRESET, STOMP or SCENES tab)

The footswitches and the pedals drawn where they sit (A-D along the bottom, BANK − and BANK + above C and D, EXP 1
and EXP 2 over A and B), each card with its links in the mode shown, one line each (HOLD = on the long press; on EXP
1's card A / B = the group, TOE = the toe switch) and how many there are, its border in the key's colour. MENU
turns pick a card, MENU press (touch: tap) opens its links; EFX shows the next mode; EXIT or CTRL go back. The
pairs and the active preset's key are on the links screen (KEY). Below the cards, MIDI: the CCs that have links
(every mode), each with its first one; it opens the first CC's links (CC 1 when there is none: learn one on KEY).
Right of it, KNOBS: what the preset's three quick knobs turn; it opens the quick knobs' assignments (below). MIDI and
KNOBS are the last stops of the page's MENU turns; on the global table there is no KNOBS.

The button at the top right (or CTRL held; a press of CTRL still goes back) switches to the list view, which the
pedal then keeps (waveod's settings): a row per key, grouped (FOOTSWITCHES A-D and BANK −/+; PAIRS with the active
preset's key in preset mode; EXPRESSION: the toe switch, EXP 1A / 1B, EXP 2; MODULATORS; MIDI: the CCs that have
links; KNOBS), each with what it does in the mode shown, its first two links joined and +n for the others, grey
with a G tag when they are the global table's, NO LINKS when none, NOTHING (NO GLOBALS) when a NOTHING link keeps
the global ones out. MENU turns move the cursor over the rows, MENU press (or a tap) opens the key's links screen
(the pairs straight away, without KEY), EFX shows the next mode, dragging scrolls. On the global table the same,
without the active preset's key, the modulators and KNOBS.

A–D (right of C+D; in the list view a row under EXT FS 2; preset and stomp mode): a sheet that makes A-D scenes 1-4 in
the mode shown, on HOLD (PRESS stays) or on PRESS (what it did goes; HOLD stays), in this preset or in every preset
(on the global table only the latter; stored at once from a preset's map). An ALTERNATE key is made FREE. REMOVE takes
the scenes out; on the global table preset mode gets its preset links back.

A second page, CONTROLS · MODULATORS (on a preset only): a card per modulator, MOD 1-4, with its type and rate,
a small drawing of it playing and its first link (+n for the others); a card opens the modulators screen on it
(Modulators, below). MENU turns go on from KNOBS to MOD 1-4 and the page follows; swipe sideways or tap a page's
segment (along the bottom) for the other page.

### A key's links

The screen shows the mode the pedal is in, or the one CONTROLS showed (EFX: the next mode; the title says which).

| Row | Knob 1 | MENU press |
|---|---|---|
| KEY | key, then the toe switch, the pedals, EXT. FS 1 / 2 and MIDI CC 1..127 (the modulators: their own screen, below) | learn: the next footswitch pressed, pedal moved or MIDI CC received (EXIT stops) |
| CARD NAME | | keyboard (8 characters; empty = from the links) |
| COLOR | automatic (the first block's category, white for parameters) or a LED colour; scene mode keeps a colour of its own per key (scene_colour, automatic = cyan), preset and stomp mode share one | |
| a link (PRESS / HOLD / WHILE HELD, PEDAL, MIDI) | | where it goes (WHERE TO, below) |
| + NEW LINK | | a new one, on WHERE TO (dropped if left without a choice) |

MENU held (touch: hold the row) removes a link. A link shared by several modes (converted presets) becomes the
edited mode's own when it is opened. Touch: tap a row to select it, tap again = MENU press, drag it sideways =
knob 1.

### WHERE TO (where a link goes)

Laid out like the models screen: the destinations (the chain's blocks with their category's icon, then Scenes,
Functions and MIDI; a pedal: blocks and MIDI), what of it, and when. Picking a choice sets the link at once.

| Column | Footswitch | Pedal (EXP 1A / 1B / 2) | MIDI CC |
|---|---|---|---|
| 1 | blocks, Scenes, Functions, MIDI | blocks, MIDI | blocks, Scenes, Functions, MIDI |
| 2 | a block: TURN BLOCK ON, TURN BLOCK OFF, its parameters; the scenes 1-4, next, previous; NONE (REMOVE), then the functions; SEND CC, SEND PC | a block: ON WHEN MOVED, WITH THE GROUP (not EXP 2), its parameters; SEND CC | as a footswitch |
| 3 | PRESS, HOLD, WHILE DOWN (while down; not the toe switch) | the curve of a parameter or CC: LINEAR, SLOW, FAST | as a pedal |

NONE (REMOVE), the first of the functions, removes the link like MENU held: a key without links does nothing
(a pair still takes both footswitches, so neither runs alone).

Below, a parameter link's values: OFF / ON (a pedal: HEEL / TOE; a MIDI CC: AT 0 / AT 127) and when / the
curve. A MIDI out link has five: the CC or program number, the channel (1-16), when / the curve, and the CC's two
values (0 and 127 at first). Controls: MENU turns = the cursor through every choice, MENU press = take it, MENU held
= remove the link; knobs 1-2 = the values (MIDI out: number / channel; other links: destination / choice), knob 3 =
when / curve; EXIT = back. Touch: tap a destination, a choice or a when; drag a column to scroll; drag a value
sideways (a MIDI out CC's OFF / ON only this way).

### FROM WHERE (hold a parameter on the edit screen, or EXP there)

The footswitches and the pedals drawn like CONTROLS; the cards that already move the parameter are lit with their
values (A / B / TOE on EXP 1's card; HOLD = on the long press; PRESET / SCENES when not in stomp mode), the others
say how many links the key has already (IN USE: n). Press a footswitch (held = a link on the long press), move a
pedal, or tap a card: it gets a link to the parameter and WHERE TO opens on it for its values; tapping a lit card
opens its link. A footswitch gets it in stomp mode with OFF = the value now and ON = the other end of the range,
joining the key's other links (one press switches them together); a pedal sweeps the whole range, heel to toe, in
every mode. Pressing the toe switch learns the toe key; a pedal counts once it has moved a quarter of its range and
rested for 0.3 s, so a stomp on the toe switch is taken as the toe switch.

A MIDI CC received while the screen is shown links the parameter to that CC (every mode, the whole range from 0 to
127); the MIDI box below lights with it (CC n and its values).

Below: VALUE PER SCENE (tap or EFX: a scene parameter or the preset's, see Scenes), MIDI and the parameter (knob 1:
another of the block). MENU turns pick a card (MIDI last), MENU press = tap, MENU held (touch: hold) removes the
card's links to the parameter; EXIT or EXP = back.

### Modulators (CONTROLS › MODULATORS)

The preset's four modulators (an LFO, an envelope of the guitar, a step sequencer; docs/modulators.md) are keys
of the control table after the pedals, edited on their own screen, MODULATORS: a card of CONTROLS' second page, or any
modulator link opened elsewhere. Tabs MOD 1-4 (knob 2 / EFX / tap), a live drawing (the LFO's shape with the point
running along it, the sequence's steps, or the last seconds of the envelope and the random shapes), then TYPE, the
type's settings (SHAPE, SYNC, RATE, START PHASE / SENSITIVITY, ATTACK, RELEASE / SYNC,
RATE, STEPS, GLIDE and a row per step; knob 1 turns a value, MENU press steps it) and the links. Its
links are parameters of the chain's blocks only (WHERE TO offers nothing else), from MOD 0% to MOD 100% along a
curve, moved in the audio interrupt every block. Not on the global table.

### MIDI in the links

A MIDI control change is a key like the pedals, in every mode (not CC 0, bank select, and not 68 / 69, the tempo).
Its value moves its parameter links and MIDI out CCs (0..127 as heel..toe, along the curve); its blocks are on from
64 up (TURN BLOCK OFF: off), or, with Toggle on, inverted by each value from 64 up and left alone by lower ones (a
controller that only ever sends 127 switches at every press); its functions, scenes and program changes run from 64
up. A link can also wait for one exact value (below). A CC with links in the
preset does that instead of its fixed meaning (the table in the original's MIDI chart, CC 30 for the scenes...),
for that preset only.

A link of a MIDI CC with Only at one value on (`when` = `CW_VALUE`) acts only when the CC arrives with one value X
(0..127), each time it arrives: `CC 20 = 5`. The other values do nothing to it, and nothing is undone when they come.
At X a block goes on (Reversed: off; Toggle: flips), a parameter glides to one value, a MIDI out CC sends one value,
a program change, a scene or a function runs, an ADSR gets a tap. Several links of one CC can wait for different
values, beside links that follow all of them, so one CC number can pick between as
many commands as the table has room for (48 links in all, `CONTROL_MAX`). The fixed
meaning of a CC is replaced as with any other link: at every value, also those no link waits for.

In the format X is in the byte of `curve` (such a link has no curve) and nothing changes size, so links from before
it read and play as they did. Firmware from before it (protocol 29) and the original drop a link with that `when`, as
with a second function's: it never runs at the wrong value there, but a preset saved on that firmware loses it. A
waveod Studio from before it (0.6.0) drops it too when it saves the controls. The
Studio offers it to a pedal of protocol 30 on. On the pedal the value starts at the last one received from that CC; a 0 after
another value is a button let go and does not count.

The CC's own screen has the value too, on the pedal (the `CC value` card, knob 2) and in the Studio: All, as every link
is unless told otherwise, or one. It is the picked chip's, else that of all the CC's links (Several when they differ:
nothing is changed then). Before the CC has a link it is what its first one gets; on the pedal, with the cursor on `+`,
what the next one gets (the card has a `+`).

From a block's assign screen a CC that has links for one value to that block is told by its value: a value one of them
waits for removes it, another adds a link for that value. The 0 a button sends when let go is not taken for a second press.

A MIDI out link sends on both MIDI outputs (TRS and USB), on its own channel:
- from a footswitch, a CC is a state like a block: a press flips it (ON value, then OFF), WHILE DOWN holds it at ON
  while down, and with the key's blocks or parameters it follows them; the LED shows it. A program change is sent
  on every press;
- from a pedal or a MIDI CC, a CC sweeps from its HEEL / AT 0 value to its TOE / AT 127 value, sent when
  the value changes.
The state is what was sent last, forgotten when a preset loads (OFF until sent).

The edit screen names in each parameter's corner what moves it: SCENE, the first key or pedal ("+" when more),
or both.

## Global controls (GLOBAL › CONTROLS)

A second table of links, the pedal's own, kept apart from the presets (waveod's store). It holds what has nothing
to do with a preset's blocks: functions, scenes and MIDI out (CC / PC), for the same keys (footswitches, pairs, the
toe switch, the pedals, MIDI CCs) and modes. A key's group in a mode (its press and while-down links, or its long
press links) runs from the preset when the preset has a link there, otherwise from the global table. So a preset
that does nothing special with BANK + plays the global BANK +, and one with its own BANK + link plays only that.

At first the global table holds what the factory presets' footswitch functions do (preset mode A-D = preset A-D,
press and hold; BANK -/+ = bank; A + B tuner, C + D looper, BANK - + BANK + the next mode, in every mode; scene
mode A-D = scenes 1-4, BANK -/+ = bank as in the other modes; the toe switch = EXP A/B). A preset converted from the
stock fields leaves those groups to it when they are the factory ones (in the 240 factory presets everything but
stomp mode's CTRL 1-4 or TAP, the preset CTRL and the EXP targets), and gets a NOTHING link where its field is empty
but the global table has links. With the global table untouched every preset plays as before; changing it changes
every preset that has no link of its own on that key. Presets whose table was stored by waveod before the global
table keep all their links (their own, so the global table does not reach those keys).

GLOBAL CONTROLS is the CONTROLS screen on the global table (title GLOBAL CONTROLS): the same cards, links
screen and WHERE TO, without blocks (Scenes, Functions and MIDI only) and without the active preset's key. The table
is written to the flash when those screens are left. Removing a link there (MENU held, or NONE (REMOVE))
takes it out of every mode it is in, toast REMOVED IN EVERY MODE: C + D's looper goes from the pair in preset,
stomp and scene mode at once (on a preset a removal stays the edited mode's). There is no NOTHING link in the global
table: a key without links already does nothing; NOTHING belongs to a preset, where it keeps the global links out.
waveod Studio's controls editor does the same (Remove this action, at the top of the destination and last among the
Functions; a chip's × on the global table: from every mode, toast Removed in every mode).

In waveod Studio (Presets › Controls…, or Controls in the chain's bar) the editor follows these screens and their
words. On the left the footswitch map (the mode as Presets / Stomp / Scenes, A-D as cards with Not used, and N more,
Every preset and Hold: …; then Footswitches, Pairs, Expression, External switches and MIDI); on the right the picked
key's screen: its rows (Press and Hold, or Press and Second; Side A and Side B for expression pedal 1; Moves), each
with its actions as chips, Add an action, and a pill saying where they come from, Every preset / This preset /
Nothing here, which opens Same as every preset / Different in this preset / Nothing in this preset. Under the rows
the same hint as the pedal's, then Second function, Name and colour and, while the second function is on, Second
name and colour (Toe switch for expression pedal 1). Opening a
chip puts the action's destination in place of the map: Blocks (Turn it on and off or Change a knob; a pedal's On
when it moves / On with this side; Knob, Toggle (a pedal of protocol 28), Only while held, Reversed, Only at one value (a MIDI CC's, protocol 30), the two values and
the curve), Scenes,
Functions, Modulators and MIDI (Send a control change / Send a program change, Controller or Program, Channel,
Value when off / on, Sent or Curve). As on the pedal, a new action left without a choice goes, and an Every preset
chip opened becomes the preset's only if something is changed (the copy of its group is taken back otherwise).

On a preset, CONTROLS shows the global links that play there in grey ("(G)" on the MIDI bar); the links screen
lists them as GLOBAL · PRESS / HOLD rows: MENU press on one copies its group into the preset (to edit it
there), MENU held gives the group a NOTHING link instead (NOTHING (NO GLOBALS): the key does nothing there in this
preset; removing that link brings the global ones back). + NEW LINK on a key whose press group is the global
one copies the group first, so the new link joins it. A NOTHING link on a MIDI CC does not take the CC's fixed meaning
away.

## Footswitch LEDs

Each key's LED shows its press links in the active mode. A key with block or parameter links: lit while its state is
on, in the key's colour, else the first block's category colour (DYN / AMP / RVB cyan, FX / EQ green, WAH / VOL
magenta, DRV red, CAB / IR / Clone yellow, MOD / DLY blue), white for parameters only; off otherwise. TAP blinks yellow on the beat, preset A-D white on the active preset, BANK / preset steps white /
yellow, tuner and looper green, drums red, EXP A/B green on A and red on B, mode blue; in scene mode the active scene's key
in the key's scene mode colour (the preset's, else the global table's; automatic: cyan; the SCENES tab's card too),
the others off. A key with a colour of its own shows a function in that colour too wherever the function lights
the LED (TAP still blinks on the beat), except where the colour is a state: a preset key's white on the active
preset (preset and stomp mode share a key's colour, so a stomp colour would show there) and EXP A/B's two. A key playing its second function uses that function's colour (above). The EXP LED shows the EXP 1
group (green A, red B) everywhere. The tuner and any warning switch the key LEDs off; the looper screen shows the
looper on A and B (red recording, green playing, blue overdubbing, green blinking stopped, red blinking armed or
waiting for the drums' beat, off for 250 ms when the loop restarts), AUTO REC on D (cyan), reverse on BANK - (magenta)
and half speed on BANK + (yellow). The BANK screen: all six blink cyan together, the playing preset's key white.
Rest (Settings › Power, `ui/idle_plan.h`) switches every LED off, the EXP one too, until the next control. Standby
breathes all of them red (or leaves them off): the LEDs have no brightness, so they are switched every millisecond
(`breathe_on`, `leds_flush`). In standby only a press or a turn wakes, and is swallowed, footswitches too. Stage lock
takes every event but the footswitches'; MENU held ends it.

## After a crash

A fault or a stopped program restarts the pedal within about 1.5 s (3 s with interrupts off), with the outputs
silent meanwhile. After the restart a warning tells the preset, the block and the cause. When a block of the
power-up preset failed soon after the start-up, or the pedal failed twice in a row, that preset is not loaded
(SAFE MODE): pick another preset, or fix it with the editor.

## Quick knobs and EXP 1 (KNOBS on CONTROLS; hold a quick knob on the PRESET tab)

What the quick knobs turn and where EXP 1 starts, as the stock editor's preset settings. Holding a quick knob on the
PRESET tab opens this on its row. Rows and the knobs:

| Row | Knob 1 | Knob 2 | Knob 3 | MENU press |
|---|---|---|---|---|
| KNOB 1-3 | target: a block, BPM, volume | parameter | | next target |
| EXP 1 STARTS ON | A / B | | | flip |

Changes make the preset EDITED and are saved with it.

## Looper

Opened by the footswitch function LOOPER (factory presets: C+D). The screen: the state (red while recording or
overdubbing, green while playing) and the time, the loop's waveform (peaks on a -42..0 dB scale, brighter up to the
playback position, a white line there; while recording it spans 8 s and grows ahead of the recording; the last
overdub shows until it is undone), the levels and a card per footswitch. The footswitches belong to the looper there:

| Control | Action |
|---|---|
| A (press) | Record, then play, overdub, play...; with AUTO REC the recording (or overdub) waits for the guitar |
| B (press) / held | Stop / erase the loop |
| C (on release) | Undo / redo the last overdub (not when D joins it: that is C + D) |
| D (release) / held | AUTO REC on / off / SYNC on / off |
| BANK - / BANK + (press) | Reverse / half speed on / off |
| C + D, EXIT | Leave (the loop keeps playing) |
| Knob 1 / 3 | Record / playback level (100 / 100 = unity) |
| Knob 2 | PRE (mono, before the effects: the loop goes through them) / POST (stereo, after them); only while empty |
| MENU turn, or tap Samples | The samples sheet: with the looper empty load an own recording; with a loop save it (PRE only, first 4 s) |
| MENU press | Erase the loop (stopped) |
| SYNC / 1/2 / REV chips (touch, top right of the waveform) | The same three switches |

Up to 89 s (PRE) or 44 s (POST) with undo, which the stock firmware keeps on; the levels and the place are the
stock firmware's global settings.

**SYNC** (kept across restarts; the stock firmware clears it at its start). A loop closes on the nearest whole
number of beats, to the sample: pressed early, the recording goes on up to the beat (the state stays RECORDING);
pressed late, what was recorded past the beat is dropped and the loop plays on from there (closing into an
overdub keeps it as the overdub's start). The beat is the drum machine's while it plays, else the effects' tempo
(tap, MIDI clock, the preset's BPM). With the drums playing, recording from empty and playing from stopped wait for
their next beat (WAITING FOR THE BEAT, A blinking red); a press up to a quarter beat late (150 ms at most) counts from
the beat that passed, the guitar since then taken from a short pre-roll. The time line adds the loop's length in
beats. The loop stays with the drums for good: its passes are kept within half a sample of the beats.

**Half speed** (1/2, BANK + yellow) plays the loop an octave down and twice as long; **reverse** (REV, BANK -
magenta) plays it backwards from where it is. Both work while overdubbing (the overdub lands where it is heard, and
plays back an octave up / forwards when switched off). On a synced loop they switch on its next beat, so the loop
stays on the beat; otherwise at once. Erasing the loop switches both off. MIDI: CC 75 / 76 / 77 = reverse / half
speed / sync off (< 64) / on.

## Drum machine (DRUM)

The stock firmware's 100 patterns in 8 genres (Rock, Blues, Funk, Jazz, Pop, Electronic, World, Metronome) and
its sounds, taken from the base firmware when the update file is made (`tools/mkfw.py`). Like the original's screen:
the genres (STYLE) and the genre's patterns (RHYTHM) in two lists, the chosen one marked (green while playing), a
play / stop button with the bar's four beats (the first green), and the tempo / volume below.

| Control | Action |
|---|---|
| DRUM, MENU press, EFX | Start / stop |
| MENU turn | Pattern |
| Knob 1 | Genre |
| Knob 2 | Tempo; when it follows the effects' tempo, that tempo (the preset's, or the global one) |
| Knob 3 | Volume |
| CTRL | Follow the effects' tempo on / off (tap tempo then sets both) |
| EXIT | Back (the drums keep playing) |

Touch: tap a genre or a pattern to choose it, drag a list up / down to scroll it, the button = start / stop, tap
TEMPO = follow on / off, drag a value sideways. Pattern,
tempo, volume and following are the stock firmware's global settings.

**MY RHYTHMS** (waveod's, the last style): up to 20 patterns imported from MIDI files with waveod Studio (tab
Drums). The list shows the 20 places ("empty" for an empty one); MENU turns, RHYTHM + / − and a drag skip the empty
ones. Choosing one plays it instead of the bank's pattern (kept as a waveod setting, so the stock firmware keeps its
own choice) and sets the drums' tempo to the MIDI file's unless they follow the effects' tempo. A pattern made to
play once (a whole song) stops at its end: the button goes back to play, and play starts it from the beginning
again. The RHYTHM cell shows M1-M20 (ONCE for those). Choosing a pattern of the bank, from here, the footswitches,
MIDI or the stock editor, goes back to the bank. MIDI CC 94 values 100-119 choose M1-M20.

The 13 sounds of the bank: electronic kick, kick, side stick / click, electronic snare, clap, snare, closed hi-hat,
open hi-hat, crash, ride, splash, cowbell, tambourine (named from their spectra and from where the factory
patterns use them; 7, 10, 11 and 12 are in no factory pattern). There are no toms: the Studio leaves the toms of a
MIDI file out and says so.

## BANK (the bank screen)

The original's bank screen (0x0E): one bank at a time, laid out like the footswitches (as the STOMP tab): the bank's
four presets along the bottom over A-D (the active one amber, with * when edited), the banks BANK - / + go to above C
and D, the bank's number in the corner over A and B with the preset playing. Nothing loads until A-D choose.

Opened by BANK - / + (the functions Bank - / +) when GLOBAL › PRESETS › BANK SELECT is WAIT (record 0 +0x2D = 0, the
factory setting and the original's "Wait"; INSTANT = the original's "Initial": the same letter of the next bank loads
at once), on the bank before / after the one playing (wrapping 01 <-> 60), by the footswitch function BANKS on the
bank playing, and by MIDI CC 26-28 (from 64; below: back to the main screen).

| Control | Action |
|---|---|
| BANK - / + | The bank before / after; held, one every 200 ms (also the key that opened the screen) |
| A-D | Load that preset of the bank shown (on the press) and go back to where the screen was opened from |
| EXIT | Back, nothing loaded |
| MENU turn, knob 1 | The bank before / after |
| MENU press | The PRESETS list instead |
| MIDI CC 22 / 26, 23 / 27 | The bank after / before (the original's bank screen events) |

The footswitches belong to the screen while it is shown, in every footswitch mode. LEDs: all six blink cyan together
at 500 ms (FUN_80002694), the key of the preset playing white when its bank is shown; the letters on the cards blink
with them. Touch: tap a preset = load it and go back, tap the BANK - / + cards = the bank, swipe the corner sideways
= the next (to the left) / previous bank.

## PRESETS (the list of presets)

The 240 presets as 60 banks of four, a row per bank with A-D like the footswitches: the active preset amber (with
* when edited), the cursor framed, a mark on the right for where the five rows shown are.

Opened by a tap on the preset in the top bar or on the name on the PRESET tab, by PRESETS on the MENU screen and by
MENU on the BANK screen.

| Control | Action |
|---|---|
| MENU turn | Cursor |
| Knob 1 | Cursor a bank down / up |
| MENU press | Load the cursor's preset (the list stays) |
| BANK - / + | Cursor a bank down / up; nothing loads |
| A-D | Load that preset of the cursor's bank and close the list |
| CTRL | Delete the cursor's preset (asked first) |
| EXIT | Back |

The footswitches belong to the list while it is shown (in every footswitch mode), like the BANK screen:
BANK -/+ blink cyan, A-D are cyan with the active preset's key white. Touch: tap a preset = load it (the list
stays), hold it = delete it (asked first; the hold bar fills along its bottom), drag the list up / down = scroll it.
Loading another preset drops unsaved changes, as everywhere else.

Deleting asks over the list: the preset's number (red) and name, then "Its place becomes empty", or "Its unsaved
changes go too" (amber) for the active preset with changes; Cancel / Delete along the bottom. MENU press or Delete
deletes (model/rig.c rig_erase -> fw/presets.c presets_erase: the place is WMAP_EMPTY, a waveod record is dropped,
an original preset stays in the original's store); EXIT, CTRL or Cancel keep it; the footswitches load nothing
meanwhile and the bar's note leaves out "A to D load...". The active preset deleted is loaded again (empty, not
edited). A free place asks nothing ("01B is empty already"). The Studio deletes through 0x1F000029 (protocol 22).

## 01 Preset (tab PRESET, home)

The chain as blocks: in series one row; with parallel lanes (chain tab) the PRE blocks, lanes A and B stacked
between two dividers (split and merge; dual L/R has no merge), and the POST blocks. Below: number, name, amp and cab,
the bank's four presets as dots ("EDITED" when the preset has unsaved changes), and the three quick knobs.

| Control | Action |
|---|---|
| MENU turn | Previous / next preset |
| MENU press | CHAIN tab |
| EFX | The next footswitch mode: PRESET → STOMP → SCENES → PRESET (its tab) |
| Knobs 1-3 | Quick knobs: what the preset assigns (a block's parameter, the preset BPM or volume) |
| CTRL | CONTROLS: footswitches, pedals, MIDI and quick knobs (as on the STOMP and SCENES tabs) |

## 02 Stomp (tab STOMP)

One card per footswitch with its stomp mode links, placed like the footswitches on the pedal: A-D along the
bottom, BANK − and BANK + above C and D, the preset's number and name in the corner over A and B. The card shows
the key's name, or its first block ("+N" when it has more links), or the parameter it moves, or its scene or
function; lit (in the key's colour) while its state is on. Factory presets keep BANK -/+ as previous / next bank.
Tap a card = what the footswitch does (as stepping on it), hold it = its block's edit screen (no block: the key's links,
CONTROLS). EFX goes to the next mode (SCENES), MENU press
opens the CHAIN tab, CTRL the footswitches and pedals (CONTROLS); the knobs work as on the home screen.

GLOBAL › DISPLAY › STOMP SCREEN picks one of three views (the tab builds itself again when it changes):

- CARDS (factory): as above, with the pairs (A + B, B + C, C + D) on the line between the rows.
- CARDS + BADGES: the same under the chain's tiles on one line (the PRESET tab's strip, in chain order; tap = edit
  the block, hold = on/off), the cards' rows lower.
- CHAIN: the CHAIN tab's grid on top (its rows, the split and merge diamonds, each row's ends; tag over the effect's
  name, the tag alone with three rows), each block lit while on; below it A and B, and C / D in halves under
  BANK − / BANK + (as the SCENES tab's CHAIN + BANK), the pairs' line between the grid and the keys.

On CHAIN the chain only shows (no touch); the cards work as above.

## Scenes (tab SCENES, waveod's)

A scene is a state of the same preset: which blocks are on and the values of its scene parameters. Recalling one
switches blocks and sets values without reloading the chain (no gap in the sound; delay and reverb tails behave as
when a block is switched by hand) and does not count as an edit. Each preset has four; one without scenes has the
four equal to its blocks.

- **Editing is on the chain:** like snapshots on other pedals, a scene is edited where the sound is: the CHAIN tab
  and the block screens (EDIT, MIC). The scene button in the top bar (C1-C4) shows the active scene, amber while the
  scenes are in play (scene mode, a preset whose scenes differ, or a scene chosen in the scene menu since the preset
  was loaded): then the edits go to that scene. The block bar's ON / OFF shows it too (ON C2).
- **Scene menu (tap the scene button):** the four scenes with their names and blocks; tap one = it plays and edits
  go to it. COPY TO... then a scene = the active scene's blocks and scene values over it (CANCEL, EXIT or the
  source again = no copy); RENAME = the active scene's name (up to 10 characters; "SCENE n" when none); REVERT =
  the active scene as the stored preset has it (blocks and scene parameters added since keep theirs). Swipe the
  scene button sideways = previous / next scene. MENU turns / press work in the menu.
- **What a scene keeps:** while the scenes are in play, switching a block (touch, EFX, footswitch, CTRL, MIDI)
  changes the active scene only, and (KNOBS IN SCENE: AUTO, GLOBAL › PRESETS, the default) a parameter turned there
  becomes a scene parameter: the other scenes keep the value it had, the active one gets the new one (marked SCENE on
  the chain and edit screens). Pedals, footswitch parameter links, MIDI links and a pasted block never make one.
  To make a parameter the same in every scene again: hold it on the edit screen, VALUE PER SCENE (at the value it
  has now). With KNOBS IN SCENE: MANUAL, only the parameters marked there have values per scene. Up to 32 per preset.
  When full (AUTO), a further one takes the place of one with the same value in every scene, which is the preset's
  again; with none, a notice, and the parameter stays the preset's: it changes in every scene.
- **Saved with the preset:** SAVE stores the scenes and which one is active; loading the preset plays that one.
  The expression pedals move parameters without changing the scenes.
- **Tab SCENES (for playing):** the four scenes on A-D like the stomp tab's cards, with a mark per block of the chain
  (its colour when on in that scene); the active one lit. BANK − / + above C and D show what they do (factory: the bank before / after).
  The corner shows the preset and the active scene.
- **Touch:** tap a scene = recall it, hold it = edit it (the CHAIN tab in that scene); tap BANK − / + = step on that key. The knobs, MENU and CTRL work as on the PRESET tab; EFX goes to the next mode (PRESET).

MIDI CC 30 recalls a scene (values 0-3; unless the preset links CC 30, see MIDI in the links). MIDI CC 31 picks the
footswitch mode: 0 preset, 1 stomp, 2 scenes, 3-127 the next one (CC 29 is the original's: below 64 preset, from 64
stomp). Scenes exist only in waveod's preset format: the stock editor and the
stock firmware do not see them.

## 05 Chain (tab CHAIN)
After the design's 4.3" usage-flow v2: the 12 places of the chain are always on screen, a grid of 2 rows × 6
slots (empty ones show "+"), each block with its category's icon, the routing drawn as wires from IN to OUT.
Below the grid a bar with the selected block (ON / OFF, category and model with ›, its place, EDIT) or, for the
routing, the three modes, or tempo and volume (BPM / VOL in the top bar: BPM, VOLUME and TAP TEMPO); at the
bottom three parameters of the selection, with ‹ › for the other pages.

| Mode | Signal |
|---|---|
| SERIES | Row 1 left to right, then row 2 left to right |
| PARALLEL | Row 1 before the split (PRE), then lane A (row 1 between the split and the merge ◆) beside lane B (the whole row 2: the wire runs down the corridor between the rows, across row 2 and back up to the merge), mixed, then row 1 after the merge (POST) |
| DUAL L/R | PRE, then lane A (row 1 from the split to the end) to the left output and row 2 to the right one (no merge) |

- **Routing:** tap IN / OUT or a diamond; the bar shows SERIES / PARALLEL / DUAL L/R. Drag a diamond sideways:
  it snaps between the slots ("SPLIT BEFORE SLOT 3"); the merge dragged onto OUT separates the outputs (dual).
- **Split / merge parameters** (the bottom row with a diamond selected): split = BALANCE A/B (50 = both lanes
  full, towards an end the other lane fades), LEVEL A, LEVEL B; merge = MIX A/B (0 = only A, 100 = only B),
  PAN A, PAN B (50 = centre).
- **Add:** tap an empty slot (+): the models screen opens for it.
- **Move:** hold a block 0.28 s, or drag it, onto an empty slot; onto the middle of a block the two swap places
  ("SWAP PLACES WITH ..."); into the gap between two slots (or before the first / after the last of a row)
  it is inserted there ("SERIES · 3: BETWEEN ... AND ..."): it takes an empty slot beside the gap, else the blocks
  from the gap on move one slot on, up to the first empty slot of its lane (else the ones before the gap one
  slot back). While the finger is on a gap the grid shows the result. The blocks move only within their lane
  (series: the whole chain, row 1 going on in row 2; parallel: PRE, A, B, POST; dual: PRE, L, R) and the
  diamonds stay, so no block changes lane; a lane without an empty slot takes nothing (a red bar in the gap,
  "NO EMPTY SLOT IN THIS LANE"). At a diamond the side of it the finger is on picks the lane (the end of the
  left one or the start of the right one). The bar below the grid becomes a bin ("DRAG HERE TO
  DELETE · OUTSIDE CANCELS"): dropping there deletes the block; dropping elsewhere cancels.
- **Tap** selects, tapping the selected block again edits it; in the bar: ON / OFF, the model = models, EDIT.
| Control | Action |
|---|---|
| MENU turn | Select: IN, then the slots in signal order with the split and the merge where they are |
| Knobs 1-3 | The three parameters shown (a block's, the split's or the merge's) |
| MENU press | Edit the block (when let go); an empty slot: choose its effect; IN / a diamond: next mode; tempo and volume: tap tempo |
| MENU hold | Remove the block (instead of editing it) |
| EFX | Block on / off |
| CTRL | Models: replace the block's effect (an empty slot: choose one) |

The routing is saved with the preset (in bytes the stock firmware fills in itself when it loads a preset: it plays
the same blocks in series).

**Rows with ends of their own (experimental).** Each row has a mark at its left end (its source) and at its right
end (its destination): a pill for a jack (IN, RTN, AUX; OUT, OUT L / OUT R, SND), a ring for a link to another row
(row 2 going on from row 1, a split, a merge). Tapping one selects it ("Input · row 2"); the bottom row shows
SOURCE or DESTINATION (a list: what the mode says first, then the jacks), LEVEL, and PAN at the outputs. MENU turn
passes the ends too, row by row; MENU press on an end takes its next choice. The fourth chip of the routing bar,
ROW 3, adds a third row (the grid stands closer: three rows of smaller cells) taken from the start of row 1 and
mixed in at the end of the chain; its two diamonds drag sideways and between rows 1 and 2, and have the split's or
the merge's three parameters plus POSITION and ROW. A mode chip links rows 1 and 2 as the mode says again; none is
lit while they are not. A place that would make a loop is refused ("Not possible here"), and ROW 3 goes off only
when the row is empty ("Row 3 still has blocks"). A block's place reads "ROW 2 · 3" then. The rows' ends are
kept in waveod's own preset format only.
## 03 Edit

A strip with the chain's effects (the edited one ringed), the category and model with ▾, an ON / OFF switch,
and the parameters in rows of three; the active row has a bar in the category's colour. MENU turn picks the
active row (more than six parameters: pages, shown in the top bar), knobs 1-3 change its parameters, EFX
switches the block, CTRL opens the models, MENU press steps to the next row (on a Cab / IR block's mic rows: the MIC
screen), EXIT goes back. Loading another preset (footswitch, MIDI, the editor) closes the edit screen and the ones
about a block (models, MIC, FROM WHERE, the destination) back to the screen below them. Holding a parameter, or EXP (the row's
parameter turned last), opens FROM WHERE: a scene parameter, a pedal or a footswitch for it (see "FROM WHERE"); its
corner names what moves it.

## 06 Models (browse)

Three columns after the design: category (icon and name; scrolls with the finger), type (the library's
subgroup: Clean, Drive...) and model. Tapping a model loads it at once, so it can be heard; ‹ / EXIT keep it.
Opened on an empty slot the first load places the new block there, later ones replace it. Below, the three
parameters of the loaded effect, with ‹ › for the other pages; before anything is loaded, "TAP A MODEL TO
ADD IT TO ...".

Auto cab (GLOBAL › PRESETS › AUTO CAB, on as the pedal comes; `model/rig.c`): a block that gets an amp, by this
screen, a favorite, a pasted block or either editor, takes the amp's cabinet to the Cab blocks after it. The
library names one cabinet per amp of the original's (the entry's link id, an id of the IR directory). Every Cab
block the amp's signal passes changes, up to the next amp or Clone, following the routing: not a lane beside the
amp's, not the blocks after a merge of two amps. Only the cabinet changes: the block's knobs (level, cuts,
microphones) and its scene parameters stay. User IR blocks never change, nothing is inserted, a cabinet chosen by
hand stays until an amp is chosen again, and an amp without a cabinet of its own (waveod's blocks and modules, a
Clone) changes none. The stock firmware differs in four things: it goes by the chain order, a Clone does
not end an amp's cabinets there, it loads the cabinet's default values, and a block that becomes a Cab takes the
cabinet of the amp before it instead of the one asked for.

A category lists the original's effects, then waveod's own (built in, then the modules installed from waveod
Studio; docs/blocks.md). A preset block whose module is not installed shows as MISSING, keeps its knobs and lets
the signal through until the module is installed again.

| Control | Action |
|---|---|
| MENU turn | Model under the cursor (the whole category; the type follows) |
| MENU press | Load it |
| Knobs 1-3 | The three parameters shown; with nothing loaded yet: category / type / model |

## Save

SAVE opens the save screen with the current preset as destination. "EDITED" on the home screen (and a `*`
after the preset number in the save screen's title) means the preset has changes that are not saved; loading
another preset drops them.

| Control | Action |
|---|---|
| MENU turn / knob 1 | Destination preset |
| Knob 2, BANK up / down | Destination bank |
| Footswitch A-D | Letter in the destination bank |
| MENU press or SAVE | Save (the sound mutes for a moment) |
| CTRL | Name (keyboard) |
| EFX (or SWAP) | Swap: the edited preset goes to the destination and stays active there, the destination's preset goes to where it came from |
| EXIT | Cancel |

The screen shows what is stored at the destination now (factory, user or free). After saving, the destination
becomes the active preset and the one the pedal powers up on.

### Name

NAME (or CTRL) opens a keyboard with the preset's name (up to 17 characters: letters, digits, space,
`- . ' /`). Tap the keys; `abc` / `ABC` switches the case, holding DELETE clears the name. Without touch, MENU
turns move over the keys (knob 1 by rows) and MENU press types the selected one. OK or SAVE keep the name,
EXIT discards it; both return to the save screen, and the name is written with the preset.

## 04 Tuner (tab TUNER)

The TUNER card of the MENU screen, a footswitch link to TUNER (factory presets: A + B), or TUNER in the settings.
The note, its octave, a -50..+50 cent scale, the frequency and the deviation; green within 3 cents, and it stays
green until 6 cents off so the light does not blink at the threshold. The reference
(A4) and "MUTE" are under the scale. The output is muted unless "TUNER AUDIO" says otherwise. Any footswitch,
EXIT, MENU or GLOBAL goes back; the footswitch does nothing else (its release does not reach the screen below).

DISPLAY (GLOBAL › TUNER) or a tap on the scale switches between the needle and STROBE: two bands of stripes in
place of the scale that run right when the note is sharp and left when it is flat, 8 px per second per cent (the
lower band at half that speed, for the last cents), and stand still in tune. Kept in waveod's settings.

**Strummed.** With several open strings ringing and no single pitch, the screen shows six columns instead, E A D G B
E: each string's name, a mark on a vertical scale of -50..+50 cents (up is sharp; a pixel a cent) and the cents
under it, green within 3 cents and staying green until 6 cents off (no blink); a string that does not sound is
dim. Nothing to switch: one string plucked alone is a clear pitch, and the note comes back with its needle or
strobe. While two or more of the four lower strings still sound the six columns stay, so a strum that decays
unevenly (one string momentarily clear) does not flip back and forth. Standard tuning, against the A4 reference.
- Each string is read by its second partial, which is what the one-note view's period follows on a guitar: on a DI
  of open strings the strum showed every string within 1.2 cents of what the note view shows for it alone.
- The low strings' harmonics land on the B's and the high E's (the low E's sixth on the B; its eighth and the A's
  sixth on the high E) and pull them a little: a few tenths of a cent, over 1.5 in a tenth of the strums on
  synthetic strings. The same harmonics light the B and the high E columns when only low strings are played.
- A string over 65 cents from its pitch is not shown; a fretted chord shows whatever falls that near an open
  string.
- The low E and the A take about half a second to settle (their frames are the longest).

## Settings (GLOBAL)

Like the original's Global Settings: cards of three by two on two pages (a bar under them shows the page),
each a group of settings with its icon, its name and what it is set to; below them the selected card's
settings in three cells on the knobs, with ‹ › when it has more than three.

| Card | Settings (what MENU press opens) |
|---|---|
| IN / OUT | INPUT: ACOUSTIC / GUITAR / LINE (the analog input stage); IN LEVEL -20..+20 dB; CAB ON OUTPUTS: L AND R / L ONLY / R ONLY / NONE (outputs that get the Cab and User IR blocks); AUX IN LEVEL 0..100. Shared with the stock firmware |
| TUNER | TUNER (opens the tuner); A4 REFERENCE 430..450 Hz; TUNER AUDIO: MUTE / ON; DISPLAY: NEEDLE / STROBE (the tuner); SIX-STRING VIEW: ON (factory) / OFF, OFF leaves the six strings out and the tuner reads one note only, from the next time it opens (settings.tuner_mono, editor setting 43) |
| USB AUDIO | CHANNELS: 6 IN / 4 OUT (with the MIDI port) or 2 IN / 2 OUT, the computer sees the pedal again; REC LEVEL, PC RETURN, RECORDING 1 / 2, AUX IN REC (USB audio levels and what channels 1 / 2 record, docs/architecture.md, USB) |
| EXP PEDALS | EXP 1, EXP 2: the calibrated range, the bar where the pedal is now (a tap opens the calibration of that pedal); CALIBRATE (the calibration, below) |
| GLOBAL EQ | GLOBAL EQ on / off; BANDS (the EQ, below) |
| EXP 2 / EXT. FS | EXP 2 JACK: PEDAL / 1 FOOTSWITCH / 2 FOOTSWITCHES (as a footswitch input EXP 2 no longer moves its targets); EXT. FS 1 / 2: function of the jack's footswitches (same list as the preset footswitches), run when released by one without links in the control table |
| MIDI | INPUT: TRS ONLY / USB ONLY / TRS AND USB (where program and control changes are taken from); TRS / USB CHANNEL: OMNI / 1..16; TEMPO SOURCE: INTERNAL (taps, knobs) / TRS CLOCK / USB CLOCK / EXTERNAL CLOCK (only the MIDI clock) / INTERNAL + CLOCK; SEND CLOCK: OFF / TRS / USB / TRS AND USB (MIDI clock at the running tempo) |
| PRESETS | GLOBAL TEMPO: OFF / 40..300 BPM, when on the effects follow it instead of each preset's tempo (shared with the stock firmware); SPILLOVER: OFF / UP TO 2 s / 5 s / 10 s (factory) / 20 s, the delays and reverbs of the preset that was playing ring out after a preset change for at most that long (docs/spillover.md); KNOBS IN SCENE: AUTO (factory: a parameter turned while the scenes are in play gets a value per scene) / MANUAL (only those marked VALUE PER SCENE), see Scenes; CAB / IR ENGINE: WAVEOD / ORIGINAL, the engine of the Cab and User IR blocks, the preset reloads (docs/cab.md); BANK SELECT: WAIT (factory: BANK - / + open the BANK screen) / INSTANT (the next bank's preset with the same letter loads at once), record 0 +0x2D, shared with the stock firmware; AUTO CAB: ON (factory) / OFF, an amp chosen also sets its cabinet in the Cab blocks it plays through (06 Models, below), record 0 +0x11, the stock firmware's Auto CAB Match (editor setting 26) |
| CONTROLS | LINKS: opens CONTROLS on the global table (see "Global controls" above) |
| DISPLAY | BRIGHTNESS 10..100 %; TOUCH MARK: marker and coordinates under the finger; SCENE SCREEN: CARDS (factory) / CHAIN / CHAIN + BANK, the SCENES tab as the cards or as a map of the chain (its rows, joints and ends, each block lit while on, read only) over the four scene keys, with BANK - / + over C / D in halves on CHAIN + BANK; START-UP ANIMATION: ON (factory) / OFF, OFF shows the home screen at once at power-up, the controls live with it, from the next power-up (settings.boot_anim_off, editor setting 47); STOMP SCREEN: CARDS (factory) / CARDS + BADGES / CHAIN, the STOMP tab as the cards, the cards under the chain's tiles, or the CHAIN tab's grid, then the pairs' line and A, B and C / D in halves under BANK - / + (see 02 Stomp) |
| LATENCY | TEST: opens the latency test, with the last result |
| SYSTEM | DIAGNOSTICS: the panel (clock and the bootloader's, DSP load, watchdog, the last crash, touch, USB, MIDI, flash controller and last flash error); PROTECTION: a knob picks FAULT / HANG / HANG, NO IRQ, a tap on it runs it: the pedal restarts and tells what happened (saves the settings first; unsaved preset edits are lost); VERSION: git revision of the build |

MENU turns pick a card (the page follows), knobs 1-3 change its three settings shown, MENU press opens what
the card opens or shows its next three settings, EXIT or GLOBAL go back. By touch: tap a card to select it, tap
it again = MENU press (TUNER has both more settings and a screen: MENU press shows the settings, the tap opens the
tuner); swipe the cards sideways for the other page; tap a setting to open / step it, drag it
sideways to change it; ‹ › = the card's other settings. Changes apply at once and are written to the flash when
the screen is left (the stock firmware's settings record and waveod's own, see docs/architecture.md).

### Expression pedal calibration

EXP PEDALS › CALIBRATE, the original's steps with the pedal drawn as it moves: EXP 1 / EXP 2 on top, the pedal
(its treadle at the angle the pedal is at, the toe switch lit red while it is pressed), the steps with their
values and what to do, and below the pedal's whole travel (0..255) with the calibrated range, where it is now
(white) and the toe switch threshold (red).

1. CALIBRATE: lift the pedal all the way to the heel, NEXT;
2. push it all the way to the toe without pressing the switch, NEXT (SAVE on EXP 2); a range under 32 starts
   again from the heel;
3. EXP 1: press hard on the toe, through the switch, release, SAVE. The threshold is three quarters of the way
   from the toe to the strongest press; with no press past the toe (+8) the old threshold stays, or none (–) when
   it falls inside the new range.

Nothing changes until SAVE; EXIT during the steps leaves the calibration as it was. While the screen is shown the
pedals move nothing (no parameter, no A / B on the toe switch). MENU press = the button, MENU turns = EXP 1 /
EXP 2, knobs 1-3 = heel, toe and toe switch threshold one step at a time (at once), EXIT or GLOBAL = back; by
touch the button and EXP 1 / EXP 2. The values are written to the flash when the screen is left.
### Global EQ

The stock firmware's EQ after the effect chain: low cut, low shelf, bands 1-4, high shelf, high cut and the
level. The response on a graph from 20 Hz to 20 kHz and ±18 dB (lines at 50 Hz-10 kHz and ±6 / ±12 dB, the area
under the curve filled), with a handle per stage at its frequency and gain (a cut on the curve): L, LS, 1-4,
HS, H; amber for the selected stage, hollow when it is off. The level is in the graph's corner.

Behind the curve, FFT (on by default): the spectrum of what goes through the EQ, its input as a grey line and its
output as a grey area, from 0 dBFS at the top to -90 at the bottom (the edit screen's analyser: 4096 points, rising
at once and falling 30 dB per second). FLAT (hold it): every gain to 0 dB, both cuts off and the level to 50, the
frequencies, Qs and switches kept; it then reads UNDO, and a tap puts the EQ back as it was (until the next
change).

| Control | Action |
|---|---|
| MENU turn | Stage (L.CUT, L.SHF, B1-B4, H.SHF, H.CUT, LEVEL) |
| Knobs 1-3 | Frequency (accelerated) / Q / gain; the level on LEVEL |
| MENU press | Stage on / off |
| EFX | Whole EQ on / off |
| CTRL | FFT on / off |
| EXIT, GLOBAL | Back |

Touch: tap a stage or its handle to select it, hold a stage to switch it; drag a handle: sideways = frequency,
up / down = gain (a stage that is off comes on; the low cut at the far left and the high cut at the far right
are off); tap FFT / EQ ON / ON-OFF in the head, hold FLAT (UNDO: tap); drag a value sideways to turn its knob. The low cut at 19 Hz and the high cut at 20001 Hz read OFF, as on the stock editor.

## Touch

The display has a capacitive touch panel. Every touch action is a shortcut for a control above, so the pedal
works the same without it.

| Where | Gesture | Action |
|---|---|---|
| Top bar | Tap a tab | Show it |
| | Tap ‹ | Back (EXIT) |
| | Swipe the preset left / right, tap it | Next / previous preset, home screen |
| | Tap BPM / VOL | Tempo and volume on the chain screen (again = back to the block) |
| | Tap SAVE | Save screen |
| 01 Preset, blocks | Tap | Edit the block |
| | Hold | Block on / off (bar along the bottom) |
| 01 Preset, preset name | Swipe left / right | Next / previous preset |
| | Swipe up / down | Bank up / down |
| 01 Preset, quick knobs | Drag sideways or up / down | Turn the knob (200 px = whole range, right / up = more) |
| 02 Stomp, cards | Tap | Edit the block |
| | Hold | Block on / off |
| 05 Chain, slots | Tap a block | Select; tap the selected block again = edit |
| | Tap an empty slot | Choose its effect |
| | Hold or drag a block, drop | Move (onto a block: swap; into a gap: insert, the lane's blocks moving along); on the bar below the grid = delete; elsewhere = cancel |
| 05 Chain, IN / OUT, diamonds | Tap | Routing modes in the bar; a diamond: its parameters |
| | Drag a diamond sideways | Move the split / merge; the merge onto OUT = dual L/R |
| 05 Chain, bar | Tap ON-OFF / the model / EDIT | On-off / models / edit |
| | Tap TAP TEMPO (tempo and volume) | Tap tempo |
| 05 Chain, parameters | Drag sideways or up / down | Change it; ‹ › = other pages |
| 03 Edit, strip | Tap a block | Edit it instead |
| | Hold | That block on / off |
| 03 Edit, name row | Tap the model name / ON-OFF | Models / on-off |
| 03 Edit, parameters | Tap | Make the row active |
| | Drag sideways | Turn the knob |
| | Swipe up / down | Next / previous page |
| 06 Models | Tap a category / a type | Show it |
| | Tap a model | Load it (heard at once) |
| | Drag a column up / down | Scroll |
| | Drag a parameter sideways or up / down | Change it; ‹ › = other pages |
| Save | Tap SAVE / NAME / CANCEL, the < > buttons | Save, name, cancel, previous / next destination |
| Name | Tap the keys, hold DELETE | Type, clear the name |
| | Swipe sideways / up-down | Previous / next destination, bank |

The touch marker and the diagnostics are in the settings. Deleting a block by touch needs it carried to the bin,
so a stray touch cannot delete anything.

## Not decided yet

The encoder direction is assumed (clockwise = up); it is a
one-line change in `src/board/qme200/controls.c` if the pedal shows otherwise. The touch coordinates are used
as the controller reports them, like the stock firmware does; if the marker of GLOBAL does not follow the
finger, `SWAP_XY` / `MIRROR_X` / `MIRROR_Y` in `src/board/qme200/touch_gt911.c` fix it.
