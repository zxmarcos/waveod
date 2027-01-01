# Implementation Plan: waveod for Android

**Branch**: `android-app` (from `integration`, editor protocol 31) | **Date**: 2026-12-27 | **Spec**: [spec.md](./spec.md)

## Summary

**Decided on 2026-12-27: do not rewrite Studio.** Package its Python core (`studio/waveod_studio`) and its Svelte
interface into a small Android app. Android supplies three things: a MIDI port, file picking and a web view.
The phone gets its own screens, written in the same UI project, over the same API.

The reason is the protocol. `protocol.py` and the modules around it are about thirty message formats that still
change (protocol 29 to 31 within days). A second copy in Kotlin, and a third in Swift for iOS, would drift.
Running the same files cannot drift.

**Remote first (owner, 2026-12-27).** The main use is now through a computer. Reuse still stands. The first release
needs no MIDI on the phone, but it does need Python there: the shared client of the computer service is Python.
See "Two ways to reach the pedal".

## Technology options

| | A. Python core + Studio's UI (chosen) | B. Kotlin Multiplatform core + Compose / SwiftUI | C. Protocol in TypeScript + Studio's UI | D. Fully native, Kotlin only |
|---|---|---|---|---|
| Protocol code | the same files as Studio | one new copy, shared by both phones | one new copy, shared by both phones | a new copy per platform |
| Staying in step | automatic at build | by hand, checked by shared test data | by hand, checked by shared test data | by hand, twice |
| Files (`.wvp`, `.wvpack`, `.wvbak`), vault, translations | reused | rewritten | rewritten (translations reused) | rewritten |
| Screens | new phone screens in Svelte, shared with iOS | new, per platform or Compose on both | new phone screens in Svelte | new |
| Touch feel | good, not native | best | good, not native | best |
| App size and start | larger (tens of MB, to be measured), slower start | small, fast | small, fast | small, fast |
| New things to maintain | Chaquopy, a JS bridge, a Kotlin MIDI bridge | Gradle + KMP, an Xcode framework | a bridge and a second protocol | two apps |
| Main risk | start time, web view smoothness, a third-party build plugin | a long port before anything works | silent protocol differences | same, doubled |

Choose D or B only if native feel matters more than keeping up with Studio.

## Two ways to reach the pedal

```text
 computer (main use)    page -> bridge -> Python on the phone: remote/client.py -> TLS -> service -> USB -> pedal
 direct cable           page -> bridge -> Python on the phone: webapp.Api -> Android MIDI -> USB -> pedal
```

The service and its contract belong to `specs/010-remote-service` (`contracts/remote-api.md`, version 1, draft,
nothing committed, read 2026-12-27). The iOS plan uses one dispatcher (`studio/waveod_studio/mobile/`) whose
target is either the service's Python client or the local `Api`. The page is bundled in the app; the service does
not serve it (decided by the service work). Android follows both.

The client is the service work's `studio/waveod_studio/remote/client.py` (standard library only), run through
Chaquopy. Discovery, the local network permission and secure storage are native Android code.

### What the contract asks of Android

| Contract | Android's part |
|---|---|
| DNS-SD `_waveod._tcp` | the shell browses with `NsdManager`; an address can also be typed |
| Local network | ask for the permission on Android 17, or use the system picker |
| TLS with a self-signed certificate, fingerprint pinned | done by the shared Python client; `ssl` under Chaquopy is **unverified** |
| Pairing with a 6 digit code | the shared page shows it |
| Token and fingerprint in secure storage | Android Keystore, behind the shared host interface |
| `state` events, ping every 10 s | forwarded to the page; reconnect and `retry()` when the app returns |
| `play` and `edit` levels | hide what the device may not call; **saving needs `edit`**, given at the computer |
| `contract` and `contract_min` in the hello, `v=` in the advertisement | say which side to update |

Files, delete, restore, import, installing captures, IRs or modules, and firmware are refused remotely. Those
stories work by cable or at the computer.

### Direct by cable

- **Transport**: USB MIDI, through Android's own MIDI service (`android.media.midi`). No driver, no root, no
  runtime permission expected. The pedal identifies itself as VID `0x84EF`, PID `0x0282`
  (`src/usb/usb_desc.c`), so the app can pick it out reliably.
- **Cable**: the phone must be the USB host. With a USB-C phone: a USB-C OTG adapter and the pedal's USB cable is
  the safe choice. A plain C to C cable works only if the pedal's port tells the phone it is a device: **to be
  tried**. With a micro-USB phone: an OTG adapter.
- **Power**: the pedal runs on its 9 V adapter. The phone cannot charge on the same port unless a powered hub sits
  between them.
- **Pedal setting**: "Channels" must be 6 in / 4 out (the factory setting). The 2 in / 2 out descriptors have no
  MIDI interface.
