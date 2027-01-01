# Tasks: ESP32 bridge

Format: `[ID] [P?] [Story] task (requirement)`. `[P]` can run beside others. **HW** needs a board or the pedal and
a go-ahead.

Host tests (no board, no pedal, no ESP-IDF): `cmake -S esp32/tests -B build-esp32 && cmake --build build-esp32 &&
ctest --test-dir build-esp32 --output-on-failure`. `-DBOX_SANITIZE=ON` adds address and undefined behaviour checks, `-DLVGL_DIR=<a copy>` replaces the LVGL submodule.
The screen test leaves its pictures in `build-esp32/screens`.

## Phase 0: USB link check (nothing that runs on a board starts before T005; host work may)

- [x] T001 Pedal firmware: 64 byte MIDI endpoints at full speed, host tests, ARM build (branch `usb-full-speed`,
  uncommitted, its own change)
- [x] T002 **HW** Flash the pedal with it. With a test build holding the port to full speed (`PFSC`), check the
  MIDI port from a computer; with the normal build, check the connection is still high speed
- [x] T003 ESP-IDF installed (5.4.5, unpatched, in `~/esp/esp-idf`); an empty app builds for the Waveshare board with
  `CONFIG_USB_HOST_CONTROL_TRANSFER_MAX_SIZE` raised to 512 or more. The core builds with the board's compiler; `app_main` only logs flash and PSRAM size
- [ ] T004 **HW** Read the board's flash size; check `EXIO5` default, and 5 V on the native port from the UART port.
  Flash read: 8 MB; a test app flashed and ran; the pedal works on the native port with `EXIO5` driven low and the board
  powered at the UART port (2026-12-28). `EXIO5`'s level before the app sets it and the 5 V were not measured
- [x] T005 **HW** Board with the pedal: log speed and descriptors, claim MIDI, then `INFO` and `RIG`, a long reply
  (`LIST`), 1,000 repeats with no lost packet. Passed
  2026-12-28: full speed, 437 byte configuration, endpoints of 64 bytes, `LIST` reply in 91 ms, 1,000 requests in
  3.5 s with none failed

## Phase 1: Foundation

- [x] T010 `esp32/core`: packet framing and LZO, tested against the pedal's `editor/link.c` (FR-001, FR-032)
- [x] T011 `esp32/core`: info, rig, block, catalog, presets, load, edit, meters, settings; answers compared with
  `protocol.py` on the same data (FR-001, FR-002)
- [x] T012 [P] `esp32/core`: operation table, levels and argument checks, after `remote/policy.py` (FR-003)
- [x] T013 [P] `tools/i18n.py`: a C table for the box's texts; `check --strict` passes (FR-030). Screen texts come with
  T031

## Phase 2: US1, the link

