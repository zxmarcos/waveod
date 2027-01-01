# Feature Specification: waveod service (remote control over the network)

**Feature Branch**: `remote-service` (cut from `integration`, editor protocol 31)

**Created**: 2026-12-27

**Status**: Approved 2026-12-27. Built and tested without hardware; the hardware tasks (T032 to T035) and Windows
are not verified.

**Input**: "It should have the ability to talk to a waveod service on a computer versus direct USB as well. This is
likely the primary use, but some users may choose to use the mobile device directly for other uses. The mobile to
waveod service may act more like a remote extension of customizable settings (such as midi). Defaults should look
like: Presets, Stomp, or Scenes with easy to adjust settings."

## In short

The pedal is plugged into a Windows or macOS computer. A small service on that computer owns it and lets the phone
apps (iOS first, Android later) control it over the home, rehearsal or stage network. The phone is mainly a remote
control surface: big buttons for presets, stomps and scenes, adjustable and extendable with MIDI actions. The same
app can still be used with the pedal plugged into the phone.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Pair a phone and control the pedal (Priority: P1)

The player turns remote control on in waveod Studio, pairs the phone once, and from then on the phone shows what
the pedal is playing and changes it.

**Why this priority**: It is the whole path from phone to pedal. Everything else builds on it.

**Independent Test**: With the service running against the emulator, a test client pairs, reads the state and loads
a preset.

**Acceptance Scenarios**:

1. **Given** a fresh installation, **Then** nothing listens on the network.
2. **Given** remote control is on and the player starts pairing at the computer, **When** the phone connects,
   **Then** both show the same 6-digit number and the phone is paired only after Allow is clicked on the computer.
3. **Given** a paired phone on the same network, **When** the app opens, **Then** it connects without any step at
   the computer, also after the computer got a new address.
4. **Given** a connected phone, **When** a preset, scene or block changes on the pedal or in Studio, **Then** the
   phone follows within a second.
5. **Given** a device that was never paired, or was removed, **Then** it can read and change nothing.

### User Story 2 - Presets, Stomp and Scenes surfaces (Priority: P1)

The phone offers three ready layouts and they need no setup. Each has a few settings that are easy to change.

**Why this priority**: This is the user's requirement and what the phone is used for on stage.

**Independent Test**: Each default layout, run against the emulator, sends the actions that match its buttons and
shows the pedal's state on them.

**Acceptance Scenarios**:

1. **Presets**: the four presets of a bank as large buttons with names, bank down and up, the playing one marked.
   Browsing banks does not change the sound until a preset is tapped.
2. **Stomp**: one button per block of the playing preset, lit when the block is on; tapping toggles it.
3. **Scenes**: four buttons with the scene names, the playing one marked.
4. **Given** any of the three, **When** the player changes the number of columns, the order, a label or a colour,
   hides a button or adds tap tempo or tuner, **Then** the change is kept and shown on every paired device.
5. **Given** a changed default layout, **When** the player resets it, **Then** it is as shipped.
6. **Given** unsaved edits in the playing preset, **Then** the surface shows it (changing preset discards them, as
   on the pedal).

### User Story 3 - It is there when needed (Priority: P2)

The service can start at login, keeps working with Studio closed, and gets out of Studio's way when Studio opens.

**Why this priority**: Without it the player has to remember to start something on the computer before playing.

**Independent Test**: Two processes on one computer, a fake pedal: the service releases it when Studio starts,
Studio serves the phone, the service takes it back when Studio quits or is killed.

**Acceptance Scenarios**:

1. **Given** Start at login is on, **When** the user logs in, **Then** a paired phone can connect with no window
   open.
2. **Given** the service is running, **When** Studio is opened, **Then** Studio gets the pedal without being asked
   and the phone reconnects within 5 seconds.
3. **Given** Studio is closed or crashes, **Then** the service takes the pedal back.
4. **Given** the pedal is unplugged and plugged in again, **Then** phones show it gone and back without restarting
   anything.

### User Story 4 - Edit and save from the phone (Priority: P2)

The phone app's editing screens work over the network as they do over USB. Storing to the pedal needs a permission
given to that device at the computer.

**Why this priority**: The app already edits over USB; over the network it should not be a different app.

**Independent Test**: A device without the permission is refused a save; with it, the save happens.

**Acceptance Scenarios**:

1. **Given** a new device, **Then** it can play and tweak (nothing is stored) but not save.
2. **Given** the permission was given at the computer, **When** the player saves and confirms, **Then** the preset
   is stored.
3. **Given** any device, **Then** delete, restore, import, library writes and firmware update are refused and the
   app says to use Studio.

### User Story 5 - Custom layouts and MIDI (Priority: P3)

The player builds a layout of their own: a grid of buttons that pick presets and scenes, toggle blocks, run the
looper, or send MIDI control and program changes.

**Why this priority**: "Remote extension of customizable settings"; useful once the three defaults work.

**Independent Test**: Each action type is checked to produce exactly its pedal call or MIDI bytes.

**Acceptance Scenarios**:

1. **Given** a button with a control change, **When** tapped, **Then** the pedal receives it (and passes it to its
   TRS MIDI output, so gear connected there receives it too).
2. **Given** a two-value button, **Then** taps alternate between its values.
3. **Given** the pedal is set not to take MIDI from USB, **Then** the app says which setting to change.

### Edge Cases

- The computer sleeps: phones show disconnected and reconnect when it wakes.
- The phone's Wi-Fi drops or the app goes to the background: it reconnects and reads the state again; a button
  press that could not be delivered is reported, never sent later.
