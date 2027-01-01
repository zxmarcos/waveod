# Tasks: Theme manager

## Roadmap step 6: firmware (branch `custom-themes`, protocol 32)

The pedal only stores, lists, shows and selects themes (FR-008).

- [x] T001 `-Os` for `src/editor/` (spike)
- [x] T002 `fw/wv_theme.[ch]`: the record and its check, with a host test
- [x] T003 `ui/theme.c`: a stored theme loaded into RAM; the Theme setting steps through stored ones
- [x] T004 Messages: list, get, put (empty = remove), preview (nothing stored, ends by itself after 30 s unless sent again)
- [x] T005 Delete a user IR and any Clone slot; `store()` answers with what `irfs_write` returned
  (user IR deletion checked against the original firmware: tools/check_irfs.py, run 5)
- [x] T006 `studio/waveod_studio/protocol.py` calls and `tests/test_emulator.py`
- [x] T007 Manual, changelog, release-style image
- [ ] T008 Check on the real pedal (needs the owner's go-ahead)

## Roadmap step 7: Studio

- [x] T009 `themes.py`: the record, `.wvtheme` files, the readability check, colours mixed from a few key ones
- [x] T010 `tools/gen_themes.py` and `themes_builtin.json` (generate with `--src` a tree that has the seven themes)
- [x] T011 `api/themes.py`: list, read, install, remove, use, preview and the pedal's picture; vault copies
- [x] T012 Theme screen with drawn preset, chain and settings previews; demonstration backend; five languages
- [x] T013 `tests/test_themes.py`; the operations on the firmware in `test_emulator.py` (`studio_themes`)
- [ ] T014 Make, preview, install and choose a theme on the real pedal (with T008)
- [ ] T015 The screen in the app window, macOS and Windows (file dialogs, colour pickers)
- [ ] T016 When `custom-themes` is merged: run `tools/gen_themes.py` in the merged tree, add it to the release steps