- [ ] T020 [US1] `esp32/usb_link`: host MIDI, reconnect, speed and mode errors. Works with the pedal, and finds it again after
  its cable is pulled and put back (2026-12-28). The speed and mode errors not tried (a component named `usb` would hide ESP-IDF's own)
- [ ] T021 [US1] Pedal task: owns the core's box and server, calls `wv_box_connect` while nothing is connected, and
  `wv_server_tick` (the state poller and `live_state` are in the core already). Written (`main/pedal_task.c`) for the
  screen; the server is not wired in yet; on the board it starts and connects to the pedal
- [ ] T022 [US1] **HW** Unplug, replug, pedal restart, a pedal without the full speed change, changes made on the pedal.
  Unplug and replug passed (2026-12-28); the rest is left

## Phase 3: US2, touchscreen

- [x] T030 [US2] `boards/waveshare_lcd7`: panel, touch, expander, USB selected. Flashed: boots, touch controller at 0x5D, USB and pedal
  work; picture and touch confirmed on the board
- [x] T031 [US2] Screens: presets, scenes, blocks, main values; confirm before a save (FR-004). Written; taps and
  pictures checked on a computer (`tests/test_ui.py`); flashed and confirmed on the board by the user
- [ ] T032 [US2] **HW** Picture stable with Wi-Fi and flash writes

## Phase 4: US3, apps

- [ ] T040 [US3] Wi-Fi set up on the screen; services off by default; factory reset (FR-010, FR-015). Written
  (`main/net.c`, `ui/ui_net.c`); screens checked on a computer. On the board (2026-12-28): turned on, scanned, joined; reset and the
  other network screens not tried
- [ ] T041 [US3] Key, certificate, pairing and code, with specification 010's test vector (FR-012, FR-013). Pairing, code
  and paired devices are done in the core; key, certificate and NVS storage written (`main/identity.c`,
  `main/store.c`), run on the board: made, kept and served. NVS is not encrypted: the Wi-Fi password and key can be read from the flash by someone
  holding the board
- [ ] T042 [US3] TLS listener, handshake, dispatch, events, ping, limits, private peers only (FR-011, FR-014,
  FR-020). Sessions, events, limits and the private peer check are done in the core; the listener is `core/wv_listen.c` (the
  contract tests run through it, without TLS) and TLS `main/identity.c`. On the board: TLS 1.2 handshakes from a
  computer in about 0.6 s. With Wi-Fi on, internal memory ran out until the draw buffer moved to PSRAM and Wi-Fi was
  given fewer buffers; 78 KB stay free (57 KB in one piece) with no session open. Pairing on the
  board (2026-12-28): window opened and ALLOW pressed, the user's phone paired and controls
  the pedal
- [ ] T043 [US3] [P] mDNS `_waveod._tcp` (needs Espressif's `mdns` component downloaded)
- [x] T044 [US3] `layouts`, `run_action`, `live_state` after `api/layouts.py`
- [x] T045 [US3] Host build of the service: contract tests with `remote/client.py`; refused calls (SC-004)
- [ ] T046 [US3] **HW** iOS and Android apps paired; note what they ask that is refused. One phone paired and controls
  the pedal (2026-12-28); the other app and the refused calls are left

## Phase 5: US4, browser

- [x] T050 [US4] HTTPS and WebSocket per `contracts/web-transport.md` (`core/wv_web.c`; tested without TLS on a
  computer. On the board (2026-12-28): page over HTTPS in 1.8 s, six at once served, unpaired `/api` refused; 58 KB of
  internal memory at the lowest; a browser paired and works, confirmed by the user)
- [x] T051 [US4] The page: WebSocket backend, only listed operations, in flash (FR-021). Written as one plain file
  (`web/index.html`, not gzipped): presets, stomp, scenes, block parameters. Tried in a browser against the test box
- [x] T052 [US4] Tests: origin and host checks, wrong code, cookie removal (`tests/test_web.py`)

- [x] T053 Themes, brightness, warmth and screen saver on the screen; themes on the page. Run on the board, confirmed by the user. The backlight only switches, so brightness darkens the picture

- [x] T054 Blocks coloured by category on the screen and the page, after a design review; the screen saver moves to
  random places; the screen library's memory from PSRAM. Flashed 2026-12-28: boots, pedal and Wi-Fi connect,
  page served; internal memory free about 100 KB (63 KB before), 93 KB at the lowest. Colours and screen saver confirmed by the user

- [ ] T055 Updates over the network (plan.md), both boards. Written, routes tested on a computer. An update over
  Wi-Fi finished on the Nano (user); rollback and the Waveshare not tried

- [x] T056 Headless boards share esp32/boards/headless; a generic ESP32-S3 board (not tried on hardware); guide in
  docs/esp32-build-your-own.md
- [x] T057 Assistant connector through a box: `python -m waveod_studio mcp --box` (studio/waveod_studio/assistant/box.py),
  tested against the core on a computer

- [ ] T058 Box password: sign-in and settings from the home network (plan.md). Tested on a computer; sign-in works on
  the Nano and the Waveshare (user)

## Phase 6: other boards and close

- [ ] T060 [P] `boards/nano_esp32`: light, setup button, headless build. Written and builds; pins and the light's level
  not yet checked on a board
- [ ] T061 Hotspot setup page and pairing for headless boards (plan.md, "Headless boards"), with tests. Written; routes tested on a computer (`tests/test_web.py`), page
  rendered with sample data. Flashed 2026-12-28: a double reset brings the hotspot up (confirmed by the user);
  setup page, pairing, light and add-on screen not yet checked
- [ ] T062 `THIRD_PARTY.md`, `docs/esp32.md` (wiring, power, first set up)
- [ ] T063 **HW** One hour soak (SC-001 to SC-003)
