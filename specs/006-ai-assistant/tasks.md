# Tasks: AI Assistant

## Roadmap step 2: the sound catalogue

- [x] T001 `tools/gen_catalog.py`: read every model and parameter from the released firmware in the emulator
- [x] T002 `studio/waveod_studio/catalog.json`: 266 models, plus the knobs of user IRs and captures
- [x] T003 `catalog.py`: load it, and narrow it to one pedal (its modules added, what it lacks left out)
- [x] T004 `sound_catalog()` in the API, `tests/test_catalog.py`, packaging, release step
- [ ] T005 Check `sound_catalog()` against the real pedal

Known limit: with GLOBAL's cabinet engine switched off the pedal shows fewer Cab / User IR knobs than the
catalogue has. Applying a sound (step 4) must skip a parameter the block does not have, and say so.

## Roadmap step 4: patches and the own-app server

- [x] T006 `assistant/sounds.py`: prompt, catalogue text, answer schema, validator
- [x] T007 `assistant/providers.py`: Claude, OpenAI key, ChatGPT plan, OpenRouter, Gemini
- [x] T008 `keychain.py` (macOS checked on this computer; Windows not run)
- [x] T009 `assistant/oauth.py`: ChatGPT plan and OpenRouter sign-ins
- [x] T010 `api/assistant.py`: accounts, three sounds, try, save
- [x] T011 `assistant/bridge.py`, `assistant/mcp.py` (`python -m waveod_studio mcp`)
- [x] T012 Assistant screen, five languages, demonstration backend
- [x] T013 `tests/test_assistant.py` (recorded answers); try and save on the emulator in `test_emulator.py`
- [ ] T014 One real request with each provider, with the person's own key or sign-in
- [ ] T015 Try, save and undo on the real pedal; the load warning by ear and meter
- [ ] T016 The screen in the app window, macOS and Windows; the keychain on Windows and in the packaged app
- [ ] T017 The own-app server from a real assistant app (the packaged Windows app has no console: check stdio)
- [ ] T018 Save an option as a file with no pedal connected (spec, edge cases)

## Roadmap step 7: theme help

- [x] T019 `assistant/looks.py`: prompt, answer schema, validator; Studio completes each palette itself
- [x] T020 `assistant_themes` and three proposals on the Theme screen; tests with recorded answers
- [ ] T021 One real theme request (with T014)

The own-app server offers sounds only, not themes.

## The service button

- [x] T022 Service state (heartbeat from `mcp.py`), kept on across starts; `assistant/apps.py` adds or removes the
  Studio entry of Claude Code and the Claude desktop app; panel on the Assistant screen; tests
- [ ] T023 The Claude desktop app actually using it; both apps on Windows and from the packaged Studio
