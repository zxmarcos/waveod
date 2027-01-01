# Feature Specification: waveod for iPhone and iPad

**Feature Branch**: `ios-app` (cut from `integration`, editor protocol 31)

**Created**: 2026-12-27

**Status**: First version built (remote control through a computer). What exists and what does not: [features.md](./features.md).

**Input**: "Start an iOS app (iPhone and iPad) for waveod, the mobile companion to waveod Studio."

## User Scenarios & Testing *(mandatory)*

The app connects to the pedal in one of two ways:

- **Remote** (the main use): over the local network to a waveod service on the computer the pedal is plugged into.
  The phone is a wireless control surface beside the pedal.
- **Direct**: the pedal plugged into the phone or iPad by USB, for use without a computer.

The same screens serve both. Stories are in the order they would be built.

### User Story 1 - Connect to the computer (Priority: P1)

The player opens the app near a computer running the service, picks it, pairs once, and from then on the app
connects by itself.

**Why this priority**: Nothing else works without it.

**Independent Test**: Against a service with no real pedal (emulated or fake), pair a phone and see the pedal's state.

**Acceptance Scenarios**:

1. **Given** a computer running the service on the same network, **When** the app opens, **Then** it lists it.
2. **Given** a first connection, **When** the player completes pairing, **Then** later launches connect with no
   further step.
3. **Given** the service, the network or the pedal is away, **Then** the app says which, and recovers by itself.
4. **Given** the computer revoked this phone, **Then** the app says so and offers to pair again.

### User Story 2 - Presets, Stomp and Scenes (Priority: P1)

The default screen is a control surface with three layouts, matching the pedal's footswitch modes: **Presets**
(the four of the bank, bank up and down), **Stomp** (the blocks of the playing preset, lit when on) and
**Scenes** (the four scenes by name). Large tiles, one tap each.

**Why this priority**: This is the remote's everyday job.

**Independent Test**: Each tile changes on the pedal what it names, and a change made on the pedal shows on the
phone.

**Acceptance Scenarios**:

1. **Given** the Presets layout, **When** a preset is tapped, **Then** the pedal plays it.
2. **Given** the Stomp layout, **When** a tile is tapped, **Then** that block turns on or off and the tile shows it.
3. **Given** the Scenes layout, **When** a scene is tapped, **Then** the pedal plays it with no gap.
4. **Given** a change made on the pedal, **Then** the phone follows within a second.

### User Story 3 - Easy adjustments (Priority: P1)

From the surface, the player adjusts a few things with large controls: the preset's three quick knobs, preset
volume, tempo, and the parameters of a block reached from its tile. Saving asks first.

**Why this priority**: "Easy to adjust settings" is half of the requirement.

**Independent Test**: A dragged value is heard at once; unsaved, the stored preset is unchanged.

**Acceptance Scenarios**:

1. **Given** a control, **When** it is dragged, **Then** the sound follows.
2. **Given** unsaved changes, **When** Save is tapped, **Then** the app asks, naming the place, and writes only after
   a yes.
3. **Given** a phone without the `edit` level, **Then** Save is not offered, and the app says how to get it.
4. **Given** unsaved changes, **When** another preset is picked, **Then** the app warns that they will be lost.

### User Story 4 - Make the surface my own (Priority: P2)

The player changes what tiles do and where they are, adds controls (a parameter, a block, a scene, tap tempo, tuner,
looper) and **MIDI** tiles that send a control change or program change of their choosing, and keeps several layouts.
The three defaults can always be restored.

**Why this priority**: It turns the remote into an extension of the player's own setup.

**Independent Test**: A tile set to CC 30 value 2 calls scene 3 on the pedal; layouts survive a restart.

**Acceptance Scenarios**:

1. **Given** a layout, **When** a tile is added, changed or moved, **Then** it stays that way.
2. **Given** a MIDI tile and a pedal set to ignore USB MIDI, **Then** the app says why nothing happens.

### User Story 5 - Direct USB (Priority: P3)

The player plugs the pedal into the iPhone or iPad and uses the same screens with no computer.

**Why this priority**: Wanted by some users, secondary to remote.

**Independent Test**: Stories 2 and 3 pass with the cable in place of the network.

**Acceptance Scenarios**:

1. **Given** the app, **When** the pedal is plugged in, **Then** it shows within 5 seconds.
2. **Given** a pedal the app cannot talk to (other firmware, too old a waveod, USB mode "2-In 2-Out"), **Then** the
   app says which of these it may be and what to do.

### User Story 6 - Settings, preset housekeeping and files (Priority: P4)

Global settings and EQ; rename, reorder, copy and delete presets with copy-before-delete; backup, restore and
`.wvp` / `.wvpack` / `.prst` files through the Files app and share sheet. Deleting and files are direct USB only:
the service refuses them remotely.

**Why this priority**: Occasional work, and the computer is often at hand.

**Independent Test**: A backup made through the phone restores in Studio, and the reverse.

**Acceptance Scenarios**:

