# Tasks: waveod for Android

**Input**: `specs/007-android-app/` (plan.md, spec.md, research.md, data-model.md, contracts/, quickstart.md)

**Tests**: included (requested). Write each test before its code and see it fail.

**iOS first** (decided 2026-12-27): tasks marked **[iOS]** are written by the iOS work (`specs/008-ios-app`).
Here they mean: wait for them, take them over, and add only what Android needs. Do not start them on
`android-app` before they exist.

**Built 2026-12-27**: the iOS screens and its shared Python are on `android-app`, so the [iOS] screen tasks for
presets, stomp, scenes, controls and pairing arrive with them; their boxes stay with the iOS work. The shell is
`MainActivity.kt`, `Shell.kt`, `Credentials.kt` and `android_host.py` (T014, T015, T065). The server is found by a
scan, not `NsdManager`. No local network permission is needed while `targetSdk` is 36. Still open: a walk through on
a real phone and tablet with the pedal (T012, T029, T064), instrumented tests, and the cable in the screens.

**Gates**: **[OK]** needs the owner's go-ahead first (an install, a phone, or the pedal). No task writes to the
pedal's storage without it.

## Phase 1: Setup

- [x] T001 **[OK]** Install Android Studio and its SDK (spec Q2); record versions in `specs/007-android-app/quickstart.md`
- [x] T002 Create the Gradle project in `android/` (application id from spec Q7, minSdk 24, `arm64-v8a` and `x86_64`), with `android/.gitignore`

## Phase 2: Trials on the phone (can run now)

Android-only files. T003 to T006 (Python on the phone) gate both ways of connecting; the MIDI tasks after them
gate only the cable (story 9).

- [x] T003 Add Chaquopy to `android/app/build.gradle.kts`, taking Python sources from `studio/` with no copy
- [x] T004 [P] Add Chaquopy and AndroidX WebKit to `THIRD_PARTY.md`
- [x] T005 Throwaway screen in `android/app/src/main/kotlin/` that imports `waveod_studio.protocol` and `ssl` and shows the result
- [x] T006 **[OK]** Run it on a real phone (no pedal): record cold start, APK size and that `ssl` can read a server certificate, in `specs/007-android-app/research.md`
- [x] T007 First version of `android/app/src/main/kotlin/MidiBridge.kt` per `contracts/midi-port.md`
- [x] T008 First version of `studio/waveod_studio/usb/androidmidi.py`; the trial puts it in place of `htmidi.Port` at run time, leaving `htmidi.py` unedited
- [x] T009 **[OK]** On a real phone, read-only: connect, `info`, 5000 reads of the list and the rig; record cables that work, lost messages, and round-trip time in `specs/007-android-app/research.md`
- [x] T010 Decide with the owner: direct cable stays with Python on the phone, or plan.md changes

## Phase 3: Foundation for the computer connection (waits for the service contract and the iOS shared code)

- [ ] T011 Read the network API contract of `specs/010-remote-service` (not Android work), check it against "What Android needs from that design" in `plan.md`, and report gaps to its owner
- [ ] T012 Trial on a real phone: find the computer, connect, read presets; record the time to connect and to see a footswitch press in `specs/007-android-app/research.md`
- [ ] T013 [P] JVM tests for reconnect, version mismatch and refused permission in `android/app/src/test/`
- [x] T014 Discovery (`NsdManager`), local network permission, Keystore storage and event forwarding in `android/app/src/main/kotlin/`, per `specs/010-remote-service/contracts/remote-api.md`; the client itself is the shared Python one
- [x] T015 `android/app/src/main/kotlin/WebBridge.kt` and `MainActivity.kt`: bundled assets only, `window.pywebview.api` shim, external links to the browser
- [x] T016 Phone build (the page and its Vite config come from the iOS work): `studio/ui/phone.html`, `studio/ui/vite.phone.config.ts`, `studio/ui/src/phone/App.svelte`, wired into the Gradle build
- [x] T017 Run `python studio/run_tests.py`, `npm run check` and `npm run build` in `studio/ui`; the desktop result is unchanged

## Phase 4: US1 and US2 through the computer (P1)

