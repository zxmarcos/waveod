# Tasks: waveod for iPhone and iPad

**Input**: [spec.md](./spec.md), [plan.md](./plan.md), [research.md](./research.md), [contracts/bridge.md](./contracts/bridge.md)

**Format**: `[ID] [P?] [Story?] Description`. **[P]** can run in parallel. **HW** needs a real device or pedal and
a go-ahead first; **HW-WRITE** also writes to the pedal. Tests are part of the work (constitution III).

## Phase 0: Setup

- [x] T001 Add an Apple ID in Xcode (license accepted, Xcode 27.3 installed)
- [ ] T002 Developer Mode on the iPhone 15 and the iPad; connect and trust (iPad done 2026-12-27: the app, on demo data, runs on an iPad 10th generation, iPadOS 26.7.1; iPhone open)
- [x] T003 Answer the open questions, update the documents

## Done: direct USB trial, simulator part ([spike.md](./spike.md))

- [x] T004 `ios/Scripts/fetch_python.sh`, pinned runtime
- [x] T005 Minimal app that runs Python in the simulator
- [x] T006 `ctypes` and CoreMIDI in the simulator
- [x] T007 `htmidi` / `coremidi` on `ios`, with tests

## Phase 1: Remote trial (gate)

- [x] T008 With the service work: `remote/client.py` available, contract version 1, who writes what
- [ ] T009 Trial app: find the service, pair with `client.py`, call `presets` and `load`
  - Done in the app itself, against a stand-in computer; the real service with a pedal is not tried.
- [ ] T010 **HW** iPhone on Wi-Fi: tap to sound, sleep and wake, network change; record in `spike.md` (changes which preset plays, stores nothing)

## Phase 2: Foundation

- [x] T011 [P] `studio/ui/phone.html`, `src/phone/`, `vite.phone.config.ts`: shell, navigation, safe areas, iPad widths
- [x] T012 The page's connection and event interface, with the demo backend
- [ ] T013 `SchemeHandler.swift`, `WebShell.swift`, `Bridge.swift`, `studio/waveod_studio/mobile/` using the service work's `dispatch.py`; the trial screen leaves the release build (done: scheme handler and web view on demo data; open: bridge and dispatcher)
- [ ] T014 `studio/tests/test_mobile.py`: allow check, targets, `RemoteApi` target against a service on localhost
- [ ] T015 [P] `ios/WaveodTests`: bridge round trip
- [ ] T016 [P] CI: simulator build and tests, phone page `npm run check`

## Phase 3: First release, US1 to US3 (P1)

- [ ] T017 [US1] `Discovery.swift`, `Keychain.swift`, pairing screen with the 6 digit compare, reconnect, the reasons of acceptance scenarios 1.3 and 1.4; `Info.plist` local network entries
  - Done as `Computer.swift` (Keychain, bridge), `PythonHost.swift` and `Servers.svelte`; discovery is the port scan, not DNS-SD yet.
- [ ] T018 [US2] Presets layout: bank, four presets, bank up and down, preset list (screen built on demo data; open: real connection)
- [ ] T019 [US2] Scenes layout (screen built on demo data; open: real connection)
- [ ] T020 [US2] Stomp layout from `live_state` (screen built on demo data; open: real connection)
- [ ] T021 [US2] Follow the pedal's changes from events
- [ ] T022 [US3] Quick knobs, volume, tempo, block parameters (volume, tempo, tap and block parameters built on demo data; open: quick knobs, real connection)
- [ ] T023 [US3] Save with confirmation; unsaved changes warning (both confirmations built on demo data; open: real connection)
- [ ] T024 [P] Translations, `tools/i18n.py check --strict`, demo mode (translations and demo mode done for the screens so far)
- [ ] T025 **HW** Stories 1 to 3 on the iPhone and iPad against the pedal
- [ ] T026 **HW-WRITE** Save to a spare preset place and read it back in Studio

## Phase 4: US4, your own surface (P2)

- [ ] T027 [US4] Layout model and storage, with tests
- [ ] T028 [US4] Edit mode: add, change, move, remove, restore defaults
- [ ] T029 [US4] MIDI tiles (needs the service's MIDI operation)
- [ ] T030 **HW** Tiles checked on the pedal, `MIDI in` set both ways

## Phase 5: US5, direct USB (P3)

- [ ] T031 Dispatcher's local target: `webapp.Api` start-up on the phone
- [ ] T032 `test_mobile.py`: every operation allowed or left out for the local target
- [ ] T033 Host interface for file dialogs and data folder (`webapp.Api._ask_path`, `paths.py`)
- [ ] T034 [P] Pedal test transport
- [ ] T035 "Computer or cable" choice; CoreMIDI only when cable is chosen
- [ ] T036 [US5] Connect screen: cable help and the reasons of scenario 5.2
- [ ] T037 **HW** `Pedal().info()` on the iPhone; `platform.machine()` and alignment
- [ ] T038 **HW** Power, audio routing, unplug, background, iPad
- [ ] T039 **HW** Stories 2 and 3 over the cable
- [ ] T040 **HW-WRITE** Save over the cable
- [ ] T041 **HW** 1,000 read-only requests of mixed size and a long flash read: count failures

## Phase 6: US6 and US7 (P4, P5)

- [ ] T042 [US6] Settings and EQ
- [ ] T043 [US6] Rename, reorder, copy, delete, restore
- [ ] T044 [US6] `Files.swift`, backup, restore, import, export (built, tried against a stand-in computer)
- [ ] T045 [P] [US7] Chain building, then IRs, captures, modules, favorites, drums, themes, memory, compare, controls editor, one task each when reached
- [ ] T046 **HW-WRITE** Each writing screen checked on the pedal

## Phase 7: US8, firmware (P6)

- [ ] T047 [US8] Update flow and tests of interruption
- [ ] T048 **HW-WRITE** Fast, bootloader, and one interrupted and recovered, with a computer ready

## Phase 8: Release

- [ ] T049 [P] `ios/README.md`, `THIRD_PARTY.md`, license notices (done: the build guide; open: the rest)
- [ ] T050 [P] App icon, `PrivacyInfo.xcprivacy`
- [ ] T051 Constitution amendment adding iOS (1.1.0)
- [ ] T052 Deferred until publishing is wanted: paid membership, TestFlight, review notes

## Dependencies

Phase 0, then 1 (needs the service), then 2 and 3. T011, T012 and the layouts on demo data can start before the
service exists. Phase 4 needs 3. Phase 5 needs 2. Phases 6 and 7 need 5 or the service's support.

## MVP

T001, T002, T008 to T026: a paired phone as a Presets / Stomp / Scenes remote with easy adjustments.
