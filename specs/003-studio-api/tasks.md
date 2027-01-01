# Tasks: Studio API (roadmap step 1)

**Spec**: [spec.md](spec.md), [plan.md](plan.md). Story 1 only; outside access (Story 2) comes with step 4.

## API package

- [x] T001 `waveod_studio/api/base.py`: what a subject needs from its host (`_call`, `_long`, `_ask_path`)
- [x] T002 `api/errors.py`: `ApiError(code, message)` and `error_code(exc)`; `i18n.tr` keeps its key as the code
- [x] T003 [P] `api/files.py`, `api/views.py`: file dialog filters and views shared by subjects
- [x] T004 Move drums to `api/drums.py`
- [x] T005 Move favorites and the block clipboard to `api/favorites.py`
- [x] T006 Move the effect library and wvlib to `api/library.py`
- [x] T007 Move user IRs and NAM / Clone to `api/media.py`

## Reference

- [x] T008 `api/registry.py`: subject, effect on the pedal, confirmation and lowest protocol of every operation
- [x] T009 `api/reference.py` writes `docs/studio_api.md` from the code and the registry
- [x] T010 `tests/test_api.py`: every operation registered and described, reference current, error codes

## Checks

- [x] T011 `python studio/run_tests.py`, `python tools/i18n.py check --strict`, README layout table
- [ ] T012 The page on the app, Windows and macOS (CI runs the tests on both; the window needs a person)

## Later, not in step 1

Presets (waits for drag to reorder), connection, rig, settings, firmware, performance, re-amp, levelling,
TONE3000: documented now, moved when a feature needs them.
