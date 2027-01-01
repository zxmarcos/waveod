# Validation guide: waveod for Android

How to set up, build, run and test the app is in [android/README.md](../../android/README.md). The checks below are
the ones the remaining tasks have to make pass.

## Not built yet

Gradle unit and instrumented tests (`./gradlew test`, `connectedDebugAndroidTest`). Expected of the instrumented
ones, against the emulated pedal: connects, lists 240 places, switches a preset, changes a setting and reads it back.

## Through a computer

Run the service of `specs/010-remote-service` on the computer with a pretend pedal, pair the phone, then check
SC-001 to SC-003, a network drop, a sleeping phone and a second phone that was not allowed.

## On a real phone by cable (no writes to the pedal's storage)

Switching a preset and turning a knob change what the pedal plays but store nothing. Even these are run only when
the owner says the pedal may be used.

1. Plug in: the app connects and shows the firmware version (SC-001).
2. Switch presets on the pedal and on the phone (SC-002, SC-003).
3. 500 info and preset-list reads in a loop: none lost (SC-004).
4. Try the C to C cable and the OTG adapter; note which work.
5. Play music on the phone while connected; note where it comes out.
6. Unplug and replug, lock the screen, switch apps; the app recovers.
7. Set the pedal to 2 in / 2 out: the app says what to do.

## Writes (only with the owner's go-ahead, after a backup taken with desktop Studio)

Save to an empty place, rename, erase and undo, restore a backup and compare all 240 places (SC-005).
