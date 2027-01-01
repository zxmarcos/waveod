# Feature Specification: waveod for Android

**Feature Branch**: `android-app`

**Created**: 2026-12-27

**Status**: Draft, for review

**Input**: "An Android app for waveod, the mobile companion to waveod Studio: which Studio features make sense on
a phone and in what order, how the phone reaches the pedal, the technology choice, how the protocol code is kept
in step with Studio, tests that need no hardware, and anything that cannot be done as asked."

## Summary

A guitarist uses an Android phone as a larger, closer screen and remote for the pedal. **The likely main use**
(owner, 2026-12-27) is through a waveod service on a computer that has the pedal plugged in: the phone talks to the
computer over the local network and needs no cable. Some users will instead plug the phone straight into the
pedal, with no computer. Either way the phone opens on three simple views, **Presets**, **Stomp** and **Scenes**,
with settings that are easy to adjust, and the pedal stays the source of truth.

The computer service and its network API contract come from separate work (`specs/010-remote-service`, branch
`remote-service`). The app is built against that contract; this spec only says what Android needs from it.

## Same features as iOS

Both apps offer the same things (requirement of 2026-12-27). The shared list is `features.md` in
`specs/008-ios-app` (branch `ios-app`, not committed yet); this spec follows it and does not keep a second copy.
What shows depends on the screen: a tablet gets more than a phone.

## User Scenarios & Testing

### User Story 1 - Connect through the computer and switch presets (Priority: P1)

A guitarist opens the app on the same network as the computer that runs the waveod service, sees that they are
connected to it and to its pedal, and switches presets and scenes with one tap.

**Why this priority**: it is the expected main use, needs no cable or adapter on the phone, and is already useful
on stage.

**Independent Test**: with the service running over a pretend or emulated pedal, pick a preset on the phone and
check that the pedal plays it and the phone follows a change made on the pedal.

**Acceptance Scenarios**:

1. **Given** a computer running the service, **When** the user sets up the app for the first time, **Then** they can
   find the computer, compare a 6 digit code on both screens and allow the phone at the computer.
2. **Given** a phone already set up, **When** the app is opened, **Then** it connects without further steps and shows
   the active preset within 5 seconds.
3. **Given** a connection, **When** the user taps a preset, **Then** the pedal switches to it.
4. **Given** a connection, **When** the user presses a footswitch on the pedal, **Then** the phone shows the new
   preset or scene within 1 second.
5. **Given** no connection, **When** the user looks at the screen, **Then** it says which part is missing (network,
   computer, service, permission, pedal, or versions that do not match) and what to do.
6. **Given** the network drops or the phone sleeps, **When** it comes back, **Then** the app reconnects by itself and
   shows what the pedal holds now.

### User Story 9 - Use the pedal directly by cable (Priority: P2)

A guitarist with no computer plugs the phone into the pedal and uses the same views.

**Why this priority**: some users want the phone alone; it is not the main use.

**Independent Test**: connect to a real or emulated pedal without any computer service and repeat story 1's preset
switch.

**Acceptance Scenarios**:

1. **Given** the app is open, **When** the pedal is plugged in, **Then** the app connects without further steps and
   shows the pedal's firmware version and the active preset within 5 seconds.
2. **Given** no connection, **When** the user looks at the screen, **Then** it says why (nothing plugged in, port
   in use, pedal not answering, pedal too old, pedal in update mode) and what to do.
3. **Given** the cable is pulled out, **When** it is plugged back in, **Then** the app reconnects by itself.

### User Story 2 - Stomp, scenes and easy adjusting (Priority: P1)

The user has three views, Presets, Stomp and Scenes. In Stomp each block of the current preset is a large switch;
in Scenes each scene is a large button. Block settings, the preset's volume and tempo are easy to reach and
change by touch.

**Why this priority**: with story 1 this is the smallest version worth installing.

**Independent Test**: with the emulated pedal, change a setting on the phone and read it back from the pedal.

**Acceptance Scenarios**:

1. **Given** a preset on screen, **When** the user taps a block's switch, **Then** the pedal's block turns off or on.
2. **Given** a block is open, **When** the user drags a setting, **Then** the sound follows while dragging and the
   text shown is the one the pedal reports.