- Two phones at once: calls run one at a time; both see the result.
- A firmware update or backup in Studio is under way: phones show the pedal busy and calls are refused.
- Original Sonicake firmware, a waveod too old, the pedal's USB mode "2-In 2-Out": the phone shows the same message
  Studio does.
- Another program holds the pedal (the original editor): reported as busy where the system can tell.
- The computer is on a public or guest network that blocks devices from seeing each other.
- The phone app is older or newer than the service.

## Requirements *(mandatory)*

### Functional Requirements

Service and ownership

- **FR-001**: The service MUST run on Windows and macOS, headless or inside the Studio window, with the same
  behaviour.
- **FR-002**: At any time at most one waveod process on a computer MUST use the pedal. Studio takes precedence over
  the headless service, and the service MUST recover the pedal when Studio ends for any reason.
- **FR-003**: Whichever process has the pedal MUST serve remotes when remote control is on.
- **FR-004**: The user MUST be able to start the service at login, without administrator rights, and undo it.

Security

- **FR-010**: Remote control MUST be off by default; while off, no network socket is open.
- **FR-011**: Only peers on private or link-local addresses MUST be accepted.
- **FR-012**: All traffic MUST be encrypted, and a paired device MUST verify that it talks to the same computer.
- **FR-013**: Pairing MUST be started at the computer, time limited, and confirmed there.
- **FR-014**: Nothing but pairing MUST be possible without a device's own credential. Devices can be listed and
  removed at the computer; removal cuts the connection at once.
- **FR-015**: Failed attempts MUST be rate limited; message sizes and connection counts MUST be bounded.

What a remote may do

- **FR-020**: Only operations on an explicit allow list MUST run. A new Studio operation is refused until listed.
- **FR-021**: A device MUST have one of three levels, `play` (default), `edit` and `full`, set only at the computer.
- **FR-022**: `play` MUST change only what the pedal is doing and never a stored preset. (A few MIDI controls, such as
  looper levels, drum pattern and volume, are settings the pedal itself remembers, as with any MIDI controller.)
- **FR-023**: `edit` adds storing operations that replace something the user names (save, rename, move, copy,
  settings, controls). The app MUST confirm those that replace.
- **FR-024**: Deleting, restoring, importing, writing IRs, captures, modules or themes, firmware update, flash
  dumps, files and the assistant MUST be available only at `full`, which MUST be granted per device at the computer
  after a warning and MUST work only over the encrypted connection. Computer settings, API keys, sign-ins and pairing
  MUST NOT be available remotely at any level.
- **FR-027**: Firmware MUST be written for a remote only after a confirmation in Studio's window that names the
  device, the file and its version. With no window open the call MUST be refused.
- **FR-028**: A remote MUST NOT name a path of the computer: only files its own session uploaded or saved.
- **FR-025**: The pedal's USB mode MUST NOT be changeable remotely (it can remove the MIDI port).
- **FR-026**: MIDI actions MUST only send control change and program change messages built from checked numbers,
  never raw bytes.

Live state and layouts

- **FR-030**: Remotes MUST be told of changes of: pedal connection, playing preset (number, name, unsaved edits),
  chain blocks and whether each is on, scene and scene names, volume and tempo.
- **FR-031**: Level meters MUST be sent only to a remote that asks for them.
- **FR-032**: Presets, Stomp and Scenes layouts MUST exist without setup and be resettable.
- **FR-033**: Layouts MUST be stored by whoever owns the pedal (the computer; the phone when on USB), so every
  device paired with a computer sees the same ones.
- **FR-034**: Layouts and their actions MUST work the same over the service and over USB.

General

- **FR-040**: Texts MUST come from the translation catalog.
- **FR-041**: Studio's own behaviour with remote control off MUST be unchanged on both platforms.
- **FR-042**: The network contract MUST be versioned; a mismatch is reported in words, not as a failure.

### Key Entities

- **Service identity**: an id, a name, a key and certificate, made when remote control is first turned on.
- **Device**: a paired phone: id, name, platform, level, hash of its credential, last seen.
- **Live state**: the snapshot of FR-030.
- **Layout**: a named surface of one of four kinds (presets, stomp, scenes, custom) with its options and buttons.
- **Action**: what a button does.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A tap is heard within 150 ms on a normal home network (real pedal and phone).
- **SC-002**: A change made on the pedal shows on the phone within 1 s.
- **SC-003**: From opening the app to a usable surface: under 3 s when the computer is awake.
- **SC-004**: Pairing takes under a minute the first time.
- **SC-005**: With remote control off, a port scan shows nothing from waveod.
- **SC-006**: All automated tests pass with no pedal on macOS and Windows.

## Out of scope (first release)

- Access from outside the local network (internet, port forwarding, cloud relay).
- Sending the computer's or the phone's audio; re-amp and level matching.
- MIDI to devices or programs connected to the computer (only through the pedal).
- A tray or menu bar icon.
- A browser page served to any device (the phone apps only).

## Assumptions

- The computer and the phone are on the same network and the user can click in Studio on the computer to pair.
- The pedal runs waveod.
- The phone apps embed Python (specs/008-ios-app), so the client is shared Python code.

## Open questions

See the end of [plan.md](./plan.md#open-questions).

## Changes after approval (2026-12-27)

Asked for by the user after trying the card:

- The port can be changed in the card.
- TLS can be turned off in the card, after a confirmation that says what it exposes. It is on by default, no remote
  can change it, pairing and tokens stay required, and a token works only over the kind of connection it was paired
  on. This relaxes the encryption requirement above.
- The card says "mobile device" where it said "phone".
- A third level, **Full**, so that the phone apps can do what Studio does (FR-024, FR-027, FR-028): the user wants
  the apps full featured. Firmware updates are confirmed at the computer; keys and sign-ins stay there.