1. **Given** a preset list, **When** a preset is deleted, **Then** the app asks first and a copy can be restored.

### User Story 7 - Library and editors (Priority: P5)

Chain building, IRs, NAM captures, effect modules, favorites, drums, themes, memory, compare and the footswitch and
modulator editors, one screen at a time.

**Why this priority**: Studio on the computer does these well.

**Independent Test**: Per screen: what it writes reads back the same in Studio.

**Acceptance Scenarios**:

1. **Given** any screen that empties or replaces something, **Then** it asks first, as Studio does.

### User Story 8 - Firmware update (Priority: P6)

**Why this priority**: Rare and the riskiest. Direct connection only unless the service's design says otherwise.

**Independent Test**: Verified on a real pedal, including an interrupted update followed by a successful one.

**Acceptance Scenarios**:

1. **Given** a firmware file, **When** the player confirms, **Then** success is reported only after the new version
   is read back.

### Edge Cases

- The phone sleeps or changes network during a remote session.
- Studio or another client is using the pedal while the phone is connected.
- The pedal is set to USB mode "2-In 2-Out": it then has no MIDI port at all.
- The pedal speaks a newer protocol than the app: what still works keeps working, and the app says to update.
- The app goes to the background or the screen locks during a long read or write.
- The cable is pulled during a write.
- iOS routes the phone's own audio (music, notifications, calls) to the pedal while it is plugged in, because
  the pedal is also a USB audio interface. The app cannot and should not change this; the help text says so.
- Another MIDI app is open and sees the same ports.
- The iOS Simulator may see MIDI devices of the Mac: tests and demo runs must never pick up a real pedal.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The app MUST run on iPhone and iPad (iOS / iPadOS 17 or later), with a phone layout and a wide
  layout.
- **FR-002**: The app MUST connect to a waveod service on the local network (contract: `specs/010-remote-service`)
  or to the pedal by USB, and MUST show which.
- **FR-003**: Remote MUST follow the service's contract and show only the operations the service allows this phone.
- **FR-004**: The default surface MUST offer Presets, Stomp and Scenes.
- **FR-005**: Users MUST be able to customise the surface, MIDI tiles included, and restore the defaults.
- **FR-006**: Every operation that replaces or removes something stored on the pedal MUST ask first, naming what is
  lost, and MUST keep a copy wherever Studio does.
- **FR-007**: Pairing secrets MUST be kept in the Keychain. The app MUST NOT talk to any computer the user has not
  paired.
- **FR-008**: The app MUST NOT collect or send usage data, and needs no internet for remote or direct use.
- **FR-009**: Preset, backup, pack, theme and firmware files MUST be the same formats Studio reads and writes.
- **FR-010**: Direct USB MUST use Core MIDI and waveod's editor protocol; long messages go whole with `MIDISend`, at
  least 2 ms apart, never `MIDISendSysex`.
- **FR-011**: Text MUST come from the existing translation catalog.
- **FR-012**: A demo mode MUST show the app with no pedal and no computer.
- **FR-013**: Controls used live MUST be usable by touch: targets of at least 44 pt, portrait and landscape. The
  screen stays awake on the control surface.
- **FR-014**: Windows and macOS Studio MUST behave as before.

### Key Entities

As in Studio: preset place, edited preset (rig), block and parameter, scene, global settings, control table,
IR slot, Clone slot, effect module, favorite, drum pattern, theme, vault copy. The app defines none of its own.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A paired phone shows the pedal's state within 3 seconds of opening.
- **SC-002**: A tap or drag is heard within 150 ms over a home network, and over USB.
- **SC-003**: A two hour session on the surface drops no command without saying so.
- **SC-004**: All automated tests pass with no pedal.
- **SC-005**: No write to the pedal's storage happens without a tap that names what it does.

## Out of scope

| Studio feature | On iOS | Why |
|---|---|---|
| Converting a `.nam` for the original's Clone | not possible as it is | runs a helper program; iOS apps cannot start programs |
| Local assistant model, and the service for assistant apps | not possible | downloads and runs executables; no desktop apps to serve |
| Building effect modules from `.c`, module benchmark | not possible | needs the ARM toolchain |
| Performance screen | later | developer tool |
| Re-amp and level volumes | later | uses PortAudio (`sounddevice`); needs a native multichannel audio path |
| Online assistant (patches, themes), TONE3000 browsing | later | needs Keychain and in-app sign-in work |
| Wireless straight to the pedal | not possible | the pedal has no radio; remote goes through a computer |
| Remote from outside the local network | not planned | the service's design decides |
| Studio's self-update | not applicable | App Store or TestFlight updates the app |

## Assumptions

- The pedal runs waveod. On the original Sonicake firmware the app says so and does nothing.
- The pedal has its own power supply while connected.
- The app is for personal use (an iPhone 15 and an iPad), installed from Xcode. Testers or the App Store would be a
  separate decision.

## Open questions

See the end of [plan.md](./plan.md#open-questions).