3. **Given** a knob turned on the pedal, **When** that block is open on the phone, **Then** the phone follows.
4. **Given** unsaved changes, **When** the user picks another preset, **Then** the app behaves as the pedal does and
   the unsaved state was visible beforehand.

### User Story 3 - Save and name (Priority: P2)

The user saves the edited preset to its place or another one, and renames presets. Through a computer this needs
the phone to have been given edit rights there.

**Independent Test**: save to a place in the emulated pedal, reload it and compare.

**Acceptance Scenarios**:

1. **Given** unsaved changes, **When** the user saves over a place that holds another preset, **Then** the app asks
   first and names what will be replaced.
2. **Given** a failed or interrupted save, **When** the app reconnects, **Then** it shows what the pedal holds.

### User Story 4 - Build and rearrange the chain (Priority: P2)

The user adds, moves, replaces and removes blocks, picks the routing, edits scenes, and applies favorite blocks.

**Independent Test**: build a chain on the phone against the emulated pedal and compare with Studio's view of it.

**Acceptance Scenarios**:

1. **Given** a free place, **When** the user adds a block, **Then** the pedal's chain shows it in that place.
2. **Given** an edit the pedal refuses (no memory, chain full), **When** it is refused, **Then** the app says why.

### User Story 10 - Make the remote your own (Priority: P3)

The user chooses what the remote shows and can reach the pedal's settings that are awkward on the pedal, such as
MIDI.

**Why this priority**: the defaults must be useful first. What exactly is customizable is open (Q11).

**Independent Test**: change the arrangement and a MIDI setting, reopen the app and check both held.

### User Story 5 - Back up and move presets (Priority: P3)

The user copies, moves and erases presets, backs up every preset to a file on the phone, restores it, and imports
or exports single presets and preset packs, using the same files as Studio.

**Independent Test**: back up from the phone, open the file in desktop Studio, and the reverse.

**Acceptance Scenarios**:

1. **Given** a backup made on the phone, **When** it is opened in Studio on a computer, **Then** it restores there.
2. **Given** a restore, **When** the user starts it, **Then** the app asks first, shows progress and offers no way
   to start it by accident.
3. **Given** a `.wvp` or `.wvpack` received in a chat or mail app, **When** the user opens it, **Then** waveod offers
   to import it.

### User Story 6 - Pedal settings, controls and themes (Priority: P3)

The user changes the pedal's global settings and global EQ, assigns footswitches and expression pedals, and picks
or installs a screen theme.

**Independent Test**: change each group against the emulated pedal and read it back.

### User Story 7 - Load captures, IRs, modules and drum patterns (Priority: P4)

The user picks a NAM capture, IR, effect module or MIDI drum file on the phone and writes it to the pedal, or
browses TONE3000.

**Independent Test**: write one of each to the emulated pedal from a file on the phone.

### User Story 8 - Ask an assistant for sounds (Priority: P5)

**TODO: AI Assistant on mobile (iOS and Android, not built).** It should work in two ways, with no model running on
the phone or tablet: through MCP, running locally on the computer that runs the waveod service, or through an online
model. This replaces the older wording below where they differ. With the service's `full` level, Studio's page offers
an online service already set up on the computer; the set-up calls (`assistant_app`, `assistant_connect` and the
others) are never allowed remotely, so the MCP way cannot be turned on from a device yet.

The user describes a sound and gets patch options from a cloud assistant, with their own key or sign-in, as in
Studio.

**Independent Test**: with a pretend provider, request options and apply one to the emulated pedal.

### Edge Cases

- The pedal's USB setting "Channels" is 2 in / 2 out: it then has no MIDI connection at all. The app cannot see it
  or change it, and must say where on the pedal to change it.
- A charge-only cable, a missing USB host adapter, or a phone without USB host support.
- Another app holds the pedal's MIDI port.
- While the pedal is plugged in, Android may send the phone's sound (music, calls, notifications) to it.
- The phone cannot charge from the same port while it drives the pedal, unless a powered hub is used.
- The app goes to the background, the screen locks, or a call arrives during a long operation (backup, restore).
- The pedal runs the original firmware, or a waveod older than a feature needs: that feature says so.
- The phone is turned while a setting is being dragged.
- Small screens and large system font sizes.

## Requirements

