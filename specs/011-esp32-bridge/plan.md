# Implementation Plan: ESP32 bridge

**Branch**: `esp32-bridge` | **Date**: 2026-12-28 | **Spec**: [spec.md](./spec.md)

## Summary

ESP-IDF firmware in `esp32/`: a portable C core (framing, protocol, JSON operations, pairing) with thin board
layers. Waveshare 7 inch first. The pedal gets a small firmware change for full speed hosts (research R1, branch
`usb-full-speed`), and the USB link is proven before anything is built on it.

## Technical Context

- **Language**: C (C11), ESP-IDF 5.4 or later.
- **Dependencies**: unpatched ESP-IDF (USB host, Wi-Fi, mbedTLS, HTTPS server, NVS; Apache-2.0), Espressif's `mdns`
  component, LVGL 9.2.2 (the submodule already here), `src/editor/lzo.c`. JSON and SHA-256 are small files of the core's own
  (`wv_json.c`, `wv_sha256.c`), so the core builds on a computer with nothing to install. Each outside one goes into
  `THIRD_PARTY.md`.
- **Storage**: NVS (settings, pairings, layouts, key and certificate); gzipped page in its own partition.
- **Testing**: the core built for a computer, run against the pedal's own editor code from the host build, and
  against `waveod_studio/remote/client.py`. No board, no pedal. Skips with a message when a tool is missing.
- **Targets**: ESP32-S3 only (Waveshare 7, Nano ESP32).
- **Constraints**: 8 MB flash (to be read from the board), 8 MB PSRAM, full speed USB, 3 sessions.

## Constitution Check

| Principle | How |
|---|---|
| I Platforms keep working | `studio/` changes are additive (a WebSocket backend for the phone page); its tests run on both. |
| II Platform code isolated | `esp32/core` has no ESP-IDF include; `esp32/main` and `esp32/boards/*` hold it all. |
| III Tests without hardware | host build of the core; nothing opens a real port. |
| IV User data and pedal first | no firmware, flash, erase or restore operations; confirmations; no repeated writes. |
| V Small dependencies | the list above; nothing added to Studio's core. |

The pedal firmware change follows `docs/verification.md` and is a separate change on its own branch.

## Source layout

```text
esp32/
  core/        framing, pedal protocol, operations, pairing, policy (plain C, builds on a computer)
  main/        tasks, Wi-Fi, TLS, HTTPS and WebSocket, mDNS, storage (the sockets' loop is in core)
  usb_link/    USB host MIDI link
  boards/      waveshare_lcd7/ (panel, touch, expander), nano_esp32/
  ui/          LVGL screens (plain LVGL: also built on a computer)
  tests/       host tests
studio/ui/src/phone/   the page's screens, with a WebSocket backend beside the app one
```

## Design

- One task owns the pedal and runs requests one at a time; meters and status never queue behind it.
- A poller reads the state while someone listens, as `remote/live.py` does, and pushes changes to the screen,
  sessions and page. Meters only while asked.
- Operations are one table: name, level and argument counts. Result shapes follow `docs/studio_api.md`. Served so
  far: status, retry, progress, meters, rig, block, catalog, presets, load, edit, drums, drum_play, settings,
  live_state, layouts, layout_save, layout_delete, run_action, and at `edit` set_settings, move, copy. Not yet:
  rename, favorites and the rest of specification 010's lists.
- A line from a device may be 32 KiB, not the 1 MiB the computer's service takes: the largest call the box serves
  is a layout of a few KiB.
- The screen calls the same operations as the network, so there is one path to the pedal.
- Pairing window: opened on the screen, 2 minutes, one device, code and Allow / Refuse on the screen.

## Order

0. **USB link check** (go or no-go): the firmware change on the pedal (done, checked from a computer held to full
   speed), then from the board with read-only requests.
1. Core and host tests.
2. USB link and state on the Waveshare board (US1).
3. Touchscreen (US2).
4. Pairing and JSON service (US3).
5. Web page (US4).
6. Nano ESP32 build.

## Open questions

1. **First board**: Waveshare 7 (recommended: screen for pairing, powers the pedal, spare port for flashing)?
2. **Hardware on hand**: which of the boards, and which USB socket has the pedal?
3. **Headless Nano**: decided 2026-12-28, its own hotspot with a setup page (below).
4. **Web page base**: reuse the phone screens (needs `android-app` merged in first) or write a smaller new page?
5. **Level `full`**: left out entirely. Agreed?

Decided 2026-12-28: ESP32-S3 boards only; the pedal firmware is changed for full speed (so stock firmware is not
supported).

## Headless boards (Arduino Nano ESP32)

A board without a screen gets its setup from a hotspot of its own, opened only by a physical act: reset pressed
twice within a few seconds (or D2 tied to ground). The hotspot is WPA2 with a password of this box: set at build
time (`CONFIG_WV_SETUP_PASSWORD`, kept out of the repository), else made at random and written to the serial log.

- The page `https://192.168.4.1/setup` does what the screen does: join a Wi-Fi network, open pairing, show the code,
  allow or refuse, give a level, remove a device, reset. It answers only on the hotspot's own address.
- The hotspot closes when the person says they are done, or after 10 minutes.
- Apps are allowed or refused on that page, as on the screen (FR-012).
- A browser that types the code shown on that page is allowed without a second step: the person may have one phone
  only, which cannot be on the home network and on the hotspot at once. The code is seen only with the hotspot's
  password, after a physical act, and three wrong ones close the window.
- The light shows the state: setting up, no pedal, ready.

## Updates over the network

New firmware goes to the app slot that is not running (two 3 MB slots), through `https://<box>/update`.

- Closed until a person opens it at the box: UPDATE on the screen, or on the setup page of a board without one. It
  shows a 6 digit code and closes after 5 minutes, after three wrong codes, or once an image is installed.
- The page sends the file with the code, from the box's own origin. An image made for another board or another
  program is refused; `esp_ota_end` checks the whole image before it is made the one to start.
- A new image that does not stay up for 5 seconds is rolled back at the next restart.
- Images are not signed: whoever can open the window at the box can install what they like, as over USB.
- The first install with two slots is over USB.

## The box password (boards without a screen)

The settings must be reachable where the box is used, and typing one-time codes while changing Wi-Fi networks did
not work for people. So:

- The password is chosen on the setup page over the box's own hotspot; no network is joined from that page before
  one is set. It is kept as PBKDF2-HMAC-SHA256 with a random salt.
- `POST /login` with it, from the box's own origin, pairs that browser as `edit` and marked as signed in. Such a
  browser's cookie opens `/setup` from the home network. Five wrong tries from an address bar it for a minute.
- Changing the password signs the other browsers out. Forgotten: the hotspot (a press at the box and the hotspot's
  password) sets a new one.
- This widens what the home network can reach: whoever knows the password can change everything, firmware included
  (through the update window, opened from the same page).
