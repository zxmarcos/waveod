# waveod user manual

How to play and edit with waveod on the pedal, screen by screen. Start with chapter 1; after that, read the chapters
in any order. [Versão em português](pt-br/README.md).

| Chapter | What it covers |
|---|---|
| [1. Getting around](01-getting-around.md) | The controls, the parts of the screen, moving between screens, the touch screen |
| [2. Playing live](02-playing-live.md) | The footswitch modes (Presets, Stomp, Scenes), banks, the preset list |
| [3. Saving and naming](03-saving.md) | Saving a preset, the name keyboard |
| [4. The chain](04-chain.md) | Adding, moving and removing blocks, choosing effects, favorites, two paths, tempo and volume, what each block does to the volume |
| [5. Editing a block](05-editing-blocks.md) | Changing an effect's knobs, the spectrum analyser, the cabinet microphones |
| [6. Scenes](06-scenes.md) | Four variations of a preset, one footswitch each |
| [7. Footswitches, pedals and MIDI](07-controls.md) | What each footswitch, expression pedal and MIDI message controls |
| [8. Modulators](08-modulators.md) | LFOs, envelopes, step sequencers and ADSRs that move knobs for you |
| [9. Tuner](09-tuner.md) | Tuning one string, or all six at once |
| [10. Looper](10-looper.md) | Recording and layering loops |
| [11. Drum machine](11-drums.md) | Rhythms to play along with |
| [12. Global settings](12-global.md) | Settings for the whole pedal, the volume of each jack, the output EQ, the latency test |
| [13. Capture](13-capture.md) | Copying the sound of your own amp or pedal into a preset |

## The PC app

waveod Studio, the app for your computer, edits the same presets with a mouse and does what the pedal cannot do
alone: loading NAM captures and IRs, installing effects, re-amping, levelling preset volumes, and backing up. See
[waveod Studio](../../README.md#waveod-studio) in the main README.

## Phone and tablet

[Remote control](../remote.md) lets a phone or tablet play and edit the pedal through waveod Studio. The apps' build
guides: [iPhone and iPad](https://github.com/mattlalumiere/waveod/blob/ios-app/ios/README.md) (on the `ios-app` branch until merged) and
[Android](https://github.com/mattlalumiere/waveod/blob/android-app/android/README.md) (on the `android-app` branch until merged).

## About this manual

The pictures are the pedal's screens (480 × 272) captured in waveod's PC simulator, so they match the firmware
they describe. To take them again after the screens change:

```sh
python tools/manual_shots.py          # every picture, from docs/manual/shots/*.txt (needs the simulator and Pillow)
python tools/manual_check.py          # broken links, and quoted screen texts missing from i18n/en
```

Two pictures of the levels screen are the exception: they come from the firmware itself running in the emulator,
which plays the effects the simulator does not ([shots/04-chain.txt](shots/04-chain.txt) says how).

Screen texts are quoted from the English catalog (`i18n/en`). The pedal can also show them in Portuguese, Spanish,
German or Italian (Settings › `Display` › `Language`; **GLOBAL** opens the settings).
