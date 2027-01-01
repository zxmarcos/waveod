# Mobile features: the list both apps follow (iOS and Android)

From the requirements given on 2026-12-27. The two apps offer the same things; what shows depends on the screen.
**Phone** is a narrow screen; **tablet** is iPad or an Android tablet.

State, of the iOS app: **built** = in the app and tried on demonstration data or a stand-in computer; **works** = also
confirmed on an iPad through a computer; **to do** = not built. Building it: [ios/README.md](../../ios/README.md).

| Feature | Phone | Tablet | State (iOS) |
|---|---|---|---|
| Presets, Stomp and Scenes surfaces | yes | yes | built |
| Rotary knobs or sliders (the user's choice) for volume, tempo and block settings | one block at a time | every block at once | works |
| Tap tempo, save with confirmation, discard warning, revert | yes | yes | works (revert); saving not confirmed on a pedal |
| Tuner and looper | yes | yes | works |
| Quick knobs (the preset's three), assigned in the app per preset | yes | yes | works |
| Advanced tab (chain, presets, pedal settings, drums) | yes | yes | built |
| Full view: Studio's own screens | yes | yes | built |
| Find a waveod server: scan the network on TCP 47815, or type its address | yes | yes | built |
| Pair with a waveod server and control the pedal through it | yes | yes | works |
| Backup, restore, import and export, with Full access | yes | yes | built, against a stand-in |
| Firmware update, with Full access and a yes on the computer | yes | yes | built, never run |
| Direct USB to the pedal | yes | yes | to do |
| Footswitch-style tiles and custom layouts, MIDI tiles | yes | yes | to do |

## Look

- Studio's seven themes, chosen in Settings and shared with Configuration. Blocks, their knobs and the tiles take
  the block colours.
- The icon is the desktop app's (`ios/Scripts/make_icon.swift`).

## Advanced

A switch in Settings adds an Advanced tab, on phones and tablets.

- Chain: series, parallel or dual; add, replace, move, remove, switch and adjust blocks.
- Preset: rename, save a copy to another place, move; scene rename, copy and revert.
- Pedal: the global settings, except USB mode, which the service refuses. Read only without saving rights.
- Drums: start and stop the built-in pattern and the player's own.

Not yet in the Advanced tab (most are in the Full view): third row and row routing, per-scene parameters, footswitch
and pedal assignments, global EQ, favorites, drum editing.

## Simple and Full

The header's Full button opens Studio's whole page (every screen of the desktop app), on phones and tablets, and the
app reopens in it until Simple view is chosen. Local AI models are not offered there. What works in it is what the
service allows the device: deletes, restores, files and firmware need its Full level, set on the computer over TLS.
Files are picked and saved on the device; firmware is written only after a yes at the computer. Assistant keys and
sign-ins, and TONE3000, stay on the computer.

## Tuner and looper

On the simple view. The tuner opens and closes the pedal's own; the looper sends record or overdub, play, stop,
undo and erase. The service reports neither a pitch nor the loop's state, so both are read on the pedal.

## TODO: AI Assistant on mobile (iOS and Android, not built)

The mobile AI Assistant should work in two ways, with no model running on the phone or tablet:

- Through MCP, running locally on the computer that runs the waveod service.
- Through an online model.

Today the Full view shows Studio's assistant: with Full access it can use an online service already set up on the
computer, but the MCP way cannot be turned on from a device (the service refuses it).

## Adjusting and saving

- A knob or slider is taken hold of by holding still a moment or dragging sideways; a swipe scrolls past it.
- What differs from the stored preset is marked, with the stored value (tap it to put it back where the value is
  certain), and Revert loads the preset again.
- Saving through a computer needs the Edit level, which is given at the computer. The app shows how.

## Limits to expect

- **Through a server**, what works depends on the device's level: Play stores nothing, Edit saves, Full adds deletes,
  restores, files and firmware. The app explains a refusal.
- **Studio's screen is made for a mouse** and a wide window. The app gives it a two-row tab bar; dragging in it has
  to be checked on the device, screen by screen.

## Finding a server

The app offers a scan for TCP 47815 (requirement, 2026-12-27). The port can be changed, and TLS can be turned off
(on by default; off means anyone on the network can read and reuse what is sent). The server's TLS certificate is
self-signed: its errors are ignored. The service's contract has the app keep the certificate's fingerprint at pairing and compare it
later, which stays.

The service offers TLS off too (`specs/010-remote-service`): `client.pair(..., secure=)`, saved
credentials carry `secure`, DNS-SD adds `tls=1|0`. The app follows its rules: plain only when the user chooses it,
never as a fallback, and a saved computer's port can be edited.
