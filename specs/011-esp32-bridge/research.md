# Research: ESP32 bridge

Checked 2026-12-28. "Source" says where each fact comes from. No board or ESP-IDF toolchain was used; the only
hardware result is the pedal check in R1.

## R1. USB speed: the pedal needs a firmware change

The ESP32-S3 USB host is full speed (and low speed). The pedal's descriptors are those of a high speed device:

- `src/usb/usb_desc.c`: MIDI interface 3, bulk OUT `0x03` and IN `0x83`, `wMaxPacketSize` 512. The full speed
  maximum for bulk is 64.
- `src/usb/usb_device.c` serves the same descriptors at either speed, and `usb_midi_start()` opens both endpoints
  with 512 whatever `usb_dcd_high_speed()` says. There is no other-speed configuration.
- ESP-IDF v5.4 `hcd_dwc.c` refuses an endpoint whose packet size exceeds its FIFO limit
  (`ESP_ERR_NOT_SUPPORTED`). Kconfig help, per FIFO bias: balanced IN 408, OUT 192; bias IN: IN 600, OUT 64.
  So no setting accepts both 512 byte endpoints: `usb_host_interface_claim()` fails.
- The descriptors are copied from the original firmware, so the stock firmware is expected to behave the same
  (inferred).

**Decided 2026-12-28: change the pedal firmware.** The change is on branch `usb-full-speed` (uncommitted), with
its reasoning in that branch's `docs/usb_full_speed.md`:

- at full speed the two MIDI endpoints are reported and opened with 64 bytes; at high speed nothing changes;
- each OUT transfer is one packet; IN transfers are at most 60 bytes, so each ends short;
- USB audio, the bootloader, the device qualifier and the other-speed configuration are unchanged.

Its host tests pass and the ARM build succeeds. Checked on the pedal against a Mac (2026-12-28, recorded in
that document): held to full speed it answered 500 requests in a row, 2.6 MB test transfers and full preset
backups with no failed request or resent data; such a transfer took 14.5 s against 2.4 s at high speed. The
normal build still connects at high speed. With an ESP32-S3 as the host (the Waveshare board,
2026-12-28): the port was claimed and 1,000 requests in a row succeeded.

For the box: standard ESP-IDF, no patch. 64 byte endpoints fit the default FIFO setting. The pedal's
configuration descriptor is 437 bytes, so `CONFIG_USB_HOST_CONTROL_TRANSFER_MAX_SIZE` must be raised above its
default 256 (a project setting). The pedal must be in USB mode `6-In 4-Out` (`2-In 2-Out` has no MIDI port) and
run a firmware that has this change: the stock firmware and earlier waveod do not work with the box.

Not chosen: patching ESP-IDF to open the endpoints lopsided (outside the USB specification, a patched SDK to
keep), and a high speed host (ESP32-P4; the boards are ESP32-S3).

## R2. Boards

| | Waveshare ESP32-S3-Touch-LCD-7 (V1.2) | Arduino Nano ESP32 (ABX00083) |
|---|---|---|
| Chip | ESP32-S3 | ESP32-S3 (NORA-W106) |
| USB host | yes, full speed | yes, full speed |
| Flash / PSRAM | schematic N8R8 (8 / 8 MB), docs page N16R8: read it from the board | 16 / 8 MB |
| Power to the pedal (VBUS) | native port's VBUS is the 5 V rail: power the board at the UART port | header pin `VUSB` is the connector's VBUS; a diode feeds `VIN` from it: feed 5 V in at `VUSB` |
| CC resistors | 5.1 k to ground (wired as a device) | 5.1 k to ground |
| Flashing and logs while hosting | second USB-C port (CH343 UART) | UART pins only |
| Screen | 800x480 RGB, capacitive touch | none |

Sources: Waveshare schematic `ESP32-S3-Touch-LCD-7-Sch.pdf` and wiki; Arduino schematic `ABX00083`; ESP-IDF USB host
documentation.

Waveshare pins: USB D-/D+ are GPIO19/20, shared with CAN through an FSUSB42 switch selected by CH422G `EXIO5`
(a 10 k pull-down suggests USB at power-up; check on the board). Using USB gives up CAN. The RGB panel takes
most other pins; I2C (GPIO8/9) is shared by touch and the expander. Nothing on the native port limits or switches
VBUS: a short there is on the 5 V rail.