- **Audio**: the pedal is also a USB sound card, so Android is likely to play the phone's sound through it. That
  is useful for backing tracks and a surprise for a notification. The app itself opens no audio.
- **What Android does not give**: exclusive MIDI input is one app at a time; no access to a pedal without USB
  host support; the Android emulator has no USB, so hardware behaviour can only be checked on a real phone.

### What remote-first changes

- **Technology**: reuse stands. A small Kotlin client could talk to the service without Python, but iOS shares
  the Python client and dispatcher, and the cable needs the Python core anyway.
- **Order of releases**: the computer connection comes first; the cable follows (spec Q12).
- **Order of trials**: first that Python starts on the phone, with acceptable start time and size and a working
  `ssl`: it gates **both** ways now. Then the MIDI trial, which gates only the cable. Neither waits for another
  session. The trial against the service waits for the service and the shared code.

## Technical Context

**Language/Version**: Kotlin (shell and bridges), Python 3.15 as on iOS (Studio's core, unchanged), TypeScript and
Svelte 5 (screens).

**Primary Dependencies**: Chaquopy (Python in Android, MIT), AndroidX WebKit. No new Python or web packages.

**Storage**: Studio's data folder inside the app's private storage (settings, vault). User files through Android's
file picker and share sheet.

**Testing**: `studio/run_tests.py` on the computer; JVM unit tests for the Kotlin bridges; instrumented tests on an
Android emulator against the emulated pedal over a debug-only network transport.

**Target Platform**: Android 7 (API 24, Chaquopy's minimum) or later; `arm64-v8a`, plus `x86_64` for emulators.

**Project Type**: mobile app around an existing core.

**Constraints**: local network or cable only, no internet or account needed; no telemetry; constitution principles
I to V.

**Performance Goals**: SC-001 to SC-004 of the spec.

## How it fits together

```text
 Phone screens (Svelte, studio/ui/src/phone/)        shared with iOS
        |  window.pywebview.api.NAME(...)            same calls as the desktop page
 Bridge shim (contracts/bridge.md)                   allow list, JSON both ways
        |
 Mobile host (studio/waveod_studio/mobile/)          shared with iOS
        |
 webapp.Api -> protocol.py -> usb/htmidi.py          unchanged Studio core
        |
 usb/androidmidi.py  <-> MidiBridge.kt               contracts/midi-port.md
        |
 android.media.midi  <-> USB  <-> pedal
```

The UI already talks through one interface (`Backend` in `studio/ui/src/lib/api.ts`) and finds it at
`window.pywebview.api`. Providing that object on the phone means `api.ts` needs no change.

## Keeping in step with Studio

- The APK build takes Python and UI sources straight from `studio/`. There is no copy under `android/`.
- The app's version and the protocol it speaks come from those sources.
- A test requires every operation in `api/registry.py` to be listed as offered or left out: a new one fails the
  test until someone decides.
- `docs/studio_api.md` stays the contract for the screens; `tests/test_api.py` already keeps it true.
- A change to a shared file is checked by Studio's tests on Windows, macOS and by the phone tests.

## Changes to shared code

Small and listed, so the desktop app is not put at risk. The iOS work makes them (see "Shared with iOS"):

| File | Change | Why |
|---|---|---|
| `usb/htmidi.py` | on Android, take `Port` / `list_ports` from `usb/androidmidi.py` (as for CoreMIDI) | principle II |
| `webapp.py` `_ask_path` | move behind the window object; today it imports `webview` | no pywebview on a phone |
| `studio/waveod_studio/mobile/` | new: host start-up, `dispatch.py`, offered list, file dialog adapter | shared with iOS |
| `studio/ui/phone.html`, `studio/ui/src/phone/`, `vite.phone.config.ts` | new: phone screens and their own build | desktop bundle untouched |
| `.github/workflows/` | add the Android build and tests | later, with the first release |

Checked on 2026-12-27: `webapp` and `protocol` import on the computer with `tkinter`, `webview`, `sounddevice`
and `certifi` blocked. That is not the same as running on Android.

## Shared with iOS (`specs/008-ios-app`)

The iOS plan (branch `ios-app`, not approved either) reached the same choice independently: Studio's core and page,
no second protocol.

- **Written once, under `studio/`**: `waveod_studio/mobile/` (dispatcher, offered and left-out list, host
  interface for file pickers and the data folder), the phone layouts, a fake pedal with recorded answers, and the
  way `htmidi` takes its port from the host.
- **Separate**: `android/` and `ios/`, shells only. iOS reuses `usb/coremidi.py`; Android needs `androidmidi.py`.
- **Same Python version** on both: iOS plans CPython 3.15; Chaquopy lists 3.15 (confirm in the trial).
- **Who writes the shared parts** (decided 2026-12-27, iOS comes first): the iOS work, on `ios-app`. Nothing
  shared is written on `android-app` until it exists; this branch then takes it over by rebase or merge.
- **Until then, Android may only** set up `android/`, write its own `MidiBridge.kt` and `usb/androidmidi.py`, and
  run the trial, without editing `usb/htmidi.py` or any other shared file.
- **Differences to settle** (spec Q10): iOS puts chain building and save in its first release and plans a
  firmware update as its last phase; this plan builds chain editing after save and leaves firmware out.
- If either trial fails, that platform can change its transport alone first; only if Python itself fails does the
  shared approach change.

## Constitution Check

| Principle | Status |
|---|---|
| I. Every platform keeps working | Pass, with care: shared edits are the two seams above, covered by existing tests on both desktops |
| II. Platform code is isolated | Pass: Android code in `android/` and `usb/androidmidi.py` |
| III. Tests run without hardware | Pass: fake bridge and emulated pedal; anything needing an Android SDK skips with a message |
| IV. User data and the pedal come first | Pass: same file formats and confirmations; no firmware update in the first release |
| V. Small dependencies | Needs your OK: Chaquopy and AndroidX WebKit are Android-only build and runtime parts, listed in `THIRD_PARTY.md`; the core stays on the standard library |

The constitution names Windows and macOS only. Adding Android (and iOS) to principle I is an amendment by pull
request (1.0.0 to 1.1.0). Re-checked after design: no further violations.

## Project Structure

```text
specs/007-android-app/   spec.md plan.md research.md data-model.md quickstart.md tasks.md contracts/ checklists/
android/                 Gradle project
  app/src/main/kotlin/   MainActivity, MidiBridge, FileBridge, WebBridge
  app/src/test/          JVM tests
  app/src/androidTest/   emulator tests
studio/waveod_studio/usb/androidmidi.py
studio/waveod_studio/mobile/
studio/ui/src/phone/
studio/tests/test_androidmidi.py, test_mobile.py
```

## Phone screens

Portrait first, three default views at the bottom: **Presets** (banks and search), **Stomp** (the preset's blocks
as large switches, with a second control on each for its settings) and **Scenes** (large scene buttons). Volume,
tempo, connection, settings, files and about are one step away. Chain building and routing are not default views;
routing gets a landscape view. These screens are shared with iOS and written by the iOS work: the three views are
the owner's requirement for both apps.

## Phases

| Phase | Gets you | Stories | Waits for |
|---|---|---|---|
| 1 | tools installed (done), empty app on your phone | | |
| 2 | Python on the phone, then the read-only cable trial | 9 | your phone and go-ahead |
| 3 | computer trial and foundation | | the service contract and the iOS shared code |
| 4 | presets, stomp and scenes through the computer | 1, 2 | phase 3 |
| 5 and 6 | save, name, build the chain | 3, 4 | phase 4 |
| 7 | direct cable | 9 | phases 2 and 4 |
| 8 | customizing and MIDI settings | 10 | phase 4 |
| 9 to 12 | files, settings and themes, captures, assistant | 5 to 8 | phase 4 |

## Testing without hardware

1. `test_androidmidi.py`: a fake Kotlin bridge; split and merged SysEx, clock bytes in the middle of a message,
   unplug during a call, port held by another app.
2. `test_mobile.py`: allow list against the registry, refused operations, errors as the page expects them.
3. JVM tests: the byte queue and device selection.
4. UI in a desktop browser at phone size with Studio's demo backend.
5. Both mobile apps: a fake pedal that replays answers recorded from the emulator.
6. Computer connection: the Android emulator against the service over a pretend pedal, once the service exists.
7. Android emulator, cable code: the app connects over TCP to the firmware running in `tools/emu.py` on the computer. The
   transport exists only in debug builds.

Only a real phone can prove: USB host, cable, MIDI throughput, audio routing, backgrounding. `quickstart.md`
lists those checks; the ones that write to the pedal wait for your go-ahead.

## Risks

| Risk | Effect | Answer |
|---|---|---|
| `ssl` or start time under Chaquopy is poor | the computer connection suffers too | phase 2 measures both first; fallback is a Kotlin client |
| The computer service and shared code are other sessions' work | no Android screens for a while | run the cable trial meanwhile |
| Another device on the network controls the pedal | unwanted changes on stage | pairing required (FR-015) |
| Android loses or delays SysEx under load (cable) | timeouts, failed backups | phase 2 sends thousands of reads first |
| Start time or size with embedded Python is poor | weak first impression | measure in phase 2; limits: under 3 s cold start, under 80 MB installed (proposal) |
| Knobs feel sluggish (web view, then Python, then USB) | story 2 fails | measure in phase 2; send only the latest value while dragging |
| The phone kills the app during a restore | half-restored presets | foreground service for long operations, and take a backup first |
| `android-app` sits on `integration`, 51 commits ahead of `development` | it cannot merge before them | stay based on `integration`; rebase when it lands |
| Spec number 007 is already used by `007-local-model` | confusion | kept as asked; renumber to 009 if you prefer |
