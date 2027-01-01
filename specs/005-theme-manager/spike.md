# Spike: memory for custom themes and slot deletion

**Date**: 2026-12-27. **Result**: go. Build measurements only; nothing was run on a pedal.

## What was measured

Release builds with ATfE 23.1.0, read from the link map. "Spare" is what is left of the SDRAM below 0x81300000,
where the looper ends. "ITCM" is what is left of the 352 KB of fast code memory. The prototype
([spike-prototype.patch](spike-prototype.patch), against `development` merged with `new-themes`) has a custom
theme loader, the Theme setting stepping through stored themes, five messages (list, get, put, preview, delete
media) and user IR deletion.

| Build | SDRAM spare | ITCM free |
|---|---|---|
| `development` (0.6.1) | 2,560 | 840 |
| `development` + `new-themes` | **-384, does not link** | 1,496 |
| Latest combined test build (`v0.6.8_combined`) | 12,352 | 1,612 |
| Combined + prototype | 4,448 | 1,324 |
| Combined + `-Os` on `src/editor/` | 40,448 | 1,164 |
| Combined + prototype + `-Os` | 36,608 | 764 |

The combined build already has the looper shortened by 24 KB (`LOOPER_SAMPLES` 0x788000 to 0x785000).

## Findings

- **It fits.** The prototype costs 7.9 KB of SDRAM and 288 bytes of ITCM on the combined build.
- **The size fix is worth taking.** Compiling only `src/editor/` with `-Os` frees 28 KB of SDRAM for 448 bytes of
  ITCM. That code runs in the main loop, not in the audio path. The emulator test passed on `development` +
  `new-themes` + prototype with `-Os` (164 ok, 0 failed). It was not run on the combined build or on a pedal.
- **Sizes move in jumps.** With link-time optimisation a few hundred bytes of new code changed inlining elsewhere
  by several KB. Keep a margin and measure each change.
- `-Os` on `src/ui/screens/` as well does not link: ITCM overflows by 1,500 bytes.
- No further looper cut is needed.
- Deleting Clone slots 25 to 33 already works inside `irfs_delete_clone`; only `media_delete_clone`'s limit of
  slot 9 stands in the way.

## The prototype is not the implementation

Only its size was checked (and that the existing emulator test still passes). The real work must fix:

1. `ui.c` compares `settings->theme` with `theme_current()`, which is `THEME_COUNT` for a custom theme, so it would
   retheme on every tick. Keep the chosen byte and compare that.
2. Switching between two custom themes overwrites the old colours before `theme_recolour` reads them. Keep the
   previous table (about 280 bytes of RAM).
3. Preview loads the colours but does not redraw, and does not restore them when the editor link ends.
4. The preview message must change `theme_id`, or the built-in's tables stay in use.
5. User IR deletion is not checked against the original firmware's file system (`tools/check_irfs.py`), nor what
   happens to a preset that uses the deleted IR.
