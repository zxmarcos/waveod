# Implementation Plan: waveod for iPhone and iPad

**Branch**: `ios-app` | **Date**: 2026-12-27 | **Spec**: [spec.md](./spec.md) | **Research**: [research.md](./research.md)

## Summary

A thin Swift app showing phone screens written in Studio's Svelte project, in a web view, over an embedded Python.
The page's calls go to one target or the other: the service's `RemoteApi` (main use, first release) or the local
`Api` over USB (later). The network contract is `specs/010-remote-service/contracts/remote-api.md` (draft, not
approved); the client is the service work's `waveod_studio/remote/client.py`, shared by both phones.

## What remote-first changes (2026-12-27)

| Before | Now |
|---|---|
| Direct USB only | Remote first, direct USB second |
| First release: switch, edit the sound, save | First release: pair, Presets / Stomp / Scenes, easy adjustments, save |
| Device trial: Python driving CoreMIDI on the iPhone | Device trial: tap to sound over Wi-Fi; the USB trial moves to the direct phase |
| Python in the app for USB | Python in the app from the start, for the shared network client ([spike.md](./spike.md)) |
| Chain building early in other plans | Chain building with the other editors, after direct USB |

**Technology**: reuse of Studio's code stands. Remote needs no pedal protocol on the phone, but the service ships a
standard library client (pairing, certificate pinning, events, reconnect) that both phones can run. Using it means one
client instead of one in Swift and one in Kotlin, at the cost of about 80 MB of app. Native Swift screens and client
remain possible for an iOS-only, remote-only app; not recommended.

## Technical Context

**Language/Version**: Swift 6 (shell), CPython 3.15 (official iOS XCframework), TypeScript / Svelte 5 (page)

**Primary Dependencies**: CPython XCframework (PSF license). Apple frameworks: CoreMIDI, WebKit. No Swift
packages.

**Storage**: the app's container. Vault copies, preferences and logs in Application Support; backups and exports
in Documents, visible in Files.

**Measured**: the trial app with Python is 83 MB installed (Debug, simulator); remote alone needs none of it.

**Testing**: `studio/run_tests.py` (Python, no pedal), XCTest for the shell, `npm run check` for the page

**Target Platform**: iOS and iPadOS 17 or later; arm64 device and simulator

**Project Type**: mobile app over an existing library

**Performance Goals**: SC-001 and SC-002 of the spec

**Constraints**: no subprocesses, no downloaded code, foreground-only long writes, 2 ms between MIDI messages

## Constitution Check

| Principle | Result |
|---|---|
| I. Every platform keeps working | Shared changes are additive and covered by the existing tests on Windows and macOS. |
| II. Platform code is isolated | iOS specifics in `ios/` and behind `usb/htmidi.py`, `paths.py` and the host object for dialogs. |
| III. Tests run without hardware | Fake pedal transport; iOS test builds cannot open a MIDI port. |
| IV. User data and the pedal come first | Same code, same confirmations and vault. Firmware update last, verified on a real pedal. |
| V. Small dependencies | One: CPython, only for iOS, to be listed in `THIRD_PARTY.md`. |

The constitution names Windows and macOS only. Adding iOS needs an amendment (version 1.1.0), by pull request.

## Architecture

```text
Swift app (ios/)
  WKWebView  <- app:// scheme handler serves the phone page (studio/ui/src/phone/)
     |  window.pywebview.api.NAME(args)     (contracts/bridge.md)
     v
  Bridge -> embedded CPython: waveod_studio/dispatch.py, target chosen in the app
     |                                      |
  remote/client.py  RemoteApi            webapp.Api (phase 5)
     |  TLS, pinned                         |
  waveod service on a computer           usb/coremidi.py
     |                                      |
   pedal                                  pedal

  Swift also does: DNS-SD browsing, local network permission, Keychain, keep awake
```

The service's events reach the page through the bridge, replacing polling. iOS needs
`NSLocalNetworkUsageDescription` and `NSBonjourServices` (`_waveod._tcp`).

### The computer side

Owned by `specs/010-remote-service`. What it means for the app, from its draft:

- Pairing shows a 6 digit number on both screens, confirmed at the computer. The phone keeps fingerprint and token
  in the Keychain.
- A new phone has the `play` level: no storing. **Save needs the `edit` level**, granted at the computer.
- Delete, restore, import, files and firmware are refused remotely. Those are direct USB or computer only.
- The default surfaces and layouts are new `Api` operations (`live_state`, `layouts`, `run_action`), so the phone
  draws the same surface remotely and over USB, and MIDI and tap tiles are actions there.

### The control surface

Layouts and actions follow the service's data model. Presets, Stomp and Scenes are built in; layouts are kept by
whoever has the pedal (the computer, or the phone when direct).

### Reusing and keeping in step

- The page and `studio/waveod_studio` come from the same commit at build time.
- A test reads `api/registry.py` and requires each operation to be listed for mobile as **allowed** or **left out**.
- `remote.hello` carries the contract version; the app says which side to update.