**Test**: against the service over a pretend or emulated pedal, switch a preset, a stomp and a scene, and change a
setting; a change made on the pedal appears.

- [ ] T018 [US1] Instrumented test for set-up, connect, list and load in `android/app/src/androidTest/`
- [ ] T019 **[iOS]** [US1] Set-up and connection screen (computer or cable, each missing part named) in `studio/ui/src/phone/Connect.svelte`
- [ ] T020 **[iOS]** [US1] Presets screen with banks and search in `studio/ui/src/phone/Presets.svelte`
- [ ] T021 [US1] Attach and detach events, foreground and background, keep screen on, in `MainActivity.kt`
- [ ] T022 **[iOS]** [P] [US1] About screen with the app, Studio and pedal versions (FR-008) in `studio/ui/src/phone/About.svelte`
- [ ] T023 **[iOS]** [P] [US1] Phone texts in the five languages in `i18n/`; `python tools/i18n.py check --strict` passes
- [ ] T024 [US2] Instrumented test for block toggle, parameter edit and volume in `android/app/src/androidTest/`
- [ ] T025 **[iOS]** [US2] Stomp view, touch targets of 48 dp or more (FR-013), in `studio/ui/src/phone/Stomp.svelte`
- [ ] T026 **[iOS]** [US2] Scenes view in `studio/ui/src/phone/Scenes.svelte`
- [ ] T027 **[iOS]** [US2] Block settings with touch knobs (reusing `lib/knobmove.ts`), latest value only while dragging, in `studio/ui/src/phone/Block.svelte`
- [ ] T028 [US2] Volume, tempo and the unsaved mark on the three views
- [ ] T029 [US2] **[OK]** Walk through stories 1 and 2 on a real phone with the computer and the pedal; record results

**Checkpoint**: first version worth installing.

## Phase 5: US3, save and name (P2)

- [ ] T030 [US3] Tests for save and rename, including the confirmation, in `android/app/src/androidTest/`
- [ ] T031 **[iOS]** [US3] Save sheet (place picker, names what is replaced) and rename in `studio/ui/src/phone/Save.svelte`

## Phase 6: US4, build the chain (P2)

- [ ] T032 **[iOS]** [US4] Tests for add, move, replace, remove and a refused edit in `studio/ui/src/phone/` against the demo backend and `androidTest/`
- [ ] T033 **[iOS]** [US4] Block browser and favorites in `studio/ui/src/phone/Browser.svelte`
- [ ] T034 [US4] Move, replace and remove in `Stomp.svelte`
- [ ] T035 **[iOS]** [US4] Scene editing and the landscape routing view in `studio/ui/src/phone/Routing.svelte`

## Phase 7: US9, direct by cable (P2)

- [ ] T036 [P] [US9] `studio/tests/test_androidmidi.py`: fake bridge; split and merged SysEx, real-time bytes, overflow, unplug, port busy
- [ ] T037 **[iOS]** [P] [US9] `studio/tests/test_mobile.py`: every operation in `studio/waveod_studio/api/registry.py` offered or left out, refused names, error shape, per `contracts/bridge.md`
- [ ] T038 [P] [US9] JVM tests for the byte queue and device selection in `android/app/src/test/`
- [ ] T039 [US9] Finish `androidmidi.py` and `MidiBridge.kt` until T036 and T038 pass
- [ ] T040 **[iOS]** [US9] `studio/waveod_studio/mobile/dispatch.py` and `host.py`: start `webapp.Api`, dispatch, offered list, errors
- [ ] T041 **[iOS]** [P] [US9] Fake pedal replaying answers recorded from the emulator, under `studio/tests/data/`
- [ ] T042 **[iOS]** [P] [US9] Debug-only TCP transport for the cable code: `tools/emu_bridge.py` (serves the emulated pedal) and `studio/waveod_studio/mobile/netport.py`, absent from release builds, with a check that says so
- [ ] T043 **[iOS]** [US9] Connection screen with a cause and remedy per phase of `data-model.md`, including the 2 in / 2 out hint, in `studio/ui/src/phone/Connect.svelte`
- [ ] T044 [US9] **[OK]** Quickstart checks 1 to 7 on a real phone; record results

