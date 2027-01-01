# Data model

All files are in Studio's data folder (`paths.data_dir()`), written whole and renamed into place, readable by the
user only.

## `remote.json` (the computer)

```json
{"version": 1, "enabled": false, "port": 47815, "login": false,
 "id": "random 16 bytes, hex",
 "devices": [{"id": "…", "name": "Matt's iPhone", "platform": "ios", "level": "play",
              "token_sha256": "…", "paired": 1798329600, "seen": 1798329600}]}
```

`remote-key.pem`, `remote-cert.pem`: made when remote control is first turned on. Deleting them unpairs everyone.

## `layouts.json` (whoever has the pedal)

Only what differs from the defaults, plus the custom layouts.

```json
{"version": 1, "layouts": [Layout]}
```

### Layout

```json
{"id": "presets", "kind": "presets", "name": "", "columns": 2,
 "options": {}, "buttons": [Button]}
```

| kind | default buttons (made from the live state) | options |
|---|---|---|
| `presets` | the bank's 4 presets, bank down, bank up | `setlist`: preset indices to show instead of banks |
| `stomp` | one per block of the playing preset | `hidden`: block types not shown; `ctrl`: add CTRL 1 to 4 |
| `scenes` | the 4 scenes | none |
| `custom` | none | none |

The three default ids are `presets`, `stomp`, `scenes`. `buttons` of a default kind are extra buttons shown after
the generated ones (tap tempo, tuner, any action). An empty `name` means the translated kind name. Generated buttons
are restyled and reordered through `options.style`: `{"<key>": {"label", "colour", "order", "hidden"}}`, where the
key is the bank position (`A` to `D`), the block's type, or the scene number.

### Button

```json
{"id": "b1", "label": "Tap", "colour": 3, "action": Action}
```

`colour` is one of the pedal's eight (`controls.py`).

### Action

| `type` | fields | done with | lit when |
|---|---|---|---|
| `preset` | `index` 0..239 | `load` | playing |
| `preset_step` | `by` -1 or 1 | `load` | never |
| `scene` | `n` 0..3 | `edit` `EDIT_SCENE_PICK` | active |
| `block` | `type` or `position` 1..12, `set`: `toggle`, `on`, `off` | `edit` `EDIT_ON` | block on |
| `footswitch` | `keys`: one or two of `A` `B` `C` `D` `UP` `DOWN` `FS1` `FS2`, `long` optional | the pedal's own press (protocol 15) | never (see below) |
| `mode` | `mode`: `preset`, `stomp`, `scenes` | CC 31 | never |
| `bpm` (adjusting) | `value` 40..300 | `edit` `EDIT_BPM` | shows the tempo |
| `volume` (adjusting) | `value` 0..100 | `edit` `EDIT_VOLUME` | shows the volume |
| `parameter` (adjusting) | `block` type, `k` parameter, `value` | `edit` `EDIT_PARAM` | shows the value |
| `knob` (adjusting) | `n` 1..3 (quick knob), `value` 0..100 | CC 16, 18, 20 | never |
| `tap` | | CC 70 | never |
| `tuner`, `looper`, `drums` | `set` / `cmd` | CC 58; 60, 62, 63, 64; 93 | never |
| `ctrl` | `n` 1..4 | CC 71..74 | never |
| `midi_cc` | `cc` 0..119 except 0, `value`, `value2` optional, `channel` optional | MIDI | never |
| `midi_pc` | `program` 0..127, `channel` optional | MIDI | never |

A tile of an adjusting type is a slider: the layout stores it without `value`, and the app adds `value` when it
runs it. `footswitch` does what that switch does in the mode the pedal is in, links and second functions included;
the pedal does not say which mode that is (research R6). Only those eight keys can be pressed: no other button of the
pedal is reachable.

Bank browsing is the app's own (no action: it changes what is shown, not the sound).

`channel` 1..16; absent = the pedal's USB input channel (1 when it is OMNI). `value2`: taps alternate,
starting with `value`; which comes next is remembered by whoever has the pedal.

Limits: 32 layouts, 48 buttons each, names and labels 24 characters. `layout_save` rejects anything else.

## The phone

Per paired computer, in secure storage: `id`, `name`, fingerprint, `device_id`, `token`, last addresses. The app
chooses at start: this computer, or the cable.
