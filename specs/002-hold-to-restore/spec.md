# Feature Specification: Hold a setting to restore its saved value

**Feature Branch**: `development`

**Status**: Implemented and verified on a pedal

**Input**: "When selecting or changing options, the user has to cycle through all the options to get back to the
default or saved value. Add an option to press and hold for a couple of seconds to set it back."

**Decision**: restore the saved value (not the factory default).

## User scenario

On the settings screen (GLOBAL), a player changes a setting, then wants it as it was. They hold its knob card for
2 seconds and it is as saved again.

## Requirements

- FR-001: Holding a knob card of a settings group for 2 s restores that setting to the value stored in the flash,
  and no other setting.
- FR-002: While held, a bar fills on the card (from 0.4 s). On restore a toast says so. Without something to
  restore there is no bar.
- FR-003: A tap and a sideways drag behave as before. A press held past a long press's time and let go before 2 s
  does nothing, as before.
- FR-004: Changing group or page, or leaving the screen, ends a hold without restoring or stepping anything.
- FR-005: Grey (read only) cards and actions (diagnostics panel, crash test) are not restorable.

## Why touch

Knobs 1 to 3 have no push button, and holding the MENU knob already opens a group's screen. Holding a knob card did
nothing before.

## Out of scope

The rows of `About` (CPU clock), the volumes, the output EQ and the block editing screens.

## Verification

- `tests/test_setting_restore.c`: which setting differs, restoring one alone, saved rather than factory value.
- Simulator: hold, early release, tap, drag and group change during a hold; restoring the input level, theme,
  language, global tempo and cabinet engine; the bar in the Dark, Midnight, Carbon and Light themes.
- Firmware emulator (ARM image built with CMake): hold, early release, tap, drag, and restoring a stored
  non-default value, also after a restart.
- Pedal: flashed as v0.6.1 on 2026-12-26; the user confirmed the hold works on the real panel.