### Functional Requirements

- **FR-001**: The app MUST work in two ways: through a waveod service on a computer on the local network, and
  directly by USB cable with no network at all. The user MUST be able to see and change which is in use.
- **FR-002**: The app MUST connect by itself to a computer it has been set up with, or to a plugged-in pedal, and
  reconnect after an interruption.
- **FR-003**: Every failure to connect MUST show its cause and the remedy, including the pedal's 2 in / 2 out mode.
- **FR-004**: What is on screen MUST be what the pedal reports, including changes made on the pedal.
- **FR-005**: Anything that replaces or erases something stored in the pedal MUST ask first and name what is lost,
  at least wherever Studio asks, and also before saving over a different preset.
- **FR-006**: Items Studio copies to its vault before deleting MUST also be copied on the phone.
- **FR-007**: Preset, pack, backup, theme and favorite files MUST be interchangeable with desktop Studio.
- **FR-008**: By cable, the app speaks the protocol of the Studio version it was built from. Through a computer, it
  MUST detect a service too old or too new for it and say so. The About screen shows the versions.
- **FR-009**: The app MUST offer the five languages Studio has and follow the phone's language.
- **FR-010**: The app MUST NOT offer firmware update, bulk flash access or test tools in the first release.
- **FR-011**: The app MUST collect no usage data, and MUST contact only the computer the user set up, plus anything
  the user asks for. It MUST NOT need an internet connection or an account. A server scan the user starts is
  the one exception (FR-020).
- **FR-012**: The app MUST offer to keep the screen on while connected.
- **FR-013**: Every control MUST be usable by touch, with targets of at least 48 dp, and without hover or
  right-click. The tablet Configuration
  screen is Studio's own, made for a mouse: each of its screens has to be checked by touch (FR-022).
- **FR-014**: Desktop Studio MUST behave as before on Windows and macOS.
- **FR-015**: Only a phone the computer's owner has allowed may control the pedal through the service.
- **FR-016**: The default views MUST be Presets, Stomp and Scenes.
- **FR-017**: Through a computer, the same confirmations apply before anything stored in the pedal is replaced, and
  the app offers only what the computer allows this phone to do.
- **FR-018**: Through a computer, deleting, restoring, importing, loading captures, IRs or modules and firmware
  update are not offered: the service refuses them (stories 5, 7 and 8 need the cable or the computer).
- **FR-019**: Volume, tempo and block settings MUST be adjustable with rotary knobs or sliders, as the user chooses.
  A phone shows one block at a time, a tablet every block at once.
- **FR-020**: The app MUST offer to find a waveod server by scanning the local network on TCP 47815, and by a typed
  address. The server's certificate is self-signed, so the scan accepts it unchecked and sends nothing else. Pairing
  still compares the code and keeps the certificate's fingerprint, which later connections MUST match.
- **FR-021**: What a screen offers MUST depend on its size: less on a phone, more on a tablet.
- **FR-022**: A tablet MUST offer Studio's own screen as "Configuration", hiding or explaining what the computer
  refuses. A phone does not.
- **FR-023**: A connection without encryption MUST be made only after the user chooses it, with a warning that anyone
  on the network can read it, tokens included, and MUST never be a fallback when the encrypted one fails. It applies
  when encryption is turned off at the computer. A saved computer's port MUST be editable.

### Key Entities

- **Connection**: which way is in use (computer or cable) and its state.
- **Paired computer**: a computer the phone has been allowed to control.
- **Edited preset**: the sound being played now, saved or not.
- **Stored preset**: one of 240 places.
- **Preset file, pack, backup**: the same files Studio reads and writes.

## Out of scope

- Control from outside the local network (over the internet).
- A wireless link to the pedal itself (see "Cannot be done as asked").
- Firmware update from the phone (revisit after the rest is proven on real hardware).
- On-device AI model, MCP server for desktop assistant apps.
- Re-amping, preset level matching, latency test, module bench and compiling effect modules: they need the
  computer's audio or development tools.
- Writing to the pedal while developing, without the owner's go-ahead for that session.

## Cannot be done as asked

- **No wireless link to the pedal itself.** waveod's editor protocol travels over the USB MIDI port only. Wireless
  use goes through a computer that has the pedal on a cable and is switched on.
