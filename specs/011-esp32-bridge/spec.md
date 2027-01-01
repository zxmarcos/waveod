# Feature Specification: ESP32 bridge

**Feature Branch**: `esp32-bridge`

**Created**: 2026-12-28

**Status**: Draft, not approved

**Input**: "WaveShare ESP32-S3-Touch-LCD-7 / Devboard ESP WROOM-32 / Adafruit Nano ESP32: MIDI interface and JSON
API service handler. A web service with a basic overlay similar to the Full waveod interface (as long as it fits
in the ESP32's memory), otherwise a similar, stripped down offering. The Waveshare LCD device uses LVGL, controls
the pedal over USB and offers the web and JSON services."

Decided 2026-12-28: ESP32-S3 boards only (Waveshare 7 inch and Nano ESP32). The WROOM-32 is out of scope.

A small box on the pedal's USB port that stands in for the computer: it shows and changes what plays, and serves
the phone apps and a browser on the home network. See [research.md](./research.md) for what the boards allow.

## User Scenarios & Testing

### User Story 1: The box talks to the pedal (P1)

Plugged into the pedal, the box shows the preset that plays, its blocks and scenes, and follows changes made on
the pedal.

**Independent test**: with a pedal on waveod, change presets on the pedal; the box's log (later its screen) follows.

1. **Given** a pedal in `6-In 4-Out`, **When** the box is connected, **Then** it reports firmware version and preset.
2. **Given** a pedal unplugged and plugged back, **Then** the box reconnects by itself.
3. **Given** a pedal the box cannot use (stock firmware or a waveod without the full speed change, `2-In 2-Out`),
   **Then** the box says so.

### User Story 2: Control from the touchscreen (P2)

The player switches presets, scenes and blocks and turns the main values on the 7 inch screen.

**Independent test**: with Wi-Fi off, do each and hear it.

### User Story 3: Phone apps (P3)

The iOS or Android app finds the box, pairs with a code shown on the box's screen, and controls the pedal.

**Independent test**: pair from the app, switch presets, restart the box, the app reconnects.

1. **Given** network services never set up, **Then** nothing listens.
2. **Given** an unpaired or removed device, **Then** every call is refused.
3. **Given** a `play` device, **Then** nothing stored on the pedal can be changed.

### User Story 4: Browser (P4)

A browser on the same network opens the box's page, pairs, and has the Presets, Stomp and Scenes surfaces and
block editing.

### Edge Cases

- Pedal busy updating its firmware from a computer: not possible at once (one USB port), but a reconnect during
  a pedal restart must not send anything twice.
- Two clients edit at once: the last one wins; both get the new state.
- Wi-Fi lost: the touchscreen keeps working.
- The box loses power during a save: the pedal's own store protects presets; the box never retries a write.

## Requirements

- **FR-001** The box MUST talk to the pedal over USB with waveod's editor protocol (group 0xF), in the framing
  Studio uses.
- **FR-002** It MUST NOT repeat a request that changes anything, and MUST send nothing that writes to the pedal
  except what a person asked for.
- **FR-003** It MUST NOT offer firmware update, flash access, erase, restore or `usb_mode` in any form.
- **FR-004** Saving or replacing on the pedal MUST ask first (screen, app, page).
- **FR-010** Network services MUST be off until set up at the box.
- **FR-011** Only private and link-local peers are answered.
- **FR-012** No access without pairing; pairing needs a window opened at the box and an Allow at the box.
- **FR-013** Tokens are kept only as SHA-256; failed attempts are rate limited as in specification 010.
- **FR-014** Only TLS (and HTTPS) is served.
- **FR-015** A reset at the box removes the key, certificate, pairings and Wi-Fi password.
- **FR-020** The JSON service MUST speak contract version 1 of specification 010 and list only what it does.
- **FR-021** The web page MUST be served by the box, work without internet and offer only what the box does.
- **FR-030** Texts MUST come from the translation catalog (`tools/i18n.py`).
- **FR-031** Board-specific code MUST stay out of the protocol and service code.
- **FR-032** Protocol, service and pairing code MUST be testable on a computer with no board and no pedal.

### Key Entities

Pairing (name, level, token hash), Layout and Action (specification 010's data model), box settings (Wi-Fi,
services on or off, language), certificate and key.

## Success Criteria

- **SC-001** A preset change from any surface is heard within 300 ms.
- **SC-002** A change on the pedal shows within 1 s.
- **SC-003** One hour with the screen on, three sessions and meters running: no restart, no lost connection, no
  picture drift.
- **SC-004** The existing Python client passes its contract tests against the box's service built for a computer.

## Assumptions

- The pedal runs a waveod that offers 64 byte MIDI packets to a full speed host (branch `usb-full-speed`,
  research R1). Stock firmware is not supported. A home Wi-Fi with client-to-client traffic allowed.
- The box has its own 5 V supply.
- One box per pedal; the pedal is not on a computer at the same time.
