# Implementation Plan: Theme manager

**Spec**: [spec.md](spec.md). Builds on branch `new-themes` (`src/ui/theme.c`).

## Storage

- A theme today is a compiled table: 26 roles (`enum theme_role`), a bright and a dim colour per menu, and for the
  rainbow themes six "ink" and six "edge" hues. `new-themes` adds three themes for about 2.9 KB of SDRAM, so more
  compiled tables do not scale.
- Custom themes live in **flash**, one record each in waveod's store (`fw/wv_store.h`, type `WVS_MAP`, keys 233 to
  240), about 250 bytes: version, name, base theme, 24-bit colours.
- **RAM holds one**: the chosen theme expanded into a table of under 300 bytes, loaded by code marked
  `SDRAM_FUNC`. The pointer never refers to flash, because the store's clean-up moves records.
- `settings.theme` is one byte: built-ins stay 0 and up, custom themes are 128 + place, so adding built-ins never
  changes what is stored. Older firmware clamps an unknown value to Dark (`model/settings.c`).

## Step 0: the spike (done: go)

[spike.md](spike.md): the prototype fits the combined build with 4.4 KB spare, 36 KB with `-Os` on `src/editor/`.

## Firmware (protocol 32)

- Messages: list, get, put, delete, and "preview" (load into RAM, store nothing, ends with the editor link).
- `theme_recolour` maps old colours to new **by value**, so two roles with the same colour can swap wrongly (Dark
  already has accent equal to warn). Studio nudges duplicates by one step on export; test this case.
- The settings screen lists stored names after the built-ins.
- Validation on the pedal: length, version, CRC (the store's). Anything wrong is ignored.

## Studio

- `api/themes.py`: file read / write / validate, contrast check, pedal operations, vault copies (spec 004).
- `ThemeScreen.svelte`: colour editor and the drawn screens, built from one JSON description of each screen's
  elements by role, checked by eye against emulator screenshots of the firmware.
- "Check on the pedal": preview message, then `Pedal.screen()` to show the real picture in Studio.
- The built-in palettes are generated from `theme.c` by a script, with a test that they are current.

## Tests

File format and validation; contrast; pretend pedal; `tests/test_wvstore.c` style tests for the records; emulator
screenshots; a real pedal before release.

## Risks

- Memory (above). Preview drawings drift from the firmware when screens change. Both feature branches touch the
  settings screen.
