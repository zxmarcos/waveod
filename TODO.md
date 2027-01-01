# TODO

Ideas that are wanted but not scheduled. A feature starts with a spec under `specs/`.

## Longer preset style (genre) names, with scrolling

A preset's style holds 10 characters, the size of the field in the original firmware's presets, so genre names are
kept that short (`Experiment`, not "Experimental"). Some players may prefer longer names and not mind that they
scroll on screen.

- Storage: waveod's preset format records each field's length, so the limit can grow (`src/fw/wv_preset.h`,
  `src/fw/wv_preset.c`, and `STYLE_LEN` in `studio/waveod_studio/wvpreset.py`).
- Display: scroll a name only when it does not fit.
- Compatibility: an older waveod would likely cut a longer name to 10 characters. Check this, and check the
  protocol and the original's preset converters for the same limit.