## Phase 8: US10, make the remote your own (P3)

- [ ] T045 [US10] Settle spec Q11, then add acceptance scenarios to `spec.md` and tests
- [ ] T046 **[iOS]** [US10] MIDI and footswitch settings and the arrangement of the views in `studio/ui/src/phone/`

## Phase 9: US5, backups and preset files (P3)

- [ ] T047 **[iOS]** [US5] Test that files made on the phone read back with Studio's readers, and the reverse, in `studio/tests/test_mobile.py`
- [ ] T048 **[iOS]** [US5] Move the file dialog behind the window object in `studio/waveod_studio/webapp.py`; Studio tests pass
- [ ] T049 [US5] `android/app/src/main/kotlin/FileBridge.kt` and `studio/waveod_studio/mobile/files.py` per `contracts/bridge.md` (the Python part comes from the iOS work), including opening `.wvp` and `.wvpack` from other apps
- [ ] T050 **[iOS]** [US5] Copy, move, erase with undo, backup, restore with progress (foreground service) in `studio/ui/src/phone/Library.svelte`

## Phase 10: US6, settings, controls, themes (P3)

- [ ] T051 [US6] Acceptance scenarios added to `spec.md`, then tests
- [ ] T052 **[iOS]** [US6] Global settings and EQ, controls, themes in `studio/ui/src/phone/{Settings,Controls,Themes}.svelte`

## Phase 11: US7, captures, IRs, modules, drums (P4)

- [ ] T053 [US7] Acceptance scenarios added to `spec.md`, then tests
- [ ] T054 **[iOS]** [US7] Screens in `studio/ui/src/phone/{Captures,Modules,Drums}.svelte`
- [ ] T055 [US7] NAM to Clone conversion: build `tools/clonefit` for Android or leave it to the computer (decide)

## Phase 12: US8, assistant (P5)

**TODO** (not built): through MCP on the computer with the service, or an online model (`spec.md`, story 8). Revisit
T056 to T058 against that first: T057 is only needed if a key is ever kept on the device.

- [ ] T056 [US8] Acceptance scenarios added to `spec.md`, then tests
- [ ] T057 [US8] Android key storage behind `studio/waveod_studio/keychain.py`
- [ ] T058 **[iOS]** [US8] Assistant screen in `studio/ui/src/phone/Assistant.svelte`

## Phase 13: Before a first release

- [ ] T059 [P] CI job building the APK and running tests in `.github/workflows/`
- [ ] T060 [P] Cable and pedal setting in `android/README.md` (build, install, pairing and limits are there)
- [ ] T061 Constitution amendment naming Android in principle I (`.specify/memory/constitution.md`, by pull request)
- [ ] T062 **[OK]** Release signing with the owner's key, kept out of the repository; store or APK per spec Q6
- [ ] T063 **[OK]** Write checks of `quickstart.md`, after a backup taken with desktop Studio

## Added for parity with iOS (`specs/008-ios-app/features.md`)

- [ ] T064 Bundle the phone build (`studio/ui/dist-phone`, from the iOS work) and check knobs, sliders and both screen sizes on a phone and a tablet emulator
- [x] T065 [P] Server scan on TCP 47815 in `android/app/src/main/kotlin/`, answering the page as `ios/Waveod/ServerScan.swift` does (`contracts/bridge.md`), with the local network permission; a server with `tls=0` is shown as unencrypted and connected to only as FR-023 says
- [ ] T066 Check the tablet Configuration screen by touch, screen by screen, held both ways; record what does not work

## Order

Phase 1, then Phase 2 (now) and Phase 3 (when the service contract and the shared code exist) in either order. Then Phase 4, then 5 and 6.
Phase 7 needs Phases 2 and 4. Phases 8 to 12 each need Phase 4; Phase 11 also needs the file bridge in Phase 9.

Parallel: the JVM tests beside the screens; CI and `docs/android.md` at the end.

With iOS: the **[iOS]** tasks come from that work. The Android branch in `htmidi.py` is added once `ios-app` has
made its own change there.
