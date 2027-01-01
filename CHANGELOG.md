# Changelog

waveod's versions (semantic versioning, see [docs/releasing.md](docs/releasing.md)).

## Unreleased

- waveod Studio: remote control from a phone. Turned on in **Pedal › Remote control**, the waveod apps for iPhone and
  Android control the pedal over your network: presets, stomps and scenes, footswitches and MIDI, in layouts you can
  change. Off until you turn it on, only for phones you pair, and it can run at login without the window
  (`python -m waveod_studio service run`). A device given full access can also do what Studio does, with firmware
  updates confirmed on the computer. See [Remote control](docs/remote.md).

- An effect module can have up to 32 parameters (it was 15). waveod Studio shows, edits and measures them all, and they
  work with scenes, pedals, MIDI, modulators and favorites like the others. The presets you have open and sound as they
  did, and the modules you have run as they are.
  A module with more than 15 parameters needs this firmware and this waveod Studio: on an older firmware the Studio
  asks for the update instead of installing it, and a preset that uses it, opened and saved there, loses the values
  past the 15th. See [Effect blocks](docs/blocks.md#more-than-15-parameters).

- waveod Studio, Effects: `Install modules…` also opens effect packages (`.wvfx`), one file with an effect and, when it
  has one, its editor for the Studio, which is kept on this computer and goes away when the effect is removed. The
  effect's page says who made it and which release it is. An effect that would take the place of another author's, or of
  a later release, is installed only if you tick `Install anyway`. The `.elf` files install as before. See
  [Effect packages](docs/wvfx_package.md).

- An effect module can bring its own screen for the pedal, opened from a button on the edit screen, as some of waveod's
  effects have. waveod Studio shows the same screen when the effect came in a `.wvfx`; if the effect also has an editor
  made for the Studio, a **Studio / Pedal** switch chooses. An older firmware plays such an effect with its knobs, and
  the Studio says so before installing it. If a screen stops the pedal, it starts again on the same preset, says whose
  screen failed and turns that screen off. See [A module with its own editor](docs/blocks.md#a-module-with-its-own-editor).

- waveod Studio, preset packs (`.wvpack`): an effect that came in an effect package takes its editor along. Whoever
  imports the pack gets it with the effect, or with `Keep its editor here` when the pedal has the effect already. An
  installed effect of another author with the same id is now named, instead of being called another version. Earlier
  versions of the Studio open these packs too, without the editors. See [Preset packs](docs/preset_pack.md).

- Fix: importing a preset pack with `Use the pack's version` ticked installed the effect and then stopped with an error,
  without storing the preset.

- waveod Studio, Effects: a module on the pedal made for a newer version of the module format no longer hides the
  others. It is listed with the reason and can be removed, and stays as it is when other modules are installed or
  removed.

- Settings has a new layout: the groups in a column at the left and the selected one's settings in a list beside it,
  one per row with its name and value in full, in place of large group cards on two pages with three settings at a
  time. Nothing has to be pushed to see the rest: the **MENU knob** walks through every setting, on into the next
  group; **Knob 1** changes the group, **Knobs 2** and **3** the value. A row with **›** opens a screen of its own.
  Twelve groups became eight: `Output EQ` and `Latency` are in `Audio` (it was `Input and output`), `Pedal 2 jack`
  and `Controls` in `Pedals` (it was `Expression pedals`), and `About` is a group like the others. See
  [Global settings](docs/manual/12-global.md).

- MIDI: an action of a MIDI CC can act `Only at one value`, such as CC 20 with value 5, instead of at every value. One
  CC number can so choose between many actions: blocks, knobs, scenes, functions, modulators and MIDI messages. The CC's
  own screen has it as `CC value`, `All` unless you choose one, on the pedal and in waveod Studio (it needs this
  firmware). The actions made before work as they did. Older firmware ignores the new ones, and a preset saved there
  loses them, as when waveod Studio 0.6.0 or earlier saves the controls.

- Fix: assigning a MIDI CC from a block with a button that sends 0 when you let go of it made the action and removed it
  again at once.

- Scenes home, `Chain + bank` view: a footswitch with a second function shows it (**F2**, its name and colour) while
  it plays it, and the card says what holding the footswitch does.

- Stomp home, `Chain` view: **BANK −**, **BANK +**, **C** and **D** now say what holding the footswitch does too, on a
  second line of the card (on **C** and **D** the name moves beside the letter, in smaller type when it needs to).

- The Stomp home screen can show the signal chain. Settings › `Display` › `Stomp screen` picks one of three views:
  `Cards` (as before, the factory setting), `Cards + badges` (the chain's blocks on one line under the top bar, as
  on the Presets home screen) or `Chain` (the chain drawn as on the chain screen, with each effect's name, what the
  pairs **A + B**, **B + C**, **C + D** do, then **A**, **B** and **C** / **D** cut in two under **BANK −** /
  **BANK +**). On `Chain` the chain only shows. Stored after the other settings (older records read as `Cards`);
  setting 51 for waveod Studio, which shows it in Global › Display. See
  [The Stomp screen's views](docs/manual/02-playing-live.md#the-stomp-screens-views).

- Scenes home, `Chain` and `Chain + bank` views: the chain map's **IN** end is as narrow as it should be (it came
  out as wide as **OUT L**, its width test reading past the end of the text). The map is now one piece shared with
  the Stomp home's `Chain` view.

- Footswitch second function: Auto off. An ALTERNATE footswitch switched to its second function goes back to the
  first by itself 5, 10, 15, 30 or 60 s after it was last used: stepped on, its card touched, or CTRL 1-4 from
  MIDI or an external footswitch (Off = stays until held). The line
  Auto off of the key's screen (and waveod Studio's controls editor) follows the second function's setting: the
  preset's own with On in this preset, every preset's with Same as every preset. Stored at the end of the control
  table (one byte per key), so earlier firmware reads the rest as before. See
  [The second function](docs/manual/07-controls.md#the-second-function).

- USB: the sound of a Samsung Galaxy Tab S9 FE no longer comes out distorted and out of tune, nor goes through the
  effects in 6-In 4-Out. Other devices that split audio frames between USB packets should gain from it too.

- The menu screen shows the firmware's version at the right end of its top bar (`Firmware: v0.6.0`).

- Custom themes: the pedal keeps up to eight, lists them after the built-in ones in Settings › `Display` › `Theme`
  and shows a theme from the computer without storing it (editor protocol 31). They are made in waveod Studio, not
  on the pedal; the Studio's editor for them is not in this version yet.
- The editor protocol can empty a user IR or any Clone slot (protocol 31).
- Three more themes: `Dark Rainbow`, a slate dark theme with a colour of its own on each footswitch, knob and menu
  card; `Rainbow`, on indigo, with coloured outlines as well and brighter blocks; and `Warm`, browns and tangerine
  with warm outlines. Settings › `Display` › `Theme`, and waveod Studio has their colours.


## v0.6.1

Hold a setting to go back to its saved value, and waveod Studio writes firmware on macOS.

- Settings: hold a setting's knob card for 2 seconds to put it back to its saved value, without stepping through
  every choice. See [the manual](docs/manual/12-global.md#going-back-to-the-saved-value).
- waveod Studio on macOS can write firmware: the pedal is seen again after it restarts into update mode, and the
  update's messages are no longer dropped. See [troubleshooting](docs/update_troubleshooting.md).
- waveod Studio names an update file by what it holds (`waveod v0.6.0`, `Sonicake V1.2.2`), no longer showing
  `V122` for a waveod file.
- The macOS app carries the version and a valid signature, and both interfaces keep settings in
  `~/Library/Application Support/waveodStudio`.
- waveod Studio now needs Python 3.11 or newer when run from the sources.
- For contributors: the Studio's tests run on Windows and macOS for every change (`python studio/run_tests.py`
  locally), and features start with a spec (`.specify/memory/constitution.md`, `specs/`).

- A `Power` card on a new third page of Settings, everything off as the pedal comes. `Rest after` turns the screen and
  the footswitch LEDs off with the sound playing on. `Standby after`, or the new `Standby` footswitch action, also
  mutes the pedal (unless told not to) and breathes the LEDs red; any control, footswitches too, only wakes it.
  `Screen turns off` moved here from `Display`. waveod Studio has the same settings. See
  [Rest, standby and stage lock](docs/manual/01-getting-around.md#rest-standby-and-stage-lock).
- `Hold time`: a footswitch's long press from 0.3 to 1.5 s (0.7 s as before).
- `Stage lock`: knobs, buttons and touch locked while the footswitches play on; hold the MENU knob to unlock.
- The screens' memory is 16 KB smaller, room for the above.

- `A–D` on the footswitch map: one tap makes A to D recall scenes 1 to 4, on a long press (a press keeps doing what it
  did) or on the press itself, in this preset or in every preset, and takes it out again. See
  [A to D as scene switches](docs/manual/07-controls.md#a-to-d-as-scene-switches).
- The looper buffer is 5 KB shorter, room for this. It still records 179 s, or 89 s in stereo.

- Looper samples, to work on a sound without playing: `Samples` on the looper screen (or a turn of the MENU knob)
  keeps up to three recordings of
  your own guitar, 4 seconds each. The looper's longest loop is a second shorter (89 s)
  to make room. See [Samples](docs/manual/10-looper.md#samples-your-own-recordings).


- waveod Studio on Linux: an AppImage, a `.deb` and a `.rpm` (x86-64), with the pedal's MIDI on ALSA. See
  [Linux](studio/README.md#linux).

- waveod Studio: a firmware write started while the Studio was still looking for the pedal waits for that search to
  free the MIDI port, instead of failing because the port is in use.

- USB: the pedal connects to computers where it was not recognised (Linux: `Cannot enable. Maybe the USB cable is
  bad?`), although the original firmware and the update mode worked on the same port. The start-up now turns the USB
  charger detector off and calibrates the transmitter, as the original does.

- Fix: changing from a preset that was too much for the processor could turn off every block of the next one, however
  light, and show `Too much for the processor` for it.

- A footswitch's name (`Name and colour`) shows on its card in Scenes mode too, and in Stomp mode also where it plays
  the actions of every preset. The Scenes cards stayed at `Scene 1` after naming the footswitch, on the pedal or in
  waveod Studio. A scene's own name still comes first.

- USB: the computer's volume for the pedal works on Linux, where the computer's sound was all but silent below full
  volume. The pedal now gives its USB volumes in dB (-60 to 0), as the USB audio class asks, instead of the
  original's 1 to 100.
  **On Windows, restart the computer once after this update** (Restart, not Shut down): until then Windows keeps the
  old volume range, and moving its volume for the pedal can silence the computer's sound.

- waveod Studio on macOS: writing the firmware to the pedal works. Through the bootloader it stopped at the first part
  of the file, and the pedal was not found again after restarting into update mode. The fast update takes seconds.

## v0.6.0

Captures made on the pedal itself, 33 Clone slots and Clone captures at a quarter of the processor time; `Levels`,
a screen that shows what every block does to the volume; firmware updates in seconds; a volume for every jack, ten
output EQ profiles and the Pro EQ block; the `Toggle` action, a name and a colour for a footswitch's second
function, the `PRESET` meter and a tuner that reads a bass; and fixes for the start-up pop, the power-up preset,
scenes, preset changes with trails and a MIDI cable loop.

- Captures on the pedal: connect an amp, a preamp or a drive pedal to the FX loop, and the pedal copies its sound into
  a Clone slot by itself, in about five minutes, with no PC. `Listen to` then switches between the device and its
  copy, with your guitar, to compare them. Menu › `Utilities` › `Capture`. See
  [Capture](docs/manual/13-capture.md).
- 33 Clone slots instead of 20, for NAM and Clone captures. The ones you have stay where they are. An older waveod or
  the original firmware does not show the new ones; they are still there when you come back.
- Clone captures (not NAM) take about a quarter of the processor time they took, on an engine of waveod's own: 5 %
  instead of 23 % for one of the original's captures, measured on the pedal. They are no longer the original's sound
  bit for bit; the difference is about 80 dB under the sound.
- The menu has two new cards: `Volumes`, the level of every jack, and `Utilities`, where the looper, the drum machine
  and the latency test now are, with the capture. The footswitches and buttons that open them are the same.

- `Levels`, a new screen that shows what every block does to the volume, all of them at once: one bar per block,
  up when it adds level and down when it takes level away, with the amount in dB. Play for a moment and the block
  that makes a preset too loud or too quiet stands out; knob 1 is then that block's level and knob 3 the preset's
  volume, without leaving the screen. Opened by the `Levels` pill of the chain screen. The looper is 0.19 s
  shorter to make room for it. waveod Studio shows the same bars under its chain, with the block's level knob and
  the preset's volume beside them: `Levels`, in the preset bar. See [Levels](docs/manual/04-chain.md#levels).

- `Toggle`, a new switch under a block's `Turn it on and off`. On a footswitch, a pair, a long press or an external
  footswitch, each press then flips that block, whatever the key's other actions do: two blocks on `Toggle`, one on
  and one off, swap at each press. On a MIDI control change, each value from 64 up flips the block and
  lower ones do nothing, so a controller that always sends 127 switches it at every press instead of every other one
  (#23). waveod Studio has it too, with a pedal on this waveod. Earlier versions play such an action as `Reversed`. See
  [Blocks](docs/manual/07-controls.md#blocks).

- No more pop from the pedal's own start-up as the screen lights. Switched on, the input converters take about a
  second and a half to settle, with jumps as large as full scale, and that went through the preset to the outputs
  (heard on the phones). Now inputs and outputs stay silent until the converters are at rest, 1.2 to 3 s
  after the sound starts (about 2 s on the pedal measured), and then fade in over 0.3 s. The pop at the very
  moment the pedal is switched on, with the screen still dark, is the pedal's analog section powering up: the
  original firmware has it too, and no firmware can remove it.

- waveod Studio's NAM screen also takes Clone capture files (`.tone`, `.clo`): the filter, saturation, filter model
  the Clone block plays. They are stored for a Clone that keeps the whole second filter, up to 1920 taps (43 ms),
  where the original Clone keeps 1024: a capture that includes a cabinet keeps its cabinet's tail. A capture that
  fits the original's room sounds the same on both. A capture made on another unit has its levels brought to the
  pedal's, so `Gain` 50 should drive it about as that unit did (an assumption about the two units' inputs, not
  measured yet). The slot reads "Clone capture, long IR"; on the original firmware it plays as an ordinary Clone
  capture. See [docs/clone_import.md](docs/clone_import.md).

- A `PRESET` meter shows how loud the preset is, apart from MASTER. The top bar's strip now has three level meters
  as wide as each other: `IN`, `PRESET` and `OUT`. `PRESET` is the preset's average level (RMS over 300 ms), with
  its volume and its delay and reverb tails, before the Output EQ and MASTER, so presets can be levelled against
  each other wherever MASTER stands; `OUT` stays what reaches the jacks. The menu screen's meters line names them
  `IN`, `PRESET`, `OUT`, `DSP` and `MEM` in every language, as waveod Studio's status bar does, which shows `PRESET`
  too (with a pedal on this waveod). See [The meters](docs/manual/01-getting-around.md#the-meters).

- Firmware updates take seconds instead of two minutes. A pedal that runs this waveod writes the update itself:
  waveod Studio sends only the parts of the file the pedal does not already have (the effects, cabinet IRs and
  factory presets rarely change), the pedal checks them and writes just what differs, then restarts.
  Measured on the pedal: a new version in 19 s instead of 113 s.
  The pedal shows `FIRMWARE UPDATE` with the progress meanwhile; the sound stops and a loop in the looper is lost,
  as with any update. The part of the pedal that installs updates (the bootloader) is never written, and the
  original way of updating still works and is used by itself whenever the new one cannot be (the first update to
  this version, a file of the original firmware, a failure): if the power goes while the pedal writes, it comes up
  waiting for an update, as before. See [docs/update.md](docs/update.md).

- A footswitch's second function has a name and a colour of its own. While `Second function` is on, the
  footswitch's screen has a `Second name and colour` line: the name its card shows and the colour of its light
  while the second function plays, so the light tells which function the footswitch is on. Without a colour
  (`Same as 1st`) it keeps the first function's, as before; Scenes mode has its own, as for the first function. Also
  in waveod Studio (a pedal on an older waveod does not keep them). A preset saved with them still loads on an
  older waveod, where the second function has the first one's colour and no name of its own.
- The colour you give a footswitch is also its light when it has a job (`Tap tempo`, the tuner, the looper, a
  bank step...) instead of a block; before, only its card took it and the light kept the job's colour. `Tap tempo`
  still blinks in time. The lights that say a state keep their colours: a preset's footswitch is white on the
  preset that plays, and `Pedal side A/B` is green or red.
- Fixed: the pedal powered up on the last preset saved instead of the one it was left on. The preset that plays
  is now remembered once it has played for 3 seconds, however it was chosen (on the pedal, over MIDI or from
  waveod Studio). Changing a global setting after a save could also send the next power-up back to the preset the
  pedal had started on.
- Fixed: in a preset with many scene knobs, a knob could change in all four scenes. A preset has room for 32, and a
  Cab block alone can take 12 of them, most with the same value in every scene. When they are full, a knob turned in a
  scene now takes the place of one that is the same in the four, without changing the sound. If there is none, waveod
  Studio also says that the knob changes in every scene; before, only the pedal's screen did.
- Fixed: in waveod Studio, the mouse wheel moved a reverb's `Time` a whole second per notch (#38). Knobs that go from
  very small to very large values (the times and filters of waveod's own effects) now move in proportion to where they
  are, with the wheel and dragged: about 0.1 s per notch at 3 s. Shift still moves one step at a time.
- Fixed: in waveod Studio, a scene knob's `=` and `C` buttons hid most of its name. The name now has its line to
  itself, and the scenes are easier to read: each tick around the dial carries its scene's name (`C1`, `C2`...; the
  scene that plays is where the pointer is), and pointing at `C`, now at the foot of the dial, shows the four values.
  In place of `=`, pointing at the knob's card offers `Same in every scene`.
- Fixed: a preset with the `Supero 2 OD` amp could go silent and leave the whole pedal silent, whatever preset came next,
  until it was switched off and on (#35). It happened when a preset was loaded with the amp's `Tone 1` at 46: the original's
  own arithmetic makes the amp unstable there, and its sound grew without end. At a few other Tones
  (`Supero 2 CL` too) the amp lost its sound after some time of playing. `Calif Bass` had the same fault at
  a few rare settings, after some seconds, and some Bog and Calif amps after half an hour. All now stay stable, and sound as before at every other setting. And should any
  effect ever run away like that, the pedal now silences it and starts the preset again by itself.
- Fixed: changing presets while a delay or reverb rang on (`Trails`) could show `Too much for the processor` and turn
  off every block of the new preset, even with both presets well within the processor (two at 60 % could do it).
  A tail that does not fit beside the new preset is now only cut, and the new preset plays on (issue #35).
- Changing between heavy presets no longer clicks because both play at once: the pedal measures the new preset before it
  plays and first fades out what does not fit beside it, the old amp or, if need be, its delay and reverb tail too.
- Fixed: the actions for every preset could fail to be stored when the table was full (48 MIDI actions and six
  card names of 8 characters).
- Fixed: an `Only while held` action on a scene footswitch did nothing in Scenes mode. Stepping on the footswitch
  recalls its scene, which put the block or parameter back as the scene had it; worse, the action's value was
  written into the scene that had been playing and the preset counted as modified. What an `Only while held` action
  holds now stays while the footswitch is down, whatever scene is recalled meanwhile (by that footswitch, another
  one or MIDI); lifting the foot puts the block, or a knob that changes with the scenes, back as the scene playing
  has it. It is never written into a scene or makes the preset modified.
- A cable from MIDI OUT back to MIDI IN no longer freezes the pedal. Every message received is passed on to the
  outputs (MIDI thru), so with such a cable a message went round for ever, acting again on each trip, and each
  MIDI out link it reached added one more. The pedal now notices the loop (it sends a short SysEx of its own on the
  TRS output when a message it just sent comes in, and sees it come back) and, while the cable is there, passes on
  nothing it receives on TRS: a message sent by a MIDI out link comes back and plays the pedal's own MIDI links
  once, which is what the cable is for. Links that answer each other round the cable end after 8 trips. Without
  such a cable the thru is as before. Also, a MIDI clock received is no longer passed on to an output the pedal
  sends its own clock on.
- The tuner reads a bass: one note from 25 Hz up, below a five-string's low B (it stopped at 52 Hz, so a bass's low E
  showed nothing). Only the notes under 52 Hz take a little longer to show, about 75 to 90 ms instead of 50; every other
  note reads as before, and the six-string view works as before (to tune a bass, turn it off: a bass string's
  harmonics can bring it up). See [docs/tuner_low.md](docs/tuner_low.md).
- Volumes for every jack: Settings › `Input and output` › `Volumes` (tap the group again) shows every jack's level
  in one place. `Input` and `Aux in` are the `Input level` and `Aux in level` settings themselves; the FX return,
  Out L, Out R and FX send get a volume of their own, 0 to 100 (100 is the jack as it comes, 50 is −12 dB). They
  work with the plain I/O, where the FX loop jacks are the FX Loop block's, and with the expanded I/O,
  where rows of the chain start or end at the FX return, the FX send or the aux in; the screen says which, and tags
  the jack a row uses. The bar at the top chooses what the **MASTER** knob turns: `L = R` (as the pedal comes, Out L
  and Out R both at the knob's level), `L + R` (each output also at its volume, the knob keeping the ratio between
  them), or `L`, `R` or `Send` alone, the other outputs then following only their volume on the screen. Changing it moves no output: an output leaving the knob keeps its level as its volume, and the knob waits
  (`MASTER held at 65`, `Turn MASTER to 65 to take over.`) until it is turned to the level of the output it takes, also after the pedal
  is switched off and on. Also in waveod Studio, Global › `Volumes`, where an output MASTER alone sets shows the
  knob's level, grey (`MASTER sets it`); a pedal on an older waveod has no such section. See [docs/io_volume.md](docs/io_volume.md).
- Ten output EQ profiles, and the outputs the EQ is on. Each profile is a whole EQ with a name (for the PA, the
  headphones, a room); the chip at the top left of the EQ screen, or **SAVE**, opens them: play one, `Rename` it
  or `Copy to...` another. The profiles are global, not per preset. The footswitch and MIDI functions
  `EQ profile 1` to `EQ profile 10`, `EQ profile +` and `EQ profile −` switch from the floor. `Outputs` puts the EQ
  on `L`, `R` and/or `Send` (`L + R` as before); EQ on the send is only recommended when it is used as an output,
  and the screen says so. Every change of the EQ now glides instead of jumping, so a profile can be switched while
  playing; held still on `L + R` the EQ is the original's, bit for bit. Also in waveod Studio, Global ›
  `Output EQ`; the Studio offers the EQ profile functions only to a pedal that has them. See
  [docs/eq_profiles.md](docs/eq_profiles.md).
- Pro EQ, a new effect in EQ: the global EQ as a block you can put anywhere in the chain. The same low cut, low
  shelf, four bands, high shelf, high cut and level, with the same filters. A block has 15 knobs, so the Q is fixed
  at 0.71 (the global EQ's default); the cuts read `Off` at their far end and a band at 0 dB is left out. It comes
  with the firmware.
- waveod Studio: a new version of the app could open with the previous one's page, kept in the window's cache,
  and miss its new screens. The cache is now emptied whenever the page changes.
- The **ADSR** has a new mode, **Pick**: like One shot, but every note you pick on the guitar over `Pick level`
  (-40 dB) plays its shape, whatever the note does after (an "auto whammy" that always lands in the same place);
  footswitch and MIDI triggers still play it too. In waveod Studio too. Older builds read an ADSR in Pick mode as
  While held, so the Studio does not offer Pick to them.
- waveod Studio: the pedal's presets as a list beside the chain, bank by bank, so another preset is one click away
  while you edit. The button at the left of the preset bar shows and hides it (hidden at first). A click loads the
  preset, asking first about unsaved edits, and the list follows the pedal when a footswitch changes the preset.
- waveod Studio: a knob's value can be typed. Double-click the value, type the number (`2.5k` for thousands, with a
  comma or a point) and press Enter; out of range, it goes to the nearest end, and Escape leaves it as it was.
  A double click on the dial itself still resets it.
- waveod Studio imports the original firmware's presets: **Import…** also takes the `.prst` files the original
  editor exports. Before anything is written it lists each block of the preset and what plays there on this pedal:
  the same effect, the menu's first effect with its default values when the pedal has no such effect, or nothing;
  the blocks that play a Clone capture or a user IR are marked, since they play what this pedal holds in that slot.
  Name, style, volume, BPM, the chain, every knob, the quick knobs, EXP, CTRL and the footswitch functions come
  across; the chain is in series, as on the original. A file that is not such a preset, or a damaged one, is
  refused with a message. See [docs/native_presets.md](docs/native_presets.md).
- Everything the new screens set can be reached without the touchscreen: hold the MENU knob on a settings group to
  open its screen (Tuner, and `Input and output` for the volumes; a push still shows its next settings); on
  `Volumes` the MENU knob also stops on what MASTER turns (push it, or turn knob 1, to change it); on the output EQ
  it stops on the profile chip after Level (push it for the profiles).
- The start-up animation can be turned off: `Settings` › `Display` › `Start-up animation` (the group's third page; in
  waveod Studio, `Settings` › `Display`). On `Off` the pedal starts on the home screen at once, with the
  footswitches and the other controls working from the first moment, about 3 seconds sooner. The sound was there
  from the start already and still is. It takes effect the next time the pedal is switched on.

## v0.5.0

A new look on the pedal and in waveod Studio, with colour themes; presets that can be deleted, Auto cab and the
Auto Swell effect; two NAM blocks in a preset; the Studio's controls editor playing live, wvlib and TONE3000;
the overclock, the CPU temperature guard and MIDI clock out; and a set of footswitch, looper and save fixes.

- A new interface on the pedal. Every screen is drawn again: filled shapes on the dark ground instead of frames,
  amber only for what is active, sentence case and plain words, and bigger small type (labels 14 px, tags 15, body
  16) that reads better from standing height. The top bar has round buttons, the mode by its name, BPM, Vol and the
  scene as pills, a dot on Save while the preset has unsaved changes, and the meters as a thin strip along its edge.
  The Preset home shows the chain as tiles, what A to D load and the three quick knobs as cards; the Stomp home a
  card per footswitch, with what a hold does; the Scenes home each scene with its blocks. The **EFFECTS** button now
  opens the chain from almost every screen; the mode changes as before with **BANK −** and **BANK +** together, the
  top bar's mode button or MIDI. The external footswitches are called `External 1` and `External 2`.
- Controls on the pedal, in the new look: the footswitch map has Presets, Stomp and Scenes buttons for the mode it
  shows, a card per footswitch with its first action and its hold, and the pairs as chips under their two
  footswitches. A footswitch's screen lists its actions by kind of press (`Press`, `Hold`, `Second`), each group
  saying where its actions come from: every preset, `This preset` or `Nothing here`, changed with a tap. An
  expression pedal's screen shows each action's heel-to-toe range with the pedal's position on it. Choosing where
  an action goes shows the chain's blocks as a strip, then scenes, functions, modulators and MIDI. Looking at an
  action of every preset no longer copies it into the preset, and an action removed stays removed. Experimental:
  on the chain, **CTRL** with a block selected links it to the footswitch you step on next (on and off in Stomp
  mode), or to a pedal or a MIDI CC; the same footswitch again removes the link.
- Colour themes: Settings › `Display` › `Theme` chooses `Dark` (as the pedal comes), `Midnight` (a blue-black
  ground with blue for what is active), `Carbon` (black and white, colour only in the blocks) or `Light` (white
  cards on a light ground, the blocks' colours remade for it). It changes at once.
- The Scenes home can show the chain: Settings › `Display` › `Scenes screen` set to `Chain` draws a small map of the
  chain over the four scenes, each block lit in its colour while it is on and following the scene that plays;
  `Chain + bank` also puts **BANK −** and **BANK +** over scenes 3 and 4, like the footswitches. `Cards` (as the
  pedal comes) is the screen as it was. waveod Studio has it in Settings › Display when the pedal reports it.
- A MEM meter shows how full the effects' memory is for the preset that plays (the fullest of its pools: code,
  constants, state, buffers): grey, next to DSP in the top bar's meters, and on the Menu screen as `DSP n%  MEM n%`.
- Two NAM blocks fit in a preset: the effects' state memory grows from 192 to 272 KB. The old Split, Path B and
  Merge modules for the original firmware are gone (the chain's own routing replaced them); a preset that still
  has one plays it as a missing block that passes the signal on.
- waveod Studio's status bar shows what the pedal's top bar does: IN and OUT meters, the DSP load, the CPU's
  temperature and clock, and MEM (amber from 75 %, red from 90 %). Needs a pedal whose waveod sends them
  (protocol 21); MEM hides on one that does not report it.
- waveod Studio's Effects tab browses wvlib, the community's library of effect modules: search, menu filters, an
  effect's page, Install, and Install and try (writes the module to the pedal and drops it into the edited preset).
  Contributed by Pedro Camargo (#21).
- The user manual (docs/manual) is written again for the new screens, in English and Portuguese, with every
  picture taken again.
- For developers: `waveod-sim window` opens the pedal's screen in a window on Windows and runs the firmware at real
  speed (the mouse is the touch screen, the keyboard the footswitches, buttons, knobs and pedals; F12 saves a
  picture); `waveod-sim.bat` builds the simulator and opens it.
- waveod Studio has the pedal's new look: the same colours, typeface (Barlow Semi Condensed) and words as the
  pedal's screens, on every tab, sheet and question. The pedal's four themes (Dark, Midnight, Carbon, Light) are
  picked with the sun / moon button by the language and kept between sessions. The GRID tab is now `Chain` and
  GLOBAL is `Settings`; the model browser lists the categories, then a category's models. Reamp, the volume
  levelling and the README's pictures follow it. `studio/DESIGN.md` describes the system.
- waveod Studio, editing the sound:
  - A parameter a modulator moves shows it on its knob: a thin arc over the range the modulator sweeps, and the
    pointer follows the value the pedal plays now (read ten times a second, so a fast LFO looks sampled).
  - The Chain tab marks the blocks that change from scene to scene, with four small bars (C1 to C4, lit where the
    block is on). A selected block that is on in some scenes and off in others shows which, and `Same in every
    scene` sets the active scene's on or off in all four.
  - A scene parameter whose values differ between scenes has a tick per scene around its knob, the playing
    scene's brighter; the `=` button on the knob puts this scene's value in every scene.
  - Presets › `Compare…` puts two presets side by side: the one picked and another, or the edited preset as it
    plays now with its unsaved edits (the default when the picked one is playing and modified). It lists what
    differs: name, volume, BPM, routing, style; blocks only one has, blocks switched or moved, and every parameter
    with both values; and whether the scenes, the links or the modulators differ. Nothing is loaded.
  - The knob marks and `Same in every scene` need a pedal whose waveod has them (protocol 24); Compare works with
    any.
- waveod Studio: the controls editor plays the preset that plays as you edit it. Modulators, footswitch links,
  pedals and MIDI CCs are heard on the pedal at each change, without writing anything first; the header shows
  `Live`. The preset counts as modified, and `Save preset` stores the controls with the preset's other edits, as
  the pedal's SAVE does; the editor stays open. Closing with changes asks whether to save them, keep them unsaved
  (like edits to the chain) or undo them. On another preset, or if another preset starts playing (`Not playing`),
  the editor writes the stored preset as before. Needs a pedal whose waveod has it (protocol 23).
- Presets can be deleted, on the pedal and in waveod Studio; the place is left free, shown as `(empty)`, and the
  other presets stay where they are. On the pedal, open the preset list and hold a preset (or press CTRL on the one
  the white ring is on): a question shows its number and name, and MENU or Delete deletes it, EXIT or Cancel keep
  it. In waveod Studio, pick a preset in Presets and click Delete (or press the Delete key); it asks the same
  question, and Undo puts the preset back while its place is still empty. Both warn when it is the preset playing
  with unsaved changes, which go too; the pedal then plays an empty preset at that place. A factory preset, or one
  saved with the original firmware, is deleted from waveod only: the original firmware keeps its own copy. The
  Studio shows Delete with a pedal whose waveod has it (protocol 22).
- Auto cab: choosing an amp also sets the cabinet that goes with it (the pedal's original firmware has this as Auto
  CAB Match). Every Cabinet block the amp's sound goes through, up to the next amp or Clone, changes to that amp's
  cabinet; with two paths, a cabinet on the other path stays, and so does one after the merge when each path has its
  own amp. Only the cabinet changes: the block's level, cuts and microphones stay as they were. IR blocks never
  change, no block is added, and a cabinet you choose yourself stays until you choose an amp again. It is on as the
  pedal comes (the setting is the original firmware's own, so a pedal that had it off there stays off), which means
  trying one amp after another in the model list now changes the cabinet each time. Settings › Presets › Auto cab
  turns it off; waveod Studio has it in Settings › Presets, as Auto cab, when the pedal reports it. Amps installed
  from waveod Studio and Clone captures have no cabinet of their own and change none.
- A footswitch whose own action in a preset changes preset (a preset or bank function) could jump twice: the preset
  it landed on ran its own action for the same footswitch in the same press. It jumps once now, also when the
  function is set to `Right away` and when a MIDI control change does it. An action of every preset is as before:
  what comes after the preset function on the same footswitch (a scene, for example) still runs, on the preset just
  loaded.
- The tuner's strummed view can be turned off: Settings › Tuner › Six-string view (On as the pedal comes) set to Off
  leaves the six strings out, and the tuner always reads one note, even when several strings ring. waveod Studio has
  it in Settings › Tuner, as Six-string view, when the pedal reports it. The Tuner group has four settings now, so
  pushing MENU on it shows the next ones, as on the other groups; tapping the group again opens the tuner.
- waveod Studio browses [TONE3000](https://www.tone3000.com): on the NAM and IRs screens, Browse TONE3000 opens
  its catalog in a window of the Studio, showing only what the slot takes (NAM A2 captures, which run on the
  pedal's NAM engine, or IRs). Sign in there once, pick a tone, and the Studio lists its models with the creator,
  gear and license; the one you click is downloaded and opens the usual sheet, which still asks before writing the
  slot. Only what you pick is downloaded. Powered by TONE3000; see docs/tone3000.md.
- Auto Swell (DYN › Swell), a new built-in effect: every note fades in from silence, like a volume pedal swept by
  itself. It listens to the clean guitar at the input, so it works after a distorted amp too. ATTACK sets the
  swell's length (or a division of the tempo with SYNC), CURVE its shape, DEPTH where it starts and SENSITIVITY
  what counts as a new note. With TRIGGER on Every Note, a new pick over a ringing note swells again; After Silence
  swells only a note that starts out of silence. Put it before the delays and reverbs. While it is on, the sound
  comes 6 ms later: that look-ahead lets it fade the ringing note out before the new pick arrives, so a new note
  never clicks. Bypassed, there is no delay.
- waveod Studio looks for new versions: when it opens, it asks GitHub for the latest release and, when the pedal's
  firmware or the Studio itself is older, shows what changed (in Portuguese too) with a button for each. Update the
  pedal downloads the firmware, checks it against the release's `SHA256SUMS.txt` and opens the usual firmware sheet,
  which still asks before writing; Download the Studio gets the new zip in your browser. A notice in the top bar
  stays while something is older; Skip this version stops the sheet from opening by itself for that version. The
  check is on by default and turns off in the Pedal tab, which also has Check now. Only GitHub's public release
  information is asked for: nothing about you or your pedal is sent. A firmware built between releases is not
  compared.
- In Scenes mode, BANK − and BANK + now change banks like in the other modes: with Settings › `Presets` › `Bank
  change` on `Wait` (as the pedal comes) they open the bank selection, on `Instant` they load the next bank at once.
  They used to step to the previous or next preset. The Scenes home shows what the keys do. A global controls table
  saved earlier changes too, unless you had set those keys to something else.
- Overclock: Settings › `About` › `Faster processor` runs the processor at 696 or 720 MHz, or at an experimental 792
  or 816 MHz, instead of the original 600 MHz (the factory setting). The effects get room in proportion: 20 % more
  at 720 MHz, 36 % more at 816, so a preset that overloads at 600 MHz can play. The faster clocks need a higher core
  voltage, and the chip runs hotter and may not last as long, so turning it on from 600 MHz shows a warning and asks
  you to type TURBO; moving between the faster clocks, or back to 600 MHz, is immediate. The `CPU · RAM · flash` row
  below it shows the clocks the pedal measures. The pedal goes back to 600 MHz by itself after a crash with the
  overclock on, and when you hold EXIT at power-up.
- CPU temperature protection: when the processor stays at 85 °C or above for 3 seconds with the overclock on, the
  pedal goes back to 600 MHz and says so (`CPU too hot`); turn the overclock on again once it has cooled down. At 95
  °C the chip's own protection restarts the pedal, whatever the clock; the next start-up tells you the CPU
  overheated and comes up at 600 MHz.
- Changing `Faster processor` no longer risks a restart when the preset is near its limit: the overload guard
  follows the new clock at once.
- MIDI clock out (Settings › `MIDI` › `Send clock`) works: its timer counted a clock input that does not run on this
  pedal, so no clock was sent. It now counts the same 24 MHz clock the rest of the firmware uses, which the
  overclock does not change. Checked over USB at 211 BPM with the CPU at 816 MHz (211.02 BPM measured on the
  computer); the TRS output uses the same timer but was not checked with MIDI gear.
- Fixed: after `Too much for the processor`, the footswitch of the scene that was playing (usually A, scene 1)
  recalled that scene with every block off, while the other scenes still brought the sound back. The overload now
  switches the blocks off without changing the scenes: any scene's footswitch, the active one's too, turns its
  blocks on again. The warning also lights a screen that `Screen turns off` had put out.
- Fixed: an ADSR trigger learned on a footswitch (on the modulators screen) took the place of what the key did from
  the global controls: in Scenes mode, a key with a trigger stopped recalling its scene. The trigger now joins
  those links. In a preset saved with such a trigger, add the scene back on the footswitch's screen in Controls.
- An ALTERNATE footswitch no longer switches to a function that has no links. It used to go to the empty function
  after two seconds and do nothing until held again; now holding it is a normal press.
- Fixed: a footswitch colour set for Scenes mode alone was not saved with the preset.
- Fixed: stopping or erasing the looper left auto record waiting for the guitar.
- Fixed: the actions set for pressing the playing preset's footswitch again ignored their `Hold` and `Only while
  held` ones. Holding that footswitch now runs them in place of the footswitch's own (without any, its own run as
  before).
- Fixed: saving over a free place by swapping left an empty preset at the old place; it is free now.
## v0.4.1

Three fixes: noise on heavy presets, the screen going off while an expression pedal moves, and waveod Studio not
opening on Windows from a downloaded zip.

- A loud noise on heavy presets: from about 74 % on the DSP meter, the output read each block while it was still
  being written, so it mixed each new block with the one before it. The output now reads each block 1.29 ms after
  the input's, room for the 1.25 ms the overload guard allows, and the noise is gone. The latency goes from
  3.36 ms to 3.47 ms (OUT L into INPUT, measured on the pedal); GLOBAL › LATENCY and the docs give the new
  numbers.
- Screen timeout: with SCREEN TIMEOUT on, moving an expression pedal (or MASTER) turned the screen off and on
  again with every move. A move now keeps the screen on, as it should.
- waveod Studio on Windows: extracted from the downloaded zip with Windows' own extractor, it did not open (every
  file carries the download's mark, and Windows then refuses to load the DLLs the window needs). The Studio now
  clears that mark from its own DLLs before it starts; if Windows still refuses them, a message explains how to
  unblock the zip (Properties › Unblock) instead of an error report.

## v0.4.0

A BANK screen like the original firmware's, lanes (experimental), the screen timeout back, external footswitches as
controls, copy and paste of blocks and the preset's BPM and volume in waveod Studio, and a lighter Pitch Pedal.

- waveod Studio edits the preset's BPM and volume: the `BPM` and `VOL` fields in the preset bar take a drag, the
  mouse wheel, the arrow keys or a typed value, and show at every window width (before, they were read only and
  hidden in narrower windows). While the global tempo is on, `BPM` is marked GLOBAL and edits the preset's own
  tempo, as the pedal's BPM knob does; the pedal now reports that tempo and the global one to the Studio.
- Screen timeout is back: GLOBAL › DISPLAY › SCREEN TIMEOUT turns the screen off after 1, 5, 10, 30 or 60 minutes
  without a control touched (NEVER, the factory setting, keeps it on), to spare the display. The next control
  lights it again; a footswitch also does its job, while the knob turn, button or touch that wakes the screen
  changes nothing. MASTER and the expression pedals wake it too. The setting is the original firmware's own
  (Display Time, in seconds), so both firmwares agree. Also in waveod Studio's Global tab.
- GLOBAL › DISPLAY › BRIGHTNESS was upside down: 100 % was the dimmest and 10 % the brightest. The backlight now
  follows the setting the right way round.
- Footswitch colours in scene mode: COLOR on the controls screen (and in waveod Studio) set with SCENES mode shown
  is now a colour of its own for that mode. The active scene's footswitch light and its card on the SCENES tab take
  it (AUTOMATIC is cyan, as before); before, the setting was taken but did nothing there, and it changed the stomp
  mode colour instead. Older presets keep cyan.
- External footswitches as controls: EXT. FS 1 and EXT. FS 2 (the EXP 2 jack set to 1 or 2 FOOTSWITCHES) are keys
  of the control table now, like A-D: links to blocks, parameters, scenes, functions or MIDI, with PRESS, HOLD and
  WHILE HELD, the same in every footswitch mode, learned by stepping on them. They are in the FOOTSWITCHES group on
  the pedal and in waveod Studio. One without links still runs the function GLOBAL gives it.
- Footswitch pairs held down: a pair (A + B, B + C, C + D, BANK - + BANK +) held longer than a long press did
  nothing; now its press runs when it is let go, however long it was held, and its HOLD links (they could be set
  but never ran) run once it is held. Its WHILE HELD links work too.
- BANK screen (bank select WAIT, like the original firmware's): BANK - / + no longer load a preset at once; they
  open a screen with the next (or previous) bank, laid out like the footswitches, while the preset playing goes on.
  BANK - / + step through the banks (held: they keep stepping), A-D load that preset and close it, EXIT leaves
  everything as it was. All six footswitch lights blink cyan while it is open. GLOBAL › PRESETS › BANK SELECT
  chooses WAIT (the factory setting) or INSTANT (the old behaviour); the setting is the original firmware's own
  (Bank Sel Mode), so pedals that never changed it start on WAIT. The BANKS footswitch function and MIDI CC 26-28
  open the same screen; CC 22 / 23 still change bank at once. Also in waveod Studio's Global tab. See
  docs/manual/02-playing-live.md.
- Lanes (experimental): each row of the chain can have a source and a destination of its own, and there is a
  third row. A row starts at the guitar input, the FX return or the AUX IN and ends in the L / R outputs
  (level, pan) or the FX send (level); the third row is taken from row 1 or 2 at a split and mixed back in at a
  merge, or has jacks of its own. So a chain can go around an amp (four cables), give the AUX IN effects of
  its own, or feed the send apart from the outputs. On the pedal: marks at the rows' ends and a ROW 3 chip on
  the CHAIN screen; in waveod Studio the same on the Grid (editor protocol 18). The plain modes and every
  stored preset are unchanged. See docs/manual/04-chain.md and docs/architecture.md.
- Latency test: a fifth route, `OUTPUT L » AUX IN`, measures the pedal with a cable from output L to the AUX IN
  jack (either side of the jack, whatever the AUX IN level). Also in waveod Studio's Latency card and as
  `latency AUX` on the command line (editor protocol 18). See docs/latency.md.
- User manual in Brazilian Portuguese ([docs/manual/pt-br](docs/manual/pt-br/README.md)); the website's
  Portuguese pages link to it.
- Pitch Pedal and Scale Harmony: lighter and cleaner going up. The search for where to jump works on integer
  windows, stops at the first clear period and runs part of itself a block ahead, so the largest blocks on the
  pedal at +12 st went from 116k to 77k cycles (99 % of them under 44k, where it was 115k) and the median from
  33k to 22k (with the pedal moving, from 120k to 89k); Scale Harmony with two voices from 262k to 156k at most.
  A jump now lands on a fraction of a sample, which takes the noise between a note's partials about 20 dB
  further down on test tones. See docs/pitch_pedal.md.
- waveod Studio copies and pastes blocks: Ctrl+C / Ctrl+V on the Grid, or a right click on a block or an empty
  place (the menu also turns the block on or off, saves it as a favorite or removes it). The paste goes over the
  selected block, into the selected empty place or into the first empty one, with the model and every setting of
  the copied block; the copy stays while you change presets, so a block goes from one preset to another (copy,
  load the other preset, paste, save). The pedal applies it the way it applies a favorite, without storing one:
  the settings are the preset's even while scenes are in play (editor protocol 19).
- waveod Studio duplicates a preset: Duplicate in the preset's details copies it into the next empty place. For
  the active preset with unsaved edits it asks whether to save them first or duplicate the stored version.
- waveod Studio tells when the pedal is in update mode (the bootloader, after a failed update or the footswitch
  combination at power-on) instead of "the pedal did not answer", and offers to write the firmware there. A
  packet the bootloader refuses while writing is sent again on the next tick instead of at once.
- waveod Studio in German: exporting or importing favorites opens the file dialog again (its filter was refused).
- Watchdog: the hardware timeout is planned from the clock the pedal measures, and is left off when that clock
  could not give a safe one; GLOBAL › SYSTEM › DIAGNOSTICS then shows the clock it measured.
- Tuner: the green in-tune light no longer blinks while the reading jitters around 3 cents. It turns green under
  3 cents and stays green until 6 cents off, in the one-note and the strummed views.
- Tuner: the six-string view no longer flips back to the one-note view while a strum rings out. It now trusts the
  four lower strings; a single string's harmonics on the B and the high E no longer pass for a strum.

## v0.3.0

An ADSR modulator played by footswitches and MIDI, preset volume levelling in waveod Studio, fwports as an app of its
own, a user manual and a website.

- ADSR modulator: a fourth modulator type (MOD 1-4) that rests at 0 until a key triggers it, then rises (attack),
  falls to the sustain (decay), stays there while the key is held and goes back to 0 (release). Times 0 to 10 s, a
  curve per stage, sustain 0-100 %, retrigger from 0 or from where it is. Modes: HOLD (a footswitch held down or a
  MIDI CC from 64 up opens the gate), LATCH (one press opens it, the next closes it) and ONE SHOT (a press plays
  it through, with a hold time at the sustain). A footswitch that triggers an ADSR has no long press, so the
  gate opens the moment it is stepped on. See docs/modulators.md.
- MODULATORS on the pedal: the ADSR's settings, a TRIGGER row for each key that plays it, and + TRIGGER, which
  learns the next footswitch, toe switch or MIDI CC; tap the drawing to play the ADSR. WHERE TO has a Modulator
  destination (MOD 1-4) for any footswitch, toe switch or MIDI CC.
- waveod Studio: the ADSR drawn as the pedal plays it (drag its points and curve handles), its knobs, a
  "Triggered by" list on the modulator, and the Modulator destination in the controls editor.
- waveod Studio: **Level volumes** (Presets). The presets picked play the Reamp loop one at a time while the
  Studio measures their loudness at the pedal's output (ITU-R BS.1770, LUFS, after the preset volume and before
  the global EQ and MASTER). It then proposes the VOLUME that brings each one to a common target: by default the
  median, lowered so the quietest preset can reach it, or a LUFS value or a reference preset of your own. Presets
  that would need more than 100, and silent ones, are flagged rather than forced. Only the ticked rows are written,
  and Undo the last levelling puts the old volumes back. See docs/preset_level.md.
- The Reamp panel shows the preset's loudness (short-term LUFS) and peak while it plays.
- fwports (experimental) as an app of its own, no Python needed, in each release
  (`fwports-vX.Y.Z-windows.zip`, `fwports-vX.Y.Z-macos.zip`): it turns the effects of your own GP-200 (V1.8.2) or
  Matribox II / QME-100 (V1.3.0) update file into modules for the pedal, each checked bit for bit against its
  original, to install from waveod Studio's Effects tab. See docs/fwports.md.
- The docs name every screen, button and message by its English label.
- A user manual (docs/manual): how to play and edit on the pedal, screen by screen, in plain English, with a
  picture of each screen and a table of what every control does there.
- A website in English and Portuguese (`site/`, built by `tools/site.py`, published on GitHub Pages by
  `.github/workflows/pages.yml`): what waveod does, the latest version's files, how to install it and go back, and
  every version's changes. The changelog has a Portuguese translation (`CHANGELOG.pt-BR.md`), and each version
  opens with a one-line summary.
- A release carries the update file, waveod Studio and fwports for Windows and macOS and the checksums: no more
  `waveod-vX.Y.Z-stock.bin` (the application over the stock effect library) or `waveod-vX.Y.Z.elf`.
- Fixed: a preset with a block whose effect module was uninstalled (shown as MISSING) refused every edit with
  "Not enough memory for this effect", removing blocks included, and told "Not enough memory for the whole chain"
  each time it loaded. A missing block now just passes the signal, and only a block that an edit itself fails
  to load rolls that edit back; a block that failed before (a module that does not load) no longer blocks the
  rest of the preset.
- Fixed: holding MENU did not do its job where pressing it opens another screen. On CHAIN it opened the block
  instead of removing it; on a `GLOBAL ·` row of a key's links it copied the global links into the preset instead
  of blocking them. On those screens (CHAIN, a key's links, MODULATORS, a parameter's FROM WHERE, WHERE TO) MENU
  now acts when let go, and a hold does the hold's job.
- Fixed: a vertical swipe on the preset name of the home screen (bank up / down) did nothing.
- Fixed: the footswitch that closes the tuner also did its own job when let go (in PRESET mode it loaded its
  preset). A footswitch pressed on a screen that uses the footswitches itself (tuner, looper, save, presets
  list) no longer acts when it is let go or held on the screen below.
- Fixed: on the looper, C + D with C a moment first also undid the last overdub. C now undoes when let go.
- Fixed: GLOBAL on the latency test opened a second GLOBAL screen instead of going back.
- Fixed: a hairline across the MIDI and KNOBS bars of CONTROLS, the third line of the EXP 1 card cut off,
  HEEL / TOE cut off on the pedal calibration, and the erased loop's waveform staying on the looper.

## v0.2.2

Preset packs, a looper with tempo sync, half speed and reverse, favorite blocks, drag to insert on the chain, a
new polyphonic pitch engine with five blocks, a tuner that reads all six strings, and a second virtual mic.

- waveod Studio: **preset packs** (`.wvpack`). Export saves a preset together with the NAM / Clone captures,
  user IRs (MIC B's included) and effect modules it uses; Import shows where each one goes on this pedal (where
  the same capture or IR already is, else a free slot, else the slot you pick) and changes the preset to match.
  Nothing is replaced unless you pick its slot, and a module is installed only when you tick it. Also on the
  command line (`pack-export`, `pack-import`). See docs/preset_pack.md.
- Looper: tempo sync, half speed and reverse. With SYNC (hold D) a loop closes on the nearest whole number of beats,
  to the sample, and stays with the drum machine for good; with the drums playing, recording and playing start on
  their beat, and a press a little late still counts from it. BANK - plays the loop backwards, BANK + at half speed
  (an octave down), overdubs included; on a synced loop they switch on its next beat. Touch chips and MIDI CC 75-77
  too.
- CHAIN: a block dragged into the gap between two slots is inserted there, the blocks after it moving one slot on
  in its lane (series, parallel and dual L/R alike; the grid shows the result before you let go). Dropping on a
  block still swaps the two. waveod Studio's grid does the same.
- Favorites: save a block by name (★ on EDIT) and put it into any preset from ★ FAVORITES, the first category of
  the models screen; rename, update, delete, and mark one as its model's default, so that choosing that model
  starts from your values. Up to 128, ready for blocks of up to 32 knobs. waveod Studio lists them in its browser
  (★), saves a block with its star, drops a favorite onto the grid, and exports / imports them as .wvfav files to
  share.
- Pitch Pedal (FX): a pitch shifter for an expression pedal, from Heel to Toe anywhere between two octaves down and
  two up, with Rise / Fall, Mix and Level. It follows single notes and power chords with one clean voice.
- Poly Shift (FX): the same pedal for chords, on a new engine (short FFT frames at five resolutions, each partial
  moved as a whole), with a Response for the low notes' delay against how well close low notes are told apart.
- Poly Octave (FX): two octaves down and two up, each with its own level, chords included.
- Poly Harmony (FX): two voices at fixed intervals (up to two octaves either way, fine, level, pan) that follow
  chords, in stereo, with an optional formant correction.
- Scale Harmony (FX): two voices in a key and scale (nine scales, up to an octave either way in scale steps) for
  single-note lines.
- Poly Organ (FX): a nine-drawbar organ played by the guitar, chords included, with Tone, Attack, Release and a
  Sustain that holds the notes up. Drawbars pushed in cost no CPU.
- Poly Synth (FX): a polyphonic synth played by the guitar. It finds the notes played and gives each its own
  voice, up to six: four waves (Saw, Square, Pulse, Soft), a detuned second oscillator, a sub, and a resonant
  filter with its own envelope struck by each pick. A Gate keeps fingers sliding and the pick touching the strings
  from starting notes.
- Tuner: strum the open strings and it shows all six at once, each with its cents; pluck one and the note comes back
  with its needle or strobe.
- fwports (experimental, `fwports/`, docs/fwports.md): a separate tool that reads your own copy of a GP-200
  (V1.8.2) or Matribox II / QME-100 (V1.3.0) update file and converts the 48 effects the QME-200 lacks into waveod
  blocks, each checked bit for bit against its original, to install from the Studio's Effects tab. Nothing of those
  firmwares is in the repository.
- The virtual mic's moves sound as large as on real captures: the curves are finer (1/6 octave, the break at 1.1 kHz
  towards the cone's edge and the dip of a far mic where they are) and taken from the mics on axis, and part of the
  IR's own fine detail goes as the mic leaves the place it was captured at. Moving the mic changes the response two
  to four times more than before, closer to every real capture than before. The MIC screen and the Studio draw the
  curves at the new resolution.
- waveod Studio: **Reamp**, a sound file (WAV, MP3, FLAC, OGG, M4A) looped into the pedal's chain over USB, to try
  tones without playing: the status bar's button opens it on any screen; drag over the wave to loop a part, set its
  level, watch what reaches the chain. The last file stays loaded. Windows and macOS (no driver).
- USB playback 3 (re-amping) runs at unity: the computer's volume and mute for the pedal now apply to playbacks 1 / 2
  only, so a pedal turned down in the computer still re-amps at the sender's level.
- Two mics on a Cab / User IR: MIC B on the same cab or on another one (any factory cab or user IR), with its own
  position, distance, angle and type, the A/B mix, B's delay (0 to 1 ms: the comb of two mics at different
  distances) and phase. The two are mixed into one IR, so the block costs the same CPU as with one mic (4.8 %).
  MIC B is off in older presets, which sound as before.
- Mic types: the 421 Dynamic, 121 Ribbon, 160 Ribbon and 414 Cond besides the 57.
- The MIC screen sets either mic (the A / B buttons on its left, or MENU press), the other one drawn beside it; the
  Studio's Mic sheet the same, with MIC B's cab, the mix, the delay and the phase.
- On the MIC screen a mic moves only when it is touched, so a tap that misses a button no longer moves it; it
  follows the finger round the cone, carries on past the axis in the side view instead of turning back, and the
  back of its body sets the angle. The Studio's Mic sheet fits shorter screens.

## v0.2.1

Expression pedals that answer within 20 ms, and footswitches with two functions.

- Expression pedals answer at once: a parameter on a pedal follows it within about 20 ms (it was 100 to 170 ms,
  and up to half a second to settle), and a pedal at rest no longer makes it tremble. A calibrated pedal reaches
  both ends of its links exactly (the first and last 2 % of its travel are the heel and the toe).
- The Wahs (Voks, Cry, Bass, Rack) and the Volume follow their knobs over their whole range in 20 ms: the
  original's glide took 227 ms (the Wahs) and 113 ms (the Volume), which a rocked pedal outruns. The rest of these
  blocks is still the original's bit for bit.
- Protocol 15: the controls' answer carries the pots as the pedal reads them (MASTER, EXP 1, EXP 2).
- Footswitch modes: each footswitch is FREE (its links as before) or ALTERNATE (two functions: hold it 2 s to
  switch, TAP on D's second function, say), per footswitch mode, in the global table or a preset. An ALTERNATE key
  has press links only (its long press and momentary links are kept for FREE), and the function it plays stays
  across presets. The MODE row on the key's links screen, the Mode field in the Studio.
- A footswitch acts as it is stepped on when nothing can come of holding it (FREE, no long press, in no pair with
  links), 180 ms after when it is in a pair; before, every press waited for the footswitch to be let go.

## v0.2.0

A guitar synth, 20 NAM / Clone slots instead of 10, and every control on one screen.

- Synth (FX › Synth): the guitar as a monophonic synthesizer, from its pitch and envelope: twelve waveforms, a
  second oscillator, a resonant filter with its envelope, glide, and the notes followed or held.
- 20 NAM / Clone capture slots instead of 10. The original's ten are untouched; the new ones live in the same
  Clone area, where the original firmware does not look. The Studio's NAM screen shows all twenty.
- CONTROLS has a list view: every key (footswitches, pairs, the active preset's key, pedals, modulators, the MIDI
  CCs with links, the quick knobs) on one screen with its first links; the button at the top right, or CTRL held,
  switches between the cards and the list, and the pedal remembers which.
- A global link can be removed: NONE (REMOVE) at the top of WHERE TO, or MENU held on the links screen. On the
  global table it goes from every mode it was in.
- waveod Studio: a status bar with the pedal, its firmware and the protocol; the language as a short code at the
  top right; power and remove buttons on a grid block under the pointer; the browser's IR and capture names follow
  a write or a rename at once.
- USB audio refuses a sample rate the pedal does not run instead of streaming at the wrong one.
- Editor protocol 15: the pedal's controls driven over USB (buttons, encoders, touch, pedals) and its display read
  back. The simulator loads a pedal's flash, plays a WAV into the input and records its screen and outputs.

## v0.1.2

The pedal and waveod Studio in five languages.

- The pedal and waveod Studio in five languages: English (the default), Portuguese, Spanish, German and Italian.
  The pedal's language is in GLOBAL › DISPLAY › LANGUAGE (and in the Studio's Global tab); the Studio follows the
  computer's language, or the one chosen in its top bar. Effect, parameter and option names stay as they are.
- The translations live in plain JSON files (`i18n/<language>/`); adding a language is adding its files
  (docs/i18n.md).
- The controls screen's knobs and MIDI bars keep to one line, ending in "…" when the text is longer.

## v0.1.1

waveod's own effects in every update, the modulators on the pedal's screen, and waveod Studio for macOS.

- The update file brings waveod's own effects: the circuit drives (Dark Muff, Dark Muff Lite, Green Drive, Rodent
  Dist, Round Fuzz, Treble Boost), the modulations (Chorus, Flanger, Phaser, Rotary, Vibe, Tremolo), the Delay and
  the Reverb, Plate and Spring are in the effect library after an update, with no need to install them from the
  Effects tab. A copy installed there before is not listed twice.
- Modulators on the pedal: a second page of CONTROLS with a card per modulator (MOD 1-4) and a small live
  drawing of each, opening the new MODULATORS screen: the modulator's drawing as it plays (the LFO's shape, the
  sequence's steps, the envelope), its settings and the parameters it moves. They were only reachable from the
  links screen's KEY before.
- waveod Studio: the modulators drawn as the pedal plays them (the LFO shapes, the random ones with the values the
  pedal takes; the envelope on two plucked notes; the sequence's steps dragged on their bars), their settings on
  knobs.
- waveod Studio for macOS (Apple silicon), the pedal's MIDI on CoreMIDI.

## v0.1.0

The first public version.

- A firmware of its own for the Sonicake Matribox II Pro (QME-200): interface, effect host, audio, USB audio and
  MIDI, the editor protocol, the stock flash formats (presets, global settings, IRs, Clone captures).
- Every stock effect ported to readable C, bit for bit, and optimised (about 30% fewer CPU cycles).
- waveod's own blocks: NAM engine for the Clone slots (44.1 and 48 kHz), Cab / IR engine with a virtual mic,
  circuit-level drives, light modulation, delay and reverb engines, FX loop, sidechain gate and compressor,
  stereo utility.
- Series, parallel and dual L/R routing on a 2 x 6 grid; four scenes and four modulators per preset; a control
  table for footswitches, expression pedals and MIDI.
- Tuner, looper, drum machine with user rhythms from MIDI files, global EQ, spectrum analyser, spillover,
  latency meter, CPU temperature.
- Crash protection; the bootloader write-protected in the flash chip at every start-up.
- waveod Studio: grid editor, presets and backups, effect library, NAM conversion and capture slots, IRs,
  rhythms, global settings, CPU profile and block bench, firmware updates.
- An SDK for effect blocks (`src/sdk/wvfx.h`) installed without a firmware update.
- Releases built by GitHub Actions from their tag: the update files and waveod Studio for Windows (no Python
  needed) attached to the release.
