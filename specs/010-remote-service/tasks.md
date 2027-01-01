# Tasks: waveod service

**Input**: [spec.md](./spec.md), [plan.md](./plan.md), [research.md](./research.md),
[data-model.md](./data-model.md), [contracts/remote-api.md](./contracts/remote-api.md)

Format: `[ID] [P?] [Story] task (requirement)`. `[P]` can run beside others. **HW** needs the real pedal and a
go-ahead. Not started until the documents are approved. Paths are under `studio/waveod_studio/` unless given.

## Phase 1: Foundation

- [x] T001 `service` extra with `cryptography` in `studio/pyproject.toml`, entry in `THIRD_PARTY.md`
- [x] T002 [P] `remote/wire.py`: line framing, limits, contract number, error codes (FR-015, FR-042)
- [x] T003 [P] `remote/certs.py`: key and certificate, user-only files, fingerprint (FR-012)
- [x] T004 [P] `remote/pairing.py`: `remote.json`, window, commit and code, token hashes, removal (FR-013, FR-014)
- [x] T005 `remote/policy.py`: the two levels and argument checks (`edit` op, `usb_mode`, `eq_profiles` op)
  (FR-020 to FR-025); `studio/tests/test_remote_policy.py` checks it against `api/registry.py`
- [x] T006 `remote/server.py`: TLS listener, private addresses only, handshake, dispatch, rate limits, `closing`
  (FR-010, FR-011, FR-015)
- [x] T007 `remote/client.py` for the apps: code before Allow, credentials to the caller, event callback, stdlib
  only, no repeated calls; `dispatch.py`; the pairing test vector
- [x] T008 `studio/tests/test_remote_server.py`: loopback with a fake `Api`: off means no socket, unpaired and
  removed refused, wrong fingerprint, code mismatch through a relay, limits, public address refused

## Phase 2: US1, pair and control

- [x] T009 [US1] `remote/live.py` and `live_state` in `api/layouts.py`: poll without queueing, send on change,
  meters on demand (FR-030, FR-031)
- [x] T010 [US1] `remote/service.py` and the `service run|status` command (`--emu`, `--port`); log without secrets
  (FR-001)
- [x] T011 [US1] `api/remote.py`: the panel's operations; refused remotely (FR-021, FR-024)
- [x] T012 [US1] Studio's Remote control panel: on/off, pairing with the code and Allow, devices and levels;
  demo backend; `i18n/*/studio-remote.json` (FR-040)
- [x] T013 [US1] Registry, `api.ts`, `types.ts`, regenerate `docs/studio_api.md`
- [x] T014 [US1] `studio/tests/test_remote_emu.py`: pair, state, load against the emulator; skips without firmware

## Phase 3: US2, the three surfaces

- [x] T015 [US2] `api/layouts.py`: defaults, `layouts`, `layout_save`, `layout_delete`, validation,
  `layouts` event (FR-032, FR-033)
- [x] T016 [US2] `run_action` for `preset`, `preset_step`, `scene`, `block`, `bpm` (FR-034)
- [x] T017 [US2] `studio/tests/test_layouts.py`: defaults, styling, reset, limits, each action's pedal call
- [x] T036 [US2] `footswitch`, `mode` and the adjusting actions; only the eight keys; press and release far enough
  apart to be seen (emulator), what the switches do on other screens of the pedal (FR-034)
- [x] T024 [US4] The `edit` level end to end; tests for every operation of both tables and a sample of refused ones
  (FR-022, FR-023)
- [x] T018 [US2] Note for the app sessions: contract final, how to run against the emulator

## Phase 4: US3, always there

- [x] T019 [US3] `remote/owner.py`: the two locks; `webapp.py` takes `pedal.lock`; `cli.py` and `app.py` take
  `studio.lock` (FR-002)
- [x] T020 [US3] Handover in `service.py` and the Studio window, port rebinding on both platforms (FR-003)
- [x] T021 [US3] `studio/tests/test_remote_owner.py`: two processes, one killed
- [ ] T022 [P] [US3] `remote/discovery.py`: spike Windows first, then both
- [x] T023 [P] [US3] `remote/autostart.py`, `service login on|off`, the panel's switch, repair on start (FR-004)

## Phase 5: US5, custom and MIDI

- [x] T025 [US5] MIDI actions: channel from settings, `py.midi_not_usb`, bytes built from checked numbers, the
  pedal's echo ignored (FR-026)
- [x] T026 [US5] `tap`, `tuner`, `looper`, `drums`, `ctrl`; custom layouts
- [x] T027 [US5] Tests: bytes per action, bad numbers refused

## Phase 6: Finish

- [x] T028 `tools/package_studio.py` and `launcher.py`: the service in the packaged app
- [x] T029 [P] `docs/remote.md`, `studio/README.md`, `CHANGELOG.md`
- [x] T030 Security review of `remote/`
- [ ] T031 All tests on macOS and Windows; with remote control off Studio behaves as before (FR-041)
- [ ] T032 **HW** macOS: footswitch and MIDI actions reach the pedal and its TRS output; latency (SC-001, SC-002)
- [ ] T033 **HW** Windows: the same, and short messages through `htmidi.Port.send`
- [ ] T034 **HW** one save from a phone to a preset place the owner names
- [ ] T035 Real phone: pairing, discovery, reconnect, firewall prompts (SC-003, SC-004, SC-005)

## Phase 7: Full access (added after approval)

- [x] T036 The `full` level: allow list, TLS only, grant with a warning (FR-021, FR-024)
- [x] T037 Files by upload and download; no path of the computer from a remote (FR-028)
- [x] T038 Firmware writes confirmed in Studio's window (FR-027)
- [x] T039 Tests: allow list, path checks, transfer, confirmation; export, delete, import and backup on the emulator
- [ ] T040 **HW** a firmware update started from a phone and confirmed at the computer

## Dependencies

Phase 1 first. Phase 2 needs 1; phase 3 needs 2. Phases 4 and 5 need 3 and are independent. T032 to T035
need hardware; T035 needs an app that can pair.

T022 and T031 stay open: nothing has run on Windows yet (discovery, locks, login entry, MIDI short messages).