Both S3 boards need a passive adapter or cable to the pedal; with device resistors at both ends a USB-C to USB-C
cable is outside the specification (data and hand-fed VBUS should still pass). The pedal firmware does not read
VBUS, but the RT1062's USB supply does come from it (from knowledge of the chip, not checked here): plan on VBUS.

"Adafruit Nano ESP32": no Adafruit board of that name was found; taken to be the Arduino one, which resellers
carry.

The ESP32-WROOM-32 has no USB host and was dropped (decided 2026-12-28).

On the board at hand (read 2026-12-28): ESP32-S3 revision 0.2, 8 MB flash, 8 MB PSRAM.

Flashing it from the Mac used here: serial messages of 1,024 bytes arrive damaged (512 arrive whole), so esptool's
stub does not load and `idf.py flash` fails. What works is esptool with `--no-stub` and
`ESP32S3ROM.FLASH_WRITE_SIZE` set to 256. The cause was not found (the serial driver or the cable).

## R3. How much of the Full interface fits

**The files fit. The code behind them is what does not.**

| Built page (measured) | Raw | gzip |
|---|---|---|
| Studio page (`studio/waveod_studio/web`, remote-service build) | 2.41 MB | 666 KB |
| of which the demonstration data (not needed on a device) | 551 KB | 63 KB |
| Phone page and its imports (`dist-phone`, android-app build) | 1.74 MB | 494 KB |

Gzipped files in an 8 MB flash leave room for two 3 MB application slots. Fonts are 158 KB of either.

The Studio page's calls are answered by Python: `protocol.py`, `webapp.py`, `api/`, `controls.py`,
`wvpreset.py` are 5,500 lines (the whole package 19,200 without the generated strings), and `policy.py` lists
136 operations at `full`. Parts of it have no place on a microcontroller: the assistant, the module build tools
and benchmarks (they run a compiler), re-amp (USB audio), and Clone capture fitting (heavy maths). The page also
assumes a desktop window: `ui/src/lib/api.ts` talks to pywebview or to a demonstration, with no network backend.

**Recommendation: stripped down.** A small page over the operations the device really answers, built from the
phone screens (`studio/ui/src/phone`, on branch `android-app`, not yet in this branch's base), with a WebSocket
backend. First set: `play` (status, rig, block, catalog, presets, load, edit without save, live_state, layouts,
run_action, meters, settings), then `edit` (save, rename, copy, move, set_settings, drums, favorites).
`full` is not offered.

Code to write in C (estimate, not measured): 3,000 to 4,000 lines. Reusable as it is: the pedal's LZO code
(`src/editor/lzo.c`), LVGL 9.2.2 (`third_party/lvgl`). The packet framing mirrors `src/editor/link.c`.

RAM: messages are at most 16 KB (`LINK_MAX`), the preset list about 15 KB as JSON; with 8 MB PSRAM size is not
the problem. Risks to measure: internal RAM with Wi-Fi, TLS and USB together, and the RGB panel sharing PSRAM
bandwidth (Espressif advises a bounce buffer and code execution from PSRAM to stop picture drift during flash
writes).

## R4. The remote contract

The device can serve `specs/010-remote-service/contracts/remote-api.md` version 1: TLS 1.2 with an ECDSA P-256
self-signed certificate (mbedTLS), one JSON object per line, port 47815, the same pairing and code, `play` and
`edit`, DNS-SD `_waveod._tcp`. Operations it lacks are left out of `operations`.

Limits to the word "unchanged":

- Each app must hide or survive what is not in `operations`. The contract asks for this; it was not verified in
  the apps. The tablet's "Configuration" view shows the whole Studio page, much of which would be refused.
- At most 3 sessions (the computer allows 8), about 40 KB or more of memory each (estimate); more get
  `remote.busy`.
- The apps say "computer". Error texts come in the device's language.
- The apps live on branches not yet merged (`ios-app`, `android-app`); test against those.
- TLS cannot be turned off on the device (the computer's option). A pairing made without TLS does not carry over.

A browser cannot open a raw TLS socket or read the certificate's fingerprint. It needs HTTPS, a WebSocket that
carries the same messages, and its own pairing: see [contracts/web-transport.md](./contracts/web-transport.md).

## Not verified

Most of the boards' behaviour on hardware (the screen, Wi-Fi with USB, the Nano ESP32); the
pedal's USB socket type and whether it needs VBUS;
memory use.