- **Not every Studio feature fits a phone**: see "Out of scope".
- **Not every Android phone will work**: it must support USB host mode.
- **The app cannot change the pedal's 2 in / 2 out setting**, because in that mode there is nothing to talk to.
- **Installing outside a store is getting harder**: Google is extending developer verification to sideloaded apps
  during 2027, so an unsigned-by-a-registered-developer APK will need extra steps on many phones.

## Success Criteria

- **SC-001**: From opening the app (computer) or plugging in the cable (direct) to seeing the active preset takes
  under 5 seconds, 19 times out of 20.
- **SC-002**: A preset switch or block toggle is heard within 200 ms of the tap.
- **SC-003**: A change made on the pedal appears on the phone within 1 second.
- **SC-004**: 500 preset switches and 500 setting changes in a row lose no message and leave the app connected.
- **SC-005**: A backup taken on the phone restores on desktop Studio with all 240 places identical, and the reverse.
- **SC-006**: A guitarist who has used the pedal can switch a preset and turn down a drive without reading help.
- **SC-007**: All automated tests run with no pedal and no phone.

## Assumptions

- The user runs waveod firmware on the QME-200; the original Sonicake firmware is not supported.
- The pedal is powered by its own 9 V adapter.
- Android 7 or later, phones first (portrait), tablets get a usable wider layout.
- The first release is installed from an APK file; a store listing is a separate decision.
- Decided 2026-12-27: the iOS app comes first. It writes the code both apps share (`specs/008-ios-app`), and no
  shared code is written on `android-app` until that exists.

## Not verified

- No Android phone has been connected to this pedal. Cable and adapter needs, audio routing while connected, and
  MIDI throughput on Android are expectations to be proven before direct cable use is offered. Nothing of the
  computer service exists yet.

## Open questions

Each has a recommendation; see `plan.md` for the reasons behind the technology ones.

| # | Question | Recommendation |
|---|---|---|
| Q1 | Which phone and Android version will you test with, and which cable does it take? | Any recent USB-C phone; start with a USB-C OTG adapter plus the pedal's usual USB cable, then try a plain C to C cable |
| Q2 | May Android Studio and its SDK (a large download) be installed on this Mac? | Yes, needed before any app code |
| Q3 | Technology: Studio's own Python core and web interface in an Android shell, or a native rewrite? | **Decided 2026-12-27: reuse Studio's code** (option A in `plan.md`); the phone trial can still reverse it |
| Q4 | Is the order right: computer connection (presets, stomp, scenes), save, build the chain, cable, customizing, then files, settings, captures, assistant? | As listed |
| Q5 | Firmware update from the phone? | Not in the first release |
| Q6 | Is this for you only, or to be published (Play Store, project releases)? | APK for your phone first; decide publishing after story 4 |
| Q7 | Application id (permanent once published)? | `io.github.mattlalumiere.waveod` for your own builds; ask upstream before publishing |
| Q8 | Does the app go upstream (`zxmarcos/waveod`) or stay in your fork? | Fork first; upstream needs the features of `integration` to land there before it |
| Q9 | Who writes the parts shared with iOS? | **Decided 2026-12-27: the iOS work** (`ios-app`). Android waits for them |
| Q10 | Should Android and iOS ship the same first release? The iOS plan was written for the cable and includes chain building | Same screens and order on both; computer connection first |
| Q11 | Is "customizable settings (such as midi)" covered by the service's draft, where you arrange your own buttons (preset, scene, block, tempo and MIDI actions)? | Yes, take that design |
| Q12 | Does the first Android release need the direct cable, or only the computer? | Computer first, cable in the next release |
| Q13 | Is the same local network enough (no control over the internet)? | Yes |
| Q14 | Who talks to the computer service on the phone? | **Settled 2026-12-27:** the shared Python client (`studio/waveod_studio/remote/client.py`) on both phones; discovery, the local network permission and secure storage are native |
| Q15 | What does a Stomp tile stand for: a block of the preset, or a footswitch (A to D)? The iOS plan prefers footswitches | Blocks: their on/off state is known, while the pedal does not report its footswitch mode |
| Q16 | Where are your own layouts kept? | **Settled 2026-12-27:** with whoever has the pedal: the computer, or the phone by cable |