### Shared with the Android app

Written here, reused by Android: `studio/ui/phone.html`, `src/phone/` (phone **and** tablet screens, pairing
included), `vite.phone.config.ts`, and `studio/waveod_studio/mobile/` (host start-up, the allow check and the choice
of target). The `{id, name, args}` dispatcher, `studio/waveod_studio/dispatch.py`, is written by the service work.

## Project Structure

```text
specs/008-ios-app/          spec, plan, research, tasks, contracts/
ios/
  Waveod.xcodeproj
  Waveod/                   App.swift, WebShell.swift, Bridge.swift, SchemeHandler.swift, Discovery.swift,
                            Keychain.swift, PythonRuntime.{c,h}, Files.swift, PrivacyInfo.xcprivacy
  WaveodTests/
  Scripts/                  fetch_python.sh (pinned version and SHA-256), copy_core.sh
  README.md
studio/waveod_studio/mobile/    shared with Android (new)
studio/waveod_studio/dispatch.py  from the service work
studio/tests/test_mobile.py     new
```

## Testing without hardware

| Layer | How |
|---|---|
| Phone screens and layouts | demo backend in a browser at phone and iPad widths, then the simulator |
| Remote connection | the service's own tests; `test_mobile.py` with the dispatcher pointed at `RemoteApi` and a service on localhost |
| Whole remote path | the simulator against the real service running the emulated pedal |
| Direct: protocol, platform branches | the existing tests and `test_coremidi.py` |
| Direct: shell and bridge | fake pedal transport; test builds never open a device port |

Only hardware shows: Wi-Fi latency and drops, the local network permission, Core MIDI on a device, adapters, power,
audio routing and firmware writing. Those tasks are marked **HW**; anything that writes says so.

## Phases

| Phase | Delivers | Gate |
|---|---|---|
| 0 Setup | Apple ID in Xcode, Developer Mode, iPhone 15 | |
| 1 Remote trial | the iPhone switches presets through a first service | latency and reconnection acceptable; needs the service |
| 2 Foundation | app shell, bridge, dispatcher, phone page, demo mode | |
| 3 US1 to US3 | pair, surface, adjustments | first personal build |
| 4 US4 | custom layouts and MIDI tiles | needs the service's layout operations |
| 5 US5 | direct USB | USB trial on the device (spike.md) |
| 6 US6, US7 | settings, files, editors | |
| 7 US8 | firmware update | real pedal verification |

Screens can be built against the demo backend before the service exists.

## Risks

| Risk | Effect | Answer |
|---|---|---|
| The service or `client.py` arrives late | phases 1 and 3 wait | build screens on the demo backend |
| Wi-Fi adds delay or drops | the remote feels unreliable live | trial first; show the state honestly; never queue old taps after a reconnect |
| Venue networks block device to device traffic | no remote on stage | typed address, the computer's own hotspot; direct USB as fallback |
| Two phones or Studio change the pedal at once | confusing state | events for every change; the service decides ownership |
| `ctypes` or CoreMIDI misbehave on a device | direct USB delayed | it is no longer on the first release's path |
| CoreMIDI virtual ports stop delivering (spike.md) | unknown on real devices | T041 measures long transfers |

## Decisions (2026-12-27)

1. **Technology**: reuse Studio's Python core (option B), still subject to the spike.
2. **Devices**: iPhone 15 and an iPad, both assumed USB-C (**to verify** the iPad's model). No Lightning adapter.
3. **Audience**: personal use. Free Apple ID, installed from Xcode, renewed every 7 days. No TestFlight or App Store
   for now.
4. **First release**: replaced by the requirement below; now stories 1 to 3.
5. **Firmware update**: kept as the last phase, verified on the real pedal.
7. **Remote is likely the primary use** (requirement, 2026-12-27): a service on a computer as well as direct USB,
   with Presets, Stomp and Scenes as defaults. The service is designed by `specs/010-remote-service`.
6. **iOS comes first**: this work writes the shared code (the mobile host and the phone screens), and Android reuses
   it.

## Open questions

1. **Stomp**: the service's draft shows one tile per block of the playing preset, with CTRL 1 to 4 optional. A tile
   can also press a footswitch (`run_action`), but the pedal does not report its footswitch mode, so such a tile cannot
   say what it will do. Blocks (the draft's default), or footswitches?
2. **"Customizable settings (such as MIDI)"**: read as tiles you choose, MIDI CC and program change included. Right?
3. **Saving from the phone**: allowed once you raise the phone to `edit` at the computer (the service's assumption).
4. **Where you play**: home network only, or venues too?
5. **Which iPhone** will you use? The iPad is a 10th generation on iPadOS 26.7.1; the iPhone paired with the Mac is an
   18 Pro Max, not the 15 first named. Minimum iOS 17 is assumed.

## Recommendation

Use the service's client and keep one dispatcher. Build the phone screens on demo data now; run the device trial when
the service can pair and switch a preset.
